// Classic UI export, save copy, word count, properties & isolated PDF/Save-As workflows.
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

class ClassicExportMetadataUiTests : public QObject {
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
  void classicEpubExportWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/EPUB UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *action = commands->get("file.exportEpub");
    QVERIFY(document && action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:ExportDirectToEPUB"));
    QVERIFY(!commands->get(".uno:ExportToEPUB"));
    QSignalSpy exported(session, &lm::DocumentSession::exportedEpub);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QPointer<QObject> picker;
    const auto currentPicker = [&] {
      return window->property("epubExportDialog").value<QObject *>();
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("epub-export-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    QQuickItem *filename = nullptr;
    const auto openPicker = [&] {
      QVERIFY(commands->trigger("file.exportEpub"));
      QTRY_VERIFY((picker = currentPicker()) &&
                  picker->property("visible").toBool());
      QTRY_VERIFY((filename = visibleFileNameField()));
      QCOMPARE(filename->window(), window);
      QCOMPARE(picker->property("fileMode").toInt(), 2);
      QCOMPARE(picker->property("nameFilters").toStringList(),
               QStringList{uiLanguage->locale() == "zh_CN"
                               ? QString::fromUtf8(
                                     "EPUB 电子书文档 (*.epub)")
                               : QString("EPUB Document (*.epub)")});
      QCOMPARE(picker->property("defaultSuffix").toString(),
               QString("epub"));
    };
    const auto chooseName = [&](const QString &name) {
      filename->forceActiveFocus();
      QTRY_VERIFY(filename->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(), Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(filename->window(), Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(), name);
    };
    const auto acceptPicker = [&] {
      auto *button = standardRoleButton(filename->window()->contentItem(), 0);
      QVERIFY(button);
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible &&
              !accessible->text(QAccessible::Name).isEmpty());
      pressRenderedButton(button);
    };

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    openPicker();
    capture("classic-epub-export-picker", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(exported.isEmpty() && saved.isEmpty() && !session->dirty());
    QCOMPARE(bytes(source), original);

    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll");
    session->requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    session->paste("EPUB UI export 中文\nSecond line");
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto url = session->documentUrl();
    const auto title = session->title();
    const auto target = temporary.path() + "/EPUB UI exported 中文.epub";
    openPicker();
    chooseName(QFileInfo(target).fileName());
    capture("classic-epub-export-dirty-selection", true, filename->window());
    acceptPicker();
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(session->dirty() && !session->exportPending());
    QCOMPARE(saved.size(), 0);
    QCOMPARE(bytes(source), original);
    QCOMPARE(session->documentUrl(), url);
    QCOMPARE(session->title(), title);
    QVERIFY(bytes(target).startsWith("PK"));
    auto *notice = findItem("documentErrorNotice");
    QTRY_VERIFY(notice && notice->isVisible());
    QCOMPARE(notice->property("severity").toString(), QString("success"));
    QVERIFY(notice->property("text").toString().contains("Unsaved edits"));
    capture("classic-epub-export-confirmed-unsaved");
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_epub_export.py"),
                  target, QStringLiteral("--epub-only"),
                  QString::fromUtf8("EPUB UI export 中文 Second line")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // The official File > Export As submenu owns both EPUB commands. The
    // options dialog remains a disabled reference; the direct command opens
    // the application-owned typed picker and preserves focus on cancel.
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    auto *chrome = findItem("classicChrome");
    auto *entries = findItem("classicMenuEntries");
    QVERIFY(chrome && entries);
    const auto menus =
        chrome->property("menus").value<QJSValue>().toVariant().toList();
    QVERIFY(!menus.isEmpty());
    const auto fileItems = menus.first().toMap()["children"].toList();
    int exportIndex = -1;
    for (int i = 0; i < fileItems.size(); ++i)
      if (fileItems[i].toMap()["uno"].toString() == ".uno:ExportAsMenu")
        exportIndex = i;
    QVERIFY(exportIndex >= 0);
    QVERIFY(QMetaObject::invokeMethod(entries, "positionViewAtIndex",
                                      Q_ARG(int, exportIndex), Q_ARG(int, 0)));
    QQuickItem *submenu = nullptr;
    QTRY_VERIFY((submenu =
                     findItem("classic-menu-entry-.uno:ExportAsMenu")) &&
                submenu->isVisible());
    pressRenderedButton(submenu);
    auto *optionsEntry = findItem("classic-menu-entry-.uno:ExportToEPUB");
    QQuickItem *entry = nullptr;
    QTRY_VERIFY(optionsEntry && optionsEntry->isVisible() &&
                (entry = findItem("classic-menu-entry-file.exportEpub")) &&
                entry->isVisible());
    QVERIFY(!optionsEntry->isEnabled() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible &&
            !entryAccessible->text(QAccessible::Name).isEmpty());
    capture("classic-epub-export-official-menu");
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());

    // A picker opened for one epoch cannot export a replacement document.
    openPicker();
    const auto pickerEpoch = session->documentEpoch();
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != pickerEpoch,
                             20000);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(exported.size(), 1);

    const auto readOnly = temporary.path() + "/readonly EPUB UI.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly formatting.odt"),
                        readOnly));
    const auto readOnlyBytes = bytes(readOnly);
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(action->enabled);
    const auto readOnlyTarget = temporary.path() + "/readonly UI.epub";
    openPicker();
    chooseName(QFileInfo(readOnlyTarget).fileName());
    auto *saveButton = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    for (int i = 0; i < 8 && !saveButton->hasActiveFocus(); ++i)
      QTest::keyClick(filename->window(), Qt::Key_Tab);
    QTRY_VERIFY(saveButton->hasActiveFocus());
    QTest::keyClick(filename->window(), Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 2, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), QUrl::fromLocalFile(readOnlyTarget));
    QVERIFY(session->readOnly() && !session->dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(readOnly));
    QVERIFY(bytes(readOnlyTarget).startsWith("PK"));
    capture("classic-epub-export-readonly");
    configure(0, 0, false, false, "zh");
    QTRY_COMPARE(notice->property("text").toString(),
                 QString::fromUtf8("EPUB 已导出。"));
    configure(0, 0, false, false, "en");
    QTRY_COMPARE(notice->property("text").toString(),
                 QString("EPUB exported."));
    configure(0, 0, false, false, "zh");
    openPicker();
    QTRY_COMPARE(picker->property("title").toString(),
                 QString::fromUtf8("直接导出为 EPUB"));
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{QString::fromUtf8("EPUB 电子书文档 (*.epub)")});
    capture("classic-epub-export-zh-cn", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    configure(0, 0, false, false, "en");
    session->close();
    QTRY_VERIFY(!session->ready());
    QVERIFY(!action->enabled);
    QTRY_VERIFY(currentPicker() == nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("epubExportDialog").size(),
                 0);
  }
  void classicGenericExportWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/Generic export UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *action = commands->get("file.exportGeneric");
    QVERIFY(document && chrome && action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:ExportTo"));
    QSignalSpy pdfExported(session, &lm::DocumentSession::exportedPdf);
    QSignalSpy epubExported(session, &lm::DocumentSession::exportedEpub);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy chooser(commands,
                       &lm::CommandRegistry::exportRequested);
    QPointer<QObject> picker;
    QQuickItem *filename = nullptr;
    const auto currentPicker = [&] {
      return window->property("genericExportDialog").value<QObject *>();
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("generic-export-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    const auto filterIndex = [&] {
      auto *filter = picker
                         ? picker->property("selectedNameFilter")
                               .value<QObject *>()
                         : nullptr;
      return filter ? filter->property("index").toInt() : -1;
    };
    const auto openPicker = [&] {
      QVERIFY(commands->trigger("file.exportGeneric"));
      QTRY_VERIFY((picker = currentPicker()) &&
                  picker->property("visible").toBool());
      QTRY_VERIFY((filename = visibleFileNameField()));
      QCOMPARE(filename->window(), window);
      QCOMPARE(picker->property("fileMode").toInt(), 2);
      const auto expectedFilters = uiLanguage->locale() == "zh_CN"
                                       ? QStringList{
                                             QString::fromUtf8(
                                                 "PDF - 便携式文档格式 (*.pdf)"),
                                             QString::fromUtf8(
                                                 "EPUB 电子书文档 (*.epub)")}
                                       : QStringList{
                                             "PDF - Portable Document Format (*.pdf)",
                                             "EPUB Document (*.epub)"};
      QCOMPARE(picker->property("nameFilters").toStringList(),
               expectedFilters);
      QCOMPARE(picker->property("defaultSuffix").toString(),
               filterIndex() == 1 ? QString("epub") : QString("pdf"));
      QCOMPARE(picker->property("acceptLabel").toString(),
               uiLanguage->locale() == "zh_CN" ? QString::fromUtf8("导出")
                                                 : QString("Export"));
      auto *acceptButton = standardRoleButton(filename->window()->contentItem(),
                                               0);
      QVERIFY(acceptButton);
      QTRY_COMPARE(acceptButton->property("text").toString(),
                   picker->property("acceptLabel").toString());
    };
    const auto chooseName = [&](const QString &name) {
      filename->forceActiveFocus();
      QTRY_VERIFY(filename->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(), Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(filename->window(), Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(), name);
    };

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    openPicker();
    QCOMPARE(filterIndex(), 0);
    capture("classic-generic-export-picker", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(pdfExported.isEmpty() && epubExported.isEmpty() &&
            saved.isEmpty() && !session->dirty());

    // The original Classic File > Export... row now opens one bounded
    // export-only picker, matching the upstream ExportTo dialog shape.
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    const auto mappedItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int mappedIndex = -1;
    for (int i = 0; i < mappedItems.size(); ++i) {
      const auto item = mappedItems[i].toMap();
      if (item.value("uno").toString() == ".uno:ExportTo") {
        mappedIndex = i;
        QCOMPARE(item.value("registryId").toString(),
                 QString("file.exportGeneric"));
        QCOMPARE(item.value("order").toInt(), 22);
        break;
      }
    }
    QVERIFY(mappedIndex >= 0);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, mappedIndex),
                                      Q_ARG(int, 0)));
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-file.exportGeneric")) &&
                entry->isVisible() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible);
    QCOMPARE(entryAccessible->text(QAccessible::Name), QString("Export..."));
    capture("classic-generic-export-official-menu");
    pressRenderedButton(entry);
    QTRY_COMPARE(chooser.size(), 2); // direct picker, then Classic menu row
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());

    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    QVERIFY(commands->trigger("edit.selectAll"));
    session->requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    session->paste(QStringLiteral("Generic PDF export 中文\nSecond line"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto url = session->documentUrl();
    const auto title = session->title();
    const auto target = temporary.path() + "/Generic UI exported 中文.pdf";
    openPicker();
    chooseName(QFileInfo(target).fileName());
    auto *saveButton = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    auto *saveAccessible = QAccessible::queryAccessibleInterface(saveButton);
    QVERIFY(saveAccessible &&
            !saveAccessible->text(QAccessible::Name).isEmpty());
    for (int i = 0; i < 8 && !saveButton->hasActiveFocus(); ++i)
      QTest::keyClick(filename->window(), Qt::Key_Tab);
    QTRY_VERIFY(saveButton->hasActiveFocus());
    capture("classic-generic-export-dirty-selection", true,
            filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(pdfExported.size(), 1, 10000);
    QVERIFY(pdfExported.last()[0].toBool());
    QCOMPARE(pdfExported.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(session->dirty() && !session->exportPending());
    QCOMPARE(saved.size(), 0);
    QCOMPARE(bytes(source), original);
    QCOMPARE(session->documentUrl(), url);
    QCOMPARE(session->title(), title);
    QVERIFY(bytes(target).startsWith("%PDF"));
    auto *notice = findItem("documentErrorNotice");
    QTRY_VERIFY(notice && notice->isVisible());
    QCOMPARE(notice->property("severity").toString(), QString("success"));
    QVERIFY(notice->property("text").toString().contains("Unsaved edits"));
    capture("classic-generic-pdf-export-confirmed-unsaved");

    // The export receipt and Writer's status updates are independent. Type
    // before waiting for counts or selectors, without refocusing the view.
    QVERIFY(document->hasActiveFocus());
    const auto exportedBytes = bytes(target);
    QTest::keyClick(window, Qt::Key_X);
    QTRY_COMPARE(session->surroundingText(), QStringLiteral("Second linex"));
    QTRY_COMPARE(session->cursorPosition(), 12);
    QCOMPARE(session->anchorPosition(), session->cursorPosition());
    auto *family = findItem("classic-reference-.uno:CharFontName");
    auto *size = findItem("classic-reference-.uno:FontHeight");
    auto *style = findItem("fontSelectorEditor-writer.paragraphStyle");
    QVERIFY(family && size && style);
    QTRY_VERIFY(family->isEnabled() && size->isEnabled() && style->isEnabled());
    QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Serif"));
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    QTRY_COMPARE(style->property("text").toString(), QString("LMBodyA"));
    QTRY_COMPARE_WITH_TIMEOUT(session->wordCountStatus(),
                              QString("7 words, 33 characters"), 10000);
    auto *detail = findItem("statusBarDetail");
    QVERIFY(detail);
    auto *status = QAccessible::queryAccessibleInterface(detail);
    QVERIFY(status);
    QTRY_COMPARE(status->text(QAccessible::Name), session->wordCountStatus());
    QVERIFY(document->hasActiveFocus() && session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(session->documentUrl(), url);
    QCOMPARE(saved.size(), 0);
    QCOMPARE(bytes(source), original);
    QCOMPARE(bytes(target), exportedBytes);
    capture("classic-generic-export-resumed-edit");

    configure(0, 0, false, false, "zh");
    openPicker();
    QTRY_COMPARE(picker->property("title").toString(),
                 QString::fromUtf8("导出"));
    capture("classic-generic-export-zh-cn", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    configure(0, 0, false, false, "en");

    // An already-open picker belongs to its document epoch and must close
    // before a replacement document can be exported.
    openPicker();
    const auto pickerEpoch = session->documentEpoch();
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != pickerEpoch,
                             20000);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(pdfExported.size(), 1);
    QCOMPARE(epubExported.size(), 0);

    const auto readOnly = temporary.path() + "/readonly generic export UI.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly formatting.odt"),
                        readOnly));
    const auto readOnlyBytes = bytes(readOnly);
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(action->enabled);
    const auto openEpubPicker = [&] {
      openPicker();
      QQuickItem *filter = nullptr;
      for (auto *item : filename->parentItem()->childItems())
        if (QByteArray(item->metaObject()->className()).contains("ComboBox"))
          filter = item;
      QVERIFY(filter);
      filter->forceActiveFocus();
      QTRY_VERIFY(filter->hasActiveFocus());
      QTest::keyClick(filter->window(), Qt::Key_End);
      QTRY_COMPARE(filterIndex(), 1);
      QTRY_COMPARE(picker->property("defaultSuffix").toString(),
                   QString("epub"));
    };

    // Confirm the existing PDF while EPUB is selected. That confirmation
    // cannot authorize writing the same stem with a different suffix.
    const auto confirmedPdf = temporary.path() + "/Generic guarded.pdf";
    const auto unconfirmedEpub = temporary.path() + "/Generic guarded.epub";
    QVERIFY(QFile::copy(target, confirmedPdf));
    QVERIFY(QFile::copy(readOnly, unconfirmedEpub));
    const auto confirmedBytes = bytes(confirmedPdf);
    const auto unconfirmedBytes = bytes(unconfirmedEpub);
    QVERIFY(!confirmedBytes.isEmpty() && !unconfirmedBytes.isEmpty());
    openEpubPicker();
    chooseName(QFileInfo(confirmedPdf).fileName());
    saveButton = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    pressRenderedButton(saveButton);
    QQuickItem *confirmOverwrite = nullptr;
    QTRY_VERIFY((confirmOverwrite =
                     standardRoleButton(window->contentItem(), 5)));
    capture("classic-generic-export-confirmed-target", true);
    pressRenderedButton(confirmOverwrite);
    QTRY_COMPARE_WITH_TIMEOUT(epubExported.size(), 1, 10000);
    QVERIFY(!epubExported.last()[0].toBool());
    QCOMPARE(epubExported.last()[1].toUrl(), QUrl::fromLocalFile(confirmedPdf));
    QCOMPARE(bytes(confirmedPdf), confirmedBytes);
    QCOMPARE(bytes(unconfirmedEpub), unconfirmedBytes);
    QTRY_COMPARE(notice->property("severity").toString(), QString("error"));
    QCOMPARE(notice->property("text").toString(),
             QString("Choose a local EPUB filename"));
    capture("classic-generic-export-suffix-rejected");
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QVERIFY(session->readOnly() && !session->dirty() && !session->exportPending());
    QCOMPARE(saved.size(), 0);

    const auto readOnlyTarget = temporary.path() + "/Generic readonly UI.epub";
    openEpubPicker();
    // With no explicit extension, Qt owns applying the selected default.
    chooseName(QString("Generic readonly UI"));
    saveButton = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    pressRenderedButton(saveButton);
    QTRY_COMPARE_WITH_TIMEOUT(epubExported.size(), 2, 10000);
    QVERIFY(epubExported.last()[0].toBool());
    QCOMPARE(epubExported.last()[1].toUrl(),
             QUrl::fromLocalFile(readOnlyTarget));
    QVERIFY(session->readOnly() && !session->dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(readOnly));
    QVERIFY(bytes(readOnlyTarget).startsWith("PK"));
    capture("classic-generic-epub-export-readonly");
    session->close();
    QTRY_VERIFY(!session->ready());
    QVERIFY(!action->enabled);
    QTRY_COMPARE(window->findChildren<QObject *>("genericExportDialog").size(),
                 0);
  }
  void classicSaveCopyWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/Save Copy UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *action = commands->get("file.saveCopy");
    QVERIFY(document && chrome && action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:SaveACopy"));
    QCOMPARE(action->label, QString("Save a Copy..."));
    QVERIFY(action->shortcut.isEmpty());
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    QSignalSpy copied(session, &lm::DocumentSession::savedCopy);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QPointer<QObject> picker;
    const auto currentPicker = [&]() -> QObject * {
      return window->property("saveCopyDialog").value<QObject *>();
    };
    const auto typeFileName = [&](QQuickItem *field, const QString &name) {
      field->forceActiveFocus();
      QTRY_VERIFY(field->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(field->window(), Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(field->window(), Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(field->property("text").toString(), name);
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-save-copy-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      QCoreApplication::processEvents();
    });

    // Preserve the generated official reference and prove that the display
    // mapping connects the original Writer row at its original order.
    const auto menus = scriptVariant(chrome->property("menus")).toList();
    int fileMenuIndex = -1;
    QVariantList fileItems;
    for (int i = 0; i < menus.size(); ++i) {
      const auto menu = menus[i].toMap();
      if (menu.value("uno").toString() == ".uno:PickList") {
        fileMenuIndex = i;
        fileItems = menu.value("children").toList();
        break;
      }
    }
    QVERIFY(fileMenuIndex >= 0);
    int officialIndex = -1;
    for (int i = 0; i < fileItems.size(); ++i) {
      const auto item = fileItems[i].toMap();
      if (item.value("uno").toString() == ".uno:SaveACopy") {
        officialIndex = i;
        QCOMPARE(item.value("order").toInt(), 15);
        QCOMPARE(item.value("label").toString(), QString("Save a Copy..."));
        QCOMPARE(item.value("attributes").toMap().value("style").toString(),
                 QString("text"));
        break;
      }
    }
    QVERIFY(officialIndex >= 0);
    auto *fileMenu = findItem(QString("classic-menu-%1").arg(fileMenuIndex));
    QVERIFY(fileMenu);
    pressRenderedButton(fileMenu);
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    const auto mappedItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int mappedIndex = -1;
    for (int i = 0; i < mappedItems.size(); ++i) {
      const auto item = mappedItems[i].toMap();
      if (item.value("uno").toString() == ".uno:SaveACopy") {
        mappedIndex = i;
        QCOMPARE(item.value("registryId").toString(),
                 QString("file.saveCopy"));
        QCOMPARE(item.value("order").toInt(), 15);
        QCOMPARE(item.value("attributes").toMap().value("style").toString(),
                 QString("text"));
        break;
      }
    }
    QVERIFY(mappedIndex >= 0);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, mappedIndex),
                                      Q_ARG(int, 0)));
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-file.saveCopy")) &&
                entry->isVisible() && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Save a Copy..."));
    capture("classic-save-copy-menu");

    // Mouse activation opens a dedicated SaveFile dialog. Escape is
    // a real cancellation path and must restore document focus without a
    // receipt or file write.
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QVERIFY(!window->property("saveAsDialog").value<QObject *>() &&
            !window->property("pdfExportDialog").value<QObject *>());
    QCOMPARE(picker->objectName(), QString("saveCopyDialog"));
    QCOMPARE(picker->property("title").toString(), QString("Save a Copy"));
    QCOMPARE(picker->property("fileMode").toInt(), 2);
    const QStringList filters{"OpenDocument Text (*.odt)",
                              QStringLiteral("Word 2010–365 (*.docx)")};
    QCOMPARE(picker->property("nameFilters").toStringList(), filters);
    QCOMPARE(picker->property("defaultSuffix").toString(), QString("odt"));
    QQuickItem *filename = nullptr;
    QTRY_VERIFY((filename = visibleFileNameField()));
    QCOMPARE(filename->window(), window);
    filename->forceActiveFocus();
    QTRY_VERIFY(filename->hasActiveFocus());
    auto *saveButton =
        standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    accessible = QAccessible::queryAccessibleInterface(saveButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             saveButton->property("text").toString());
    auto *cancelButton =
        standardRoleButton(filename->window()->contentItem(), 1);
    QVERIFY(cancelButton);
    accessible = QAccessible::queryAccessibleInterface(cancelButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             cancelButton->property("text").toString());
    const auto defaultTarget =
        temporary.path() + "/Save Copy UI source 中文-copy.odt";
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(copied.isEmpty() && saved.isEmpty());
    QVERIFY(!QFile::exists(defaultTarget));
    QCOMPARE(bytes(source), sourceBytes);

    // Copy unsaved content through the actual keyboard menu and public picker
    // controls. Explicit editor input is the tested boundary; this does not
    // rely on Qt 6.11's known post-Ready selectedFile preselection behavior.
    session->paste(" Save a Copy UI edit 中文");
    QTRY_VERIFY(session->dirty());
    const auto editableUrl = session->documentUrl();
    const auto editableTitle = session->title();
    const auto editableEpoch = session->documentEpoch();
    pressRenderedButton(fileMenu);
    QTRY_VERIFY(menu->property("visible").toBool());
    menuList->setProperty("currentIndex", mappedIndex);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, mappedIndex),
                                      Q_ARG(int, 0)));
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    auto *palette = window->findChild<QObject *>("commandPalette");
    auto *openDocumentDialog =
        window->findChild<QObject *>("openDocumentDialog");
    QVERIFY(palette && openDocumentDialog);
    QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_P,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(picker->property("visible").toBool());
    QVERIFY(!openDocumentDialog->property("visible").toBool());
    QVERIFY(!palette->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    const auto target = temporary.path() + "/Save Copy keyboard 中文.odt";
    typeFileName(filename, QFileInfo(target).fileName());
    // Return commits the explicitly typed editor value without accepting the
    // dialog. The actual Save button remains a separate keyboard action.
    QTest::keyClick(filename->window(), Qt::Key_Return);
    QTRY_COMPARE(picker->property("selectedFile").toUrl(),
                 QUrl::fromLocalFile(target));
    QVERIFY(copied.isEmpty());
    QTRY_VERIFY((saveButton = standardRoleButton(
                     filename->window()->contentItem(), 0)));
    for (int i = 0; i < 8 && !saveButton->hasActiveFocus(); ++i)
      QTest::keyClick(filename->window(), Qt::Key_Tab);
    QTRY_VERIFY(saveButton->hasActiveFocus());
    capture("classic-save-copy-picker", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 1, 10000);
    QVERIFY(copied.last()[0].toBool());
    QTRY_COMPARE(window->property("copyNotice").toString(),
                 QString("Copy saved. Unsaved edits remain in the editable document."));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(window->property("copyNotice").toString(),
                 QString::fromUtf8("副本已保存。可编辑文档仍有未保存的修改。"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(window->property("copyNotice").toString(),
                 QString("Copy saved. Unsaved edits remain in the editable document."));
    QCOMPARE(copied.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(bytes(target).startsWith("PK"));
    QCOMPARE(session->documentUrl(), editableUrl);
    QCOMPARE(session->title(), editableTitle);
    QCOMPARE(session->documentEpoch(), editableEpoch);
    QVERIFY(session->dirty() && !session->copyPending());
    QVERIFY(saved.isEmpty());
    QCOMPARE(bytes(source), sourceBytes);
    QTRY_VERIFY(document->hasActiveFocus());

    // A picker is scoped to the document epoch. Commit a distinct editor
    // value, replace the document, and prove no stale target is written.
    QVERIFY(commands->trigger("file.saveCopy"));
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    const auto staleTarget = temporary.path() + "/stale copy 中文.odt";
    typeFileName(filename, QFileInfo(staleTarget).fileName());
    QTest::keyClick(filename->window(), Qt::Key_Return);
    QTRY_COMPARE(picker->property("selectedFile").toUrl(),
                 QUrl::fromLocalFile(staleTarget));
    const auto replacement = temporary.path() + "/Save Copy replacement.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        replacement));
    session->open(QUrl::fromLocalFile(replacement), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->documentEpoch() != editableEpoch);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(copied.size(), 1);
    QVERIFY(!QFile::exists(staleTarget));
    QTRY_VERIFY(document->hasActiveFocus());

    // Save a Copy remains available for a read-only Writer document and
    // preserves its identity, bytes, readonly state, and clean state.
    const auto readonly = temporary.path() + "/Read only Save Copy 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly formatting.odt"),
                        readonly));
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(action->enabled && !session->dirty());
    const auto readonlyUrl = session->documentUrl();
    pressRenderedButton(fileMenu);
    QTRY_VERIFY(menu->property("visible").toBool());
    QTRY_VERIFY((entry = findItem("classic-menu-entry-file.saveCopy")) &&
                entry->isVisible() && entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    const auto readonlyTarget =
        temporary.path() + "/readonly Save Copy result 中文.odt";
    typeFileName(filename, QFileInfo(readonlyTarget).fileName());
    QTRY_VERIFY((saveButton = standardRoleButton(
                     filename->window()->contentItem(), 0)));
    pressRenderedButton(saveButton);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 2, 10000);
    QVERIFY(copied.last()[0].toBool());
    QCOMPARE(copied.last()[1].toUrl(), QUrl::fromLocalFile(readonlyTarget));
    QVERIFY(bytes(readonlyTarget).startsWith("PK"));
    QCOMPARE(session->documentUrl(), readonlyUrl);
    QVERIFY(session->readOnly() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QVERIFY(saved.isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());

    // The fixed Writer copy workflow writes the selected filter directly.
    // Ordinary Save As keeps its own DOCX warning and identity transition.
    QVERIFY(commands->trigger("file.saveCopy"));
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    QQuickItem *filter = nullptr;
    for (auto *item : filename->parentItem()->childItems())
      if (QByteArray(item->metaObject()->className()).contains("ComboBox"))
        filter = item;
    QVERIFY(filter);
    filter->forceActiveFocus();
    QTRY_VERIFY(filter->hasActiveFocus());
    QTest::keyClick(filter->window(), Qt::Key_End);
    QTRY_COMPARE(picker->property("defaultSuffix").toString(), QString("docx"));
    waitForFilePickerModel(filename);
    const auto wordTarget = temporary.path() + "/Word copy 中文.docx";
    typeFileName(filename, QFileInfo(wordTarget).fileName());
    QTRY_VERIFY((saveButton =
                     standardRoleButton(filename->window()->contentItem(), 0)));
    capture("classic-save-copy-docx", true, filename->window());
    pressRenderedButton(saveButton);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 3, 10000);
    QVERIFY(copied.last()[0].toBool());
    QCOMPARE(copied.last()[1].toUrl(), QUrl::fromLocalFile(wordTarget));
    QVERIFY(bytes(wordTarget).startsWith("PK"));
    auto *formatWarning = window->findChild<QObject *>("saveAsFormatWarning");
    QVERIFY(formatWarning && !formatWarning->property("visible").toBool());
    QCOMPARE(session->documentUrl(), readonlyUrl);
    QVERIFY(session->readOnly() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QVERIFY(saved.isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());

    // The current supported document format is the default on a new picker.
    session->open(QUrl::fromLocalFile(wordTarget), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(session->documentUrl(), QUrl::fromLocalFile(wordTarget));
    QVERIFY(commands->trigger("file.saveCopy"));
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    const QStringList wordFirst{filters[1], filters[0]};
    QCOMPARE(picker->property("nameFilters").toStringList(), wordFirst);
    QCOMPARE(picker->property("defaultSuffix").toString(), QString("docx"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(copied.size(), 3);

    session->close();
    QTRY_VERIFY(!session->ready());
    QVERIFY(!action->enabled);
    QTRY_VERIFY(currentPicker() == nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("saveCopyDialog").size(), 0);
  }
  void classicWordCountWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    const auto source = temporary.path() + "/UI word count source.odt";
    const auto baseline = temporary.path() + "/UI word count baseline.odt";
    const auto readonly = temporary.path() + "/UI word count readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    QSignalSpy saved(session, &lm::DocumentSession::saved),
        finished(session, &lm::DocumentSession::wordCountFinished),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("word-count-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("wordCountDialog"))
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
          QStringLiteral("classic-menu-entry-writer.wordCount"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QGuiApplication::clipboard()->setText(QStringLiteral("Zulu Alpha Mike"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    const auto baselineBytes = bytes(baseline);
    QVERIFY(!baselineBytes.isEmpty());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    auto *action = commands->get("writer.wordCount");
    QVERIFY(action && action->enabled &&
            action->uno == ".uno:WordCountDialog" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Word Count..."));
    capture("classic-word-count-menu");
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), triggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.wordCount"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    auto *dialog = window->findChild<QObject *>("wordCountDialog");
    auto *close = findItem("wordCountClose");
    QVERIFY(dialog && close);
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto data = dialog->property("data").toMap();
    QCOMPARE(data.value("title").toString(), QString("Word Count"));
    QCOMPARE(data.value("documentWords").toString(), QString("3"));
    QCOMPARE(data.value("selectionWords").toString(), QString("0"));
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QTRY_VERIFY(close->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Close"));
    capture("classic-word-count-document");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QSignalSpy selectionBarrier(session,
                                &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selectionBarrier.isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    menuList->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.wordCount"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto selected = dialog->property("data").toMap();
    QCOMPARE(selected.value("selectionWords").toString(), QString("3"));
    QCOMPARE(selected.value("documentWords").toString(), QString("3"));
    QVERIFY(!session->dirty());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    capture("classic-word-count-selection");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());

    auto *statusCount = findItem("statusBarDetail");
    auto *modifiedStatus = findItem("statusBarModifiedStatus");
    QVERIFY(statusCount && modifiedStatus);
    QTRY_VERIFY_WITH_TIMEOUT(statusCount->isEnabled(), 10000);
    accessible = QAccessible::queryAccessibleInterface(statusCount);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->role(), QAccessible::PushButton);
    QCOMPARE(accessible->text(QAccessible::Name), session->wordCountStatus());
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Open word count statistics"));
    auto *pageStatus = findItem("statusBarPageDetail");
    QVERIFY(pageStatus);
    modifiedStatus->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Tab);
    if (pageStatus->isEnabled()) {
      QTRY_VERIFY(pageStatus->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
    }
    QTRY_VERIFY(statusCount->hasActiveFocus() && accessible->state().focused);
    capture("classic-word-count-status-focus");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(dialog->property("data").toMap().value("selectionWords").toString(),
             QString("3"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());

    QVERIFY(QFile::copy(baseline, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    QVERIFY(commands->get("writer.wordCount")->enabled);
    QTRY_VERIFY_WITH_TIMEOUT(statusCount->isVisible() && statusCount->isEnabled(),
                             10000);
    const auto statusTriggerCount = triggered.size();
    pressRenderedButton(statusCount);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), statusTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.wordCount"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(bytes(baseline), baselineBytes);
    QCOMPARE(bytes(readonly), baselineBytes);
    capture("classic-word-count-readonly");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    session->close(true);
    QTRY_VERIFY(!session->ready() && !statusCount->isEnabled());
  }
  void classicLiveWordCountFollowsEditingAndReopen() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    const auto source = temporary.path() + "/live-word-count.odt";
    const auto independent = temporary.path() + "/live-word-count-next.odt";
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, independent));
    auto *dialog = window->findChild<QObject *>("wordCountDialog");
    auto *document = findItem("documentView");
    auto *status = findItem("statusBarDetail");
    QVERIFY(dialog && document && status);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-word-count-live-failure");
      QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      window->resize(1440, 900);
    });
    const auto value = [&](const QString &field) {
      return dialog->property("data").toMap().value(field).toString();
    };
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy updates(session, &lm::DocumentSession::wordCountLiveChanged);

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(status->isEnabled(), 15000);
    pressRenderedButton(status);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("visible").toBool(), 12000);
    QVERIFY(dialog->property("live").toBool());
    QVERIFY(!dialog->property("modal").toBool());
    QCOMPARE(value("documentWords"), QString("0"));
    QCOMPARE(value("selectionWords"), QString("0"));
    QVERIFY(!session->wordCountPending() && !session->dirty());
    QVERIFY(!commands->get("edit.undo")->enabled);
    capture("classic-word-count-live-empty");

    auto *title = findItem("wordCountTitle");
    QVERIFY(title);
    const auto from =
        title->mapToScene(QPointF(title->width() / 2, title->height() / 2))
            .toPoint();
    const int originalX = dialog->property("x").toInt();
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, from);
    QTest::mouseMove(window, from + QPoint(60, -45));
    QTest::mouseMove(window, from + QPoint(180, -155));
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier,
                        from + QPoint(180, -155));
    QTRY_VERIFY(dialog->property("x").toInt() > originalX);

    const auto body = document->mapToScene(
        QPointF(document->width() / 3, document->height() / 3)).toPoint();
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, body);
    QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QStringLiteral("Alpha beta"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(value("documentWords"), QString("2"), 10000);
    QCOMPARE(value("documentCharacters"), QString("10"));
    QCOMPARE(value("selectionWords"), QString("0"));
    QVERIFY(!updates.isEmpty() && session->dirty() &&
            dialog->property("visible").toBool());
    capture("classic-word-count-live-edit");

    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(value("selectionWords"), QString("2"), 10000);
    QCOMPARE(value("selectionCharacters"), QString("10"));
    QCOMPARE(value("documentWords"), QString("2"));
    capture("classic-word-count-live-selection");
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 15000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(dialog->property("visible").toBool() && !session->dirty());

    // The pinned reference can leave its document total stale after Redo.
    // Check real document text and history without inventing a fresh count.
    const auto checkActualText = [&](const QString &expected) {
      QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
      QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
      QCOMPARE(selection.last()[0].toString().trimmed(), expected);
      QVERIFY(dialog->property("visible").toBool());
    };
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("edit.redo")->enabled, 10000);
    checkActualText(QString());
    QTest::keyClick(window, Qt::Key_Y, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("edit.redo")->enabled, 10000);
    checkActualText(QStringLiteral("Alpha beta"));

    auto *close = findItem("wordCountClose");
    QVERIFY(close);
    pressRenderedButton(close);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->property("visible").toBool() &&
                             document->hasActiveFocus() &&
                             session->wordCountAvailable(), 10000);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!session->dirty(), 15000);

    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(status->isEnabled(), 15000);
    pressRenderedButton(status);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("visible").toBool(), 12000);
    QCOMPARE(value("documentWords"), QString("2"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    session->open(QUrl::fromLocalFile(independent), true);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->property("visible").toBool() &&
                             session->ready() && status->isEnabled(), 15000);
    pressRenderedButton(status);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("visible").toBool(), 12000);
    QCOMPARE(value("documentWords"), QString("0"));
    QVERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY_WITH_TIMEOUT(!dialog->property("visible").toBool() &&
                             session->wordCountAvailable(), 10000);
    window->resize(800, 800);
    auto *tools = findItem("classic-menu-8");
    QVERIFY(tools && tools->isVisible());
    pressRenderedButton(tools);
    auto *items = findItem("classicMenuEntries");
    QVERIFY(items);
    QQuickItem *entry = nullptr;
    for (int i = 0; i < items->property("count").toInt() && !entry; ++i) {
      items->setProperty("currentIndex", i);
      QCoreApplication::processEvents();
      auto *item = items->property("currentItem").value<QQuickItem *>();
      if (item && item->objectName() == "classic-menu-entry-writer.wordCount") {
        QMetaObject::invokeMethod(items, "positionViewAtIndex",
                                  Q_ARG(int, i), Q_ARG(int, 0));
        QCoreApplication::processEvents();
        entry = items->property("currentItem").value<QQuickItem *>();
      }
    }
    QVERIFY(entry && entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("visible").toBool(), 12000);
    QVERIFY(dialog->property("modal").toBool() &&
            !dialog->property("live").toBool());
    QCOMPARE(value("documentWords"), QString("0"));
    QVERIFY(!session->dirty());
  }
  void classicDocumentPropertiesWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source =
        temporary.path() + "/UI document properties source.odt";
    const auto readonly =
        temporary.path() + "/UI document properties readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    QSignalSpy prepared(
        session, &lm::DocumentSession::documentPropertiesPrepared),
        updated(session,
                &lm::DocumentSession::documentPropertiesUpdated),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("document-properties-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("documentPropertiesDialog"))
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
      pressRenderedButton(findItem("classic-menu-0"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-file.documentProperties"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("file.documentProperties");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:SetDocumentProperties" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Properties..."));
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), triggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(),
             QString("file.documentProperties"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog =
        window->findChild<QObject *>("documentPropertiesDialog");
    auto *title = findItem("documentPropertiesTitle");
    auto *subject = findItem("documentPropertiesSubject");
    auto *keywords = findItem("documentPropertiesKeywords");
    auto *comments = findItem("documentPropertiesComments");
    auto *save = findItem("documentPropertiesSave");
    auto *close = findItem("documentPropertiesClose");
    QVERIFY(dialog && title && subject && keywords && comments && save && close);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(title->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(title);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Title"));
    title->setProperty("text", QStringLiteral("Example title 中文"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(subject->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(subject);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Subject"));
    subject->setProperty("text", QStringLiteral("Example subject"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(keywords->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(keywords);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Document keywords"));
    keywords->setProperty("text", QStringLiteral("ui, metadata, 文档"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(comments->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(comments);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Document description"));
    comments->setProperty("text",
                          QStringLiteral("Qt Classic metadata UI\n中文说明"));
    QVERIFY(save->isEnabled());
    capture("classic-document-properties-dialog");
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("文档属性"));
    accessible = QAccessible::queryAccessibleInterface(keywords);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("文档关键字"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(title)->text(QAccessible::Name),
                 QString::fromUtf8("标题"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(subject)->text(QAccessible::Name),
                 QString::fromUtf8("主题"));
    QCOMPARE(title->property("text").toString(), QStringLiteral("Example title 中文"));
    QCOMPARE(subject->property("text").toString(), QStringLiteral("Example subject"));
    QCOMPARE(keywords->property("text").toString(),
             QString::fromUtf8("ui, metadata, 文档"));
    QCOMPARE(comments->property("text").toString(),
             QString::fromUtf8("Qt Classic metadata UI\n中文说明"));
    capture("classic-document-properties-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString("Document Properties"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 10000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    const auto metadata = updated.last()[3].toMap();
    QCOMPARE(metadata.value("title").toString(), QStringLiteral("Example title 中文"));
    QCOMPARE(metadata.value("subject").toString(), QStringLiteral("Example subject"));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    // A comma separates entries even when the user types no space.
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 10000);
    QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(title->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(keywords->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (auto key : {Qt::Key_A, Qt::Key_Comma, Qt::Key_B, Qt::Key_Comma, Qt::Key_A})
      QTest::keyClick(window, key);
    QCOMPARE(keywords->property("text").toString(), QString("a,b,a"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 2, 10000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("keywords").toString(), QString("a, b, a"));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_document_properties.py"),
                  source, QStringLiteral("Qt Classic metadata UI\n中文说明"),
                  QStringLiteral("[\"a\", \"b\", \"a\"]"),
                  "--title", QStringLiteral("Example title 中文"),
                  "--subject", QStringLiteral("Example subject")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Separator spacing alone must not start a second metadata edit.
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 3, 10000);
    QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(keywords->property("text").toString(), QString("a, b, a"));
    keywords->setProperty("text", QStringLiteral("a, b,a"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(updated.size(), 2);
    QVERIFY(!session->documentPropertiesPending() && !session->dirty());

    QVERIFY(QFile::copy(source, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 4, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(keywords->property("text").toString(), QString("a, b, a"));
    QTRY_VERIFY(close->hasActiveFocus());
    QVERIFY(!title->isEnabled() && !subject->isEnabled() &&
            !keywords->isEnabled() && !comments->isEnabled() &&
            !save->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(keywords);
    QVERIFY(accessible && accessible->state().disabled);
    accessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Close"));
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    capture("classic-document-properties-readonly");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicPdfPageOptionsWorkflow() {
    configure(0, 0, false, false, "en");
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->resize(1440, 900);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = QUrl::fromLocalFile(temporary.path() + "/PDF page range source.odt");
    QVERIFY(QFile::copy(dir.filePath("readonly pdf page range.odt"), source.toLocalFile()));
    session->open(source);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(session->physicalPageCount(), 3);
    QVERIFY(session->readOnly());
    const auto epoch = session->documentEpoch();
    QSignalSpy exported(session, &lm::DocumentSession::exportedPdf);
    lm::test::ExternalUrlCapture pdfViewer;
    QDesktopServices::setUrlHandler("file", &pdfViewer, "capture");
    const auto restorePdfViewer = qScopeGuard([] {
      QDesktopServices::unsetUrlHandler("file");
    });
    auto *options = window->findChild<QObject *>("pdfExportOptionsDialog");
    auto *document = findItem("documentView");
    QVERIFY(options && document);
    const auto picker = [&] {
      return window->property("pdfExportDialog").value<QObject *>();
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("pdf-page-options-failure");
      if (auto *target = picker()) QMetaObject::invokeMethod(target, "close");
      QMetaObject::invokeMethod(options, "close");
      session->close(true);
    });

    pressRenderedButton(findItem("classic-menu-0"));
    auto *chrome = findItem("classicChrome");
    auto *entries = findItem("classicMenuEntries");
    QVERIFY(chrome && entries);
    const auto menus = chrome->property("menus").value<QJSValue>().toVariant().toList();
    QVERIFY(!menus.isEmpty());
    const auto rows = menus.first().toMap()["children"].toList();
    int exportIndex = -1;
    for (int i = 0; i < rows.size(); ++i)
      if (rows[i].toMap()["uno"].toString() == ".uno:ExportAsMenu")
        exportIndex = i;
    QVERIFY(exportIndex >= 0);
    QVERIFY(QMetaObject::invokeMethod(entries, "positionViewAtIndex",
                                      Q_ARG(int, exportIndex), Q_ARG(int, 0)));
    QQuickItem *submenu = nullptr;
    QTRY_VERIFY((submenu = findItem("classic-menu-entry-.uno:ExportAsMenu")) &&
                submenu->isVisible());
    pressRenderedButton(submenu);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-file.exportPdfOptions")) &&
                entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY(options->property("visible").toBool());
    QCOMPARE(options->property("title").toString(), QString("PDF Options"));

    auto *all = findItem("pdfExportAllPages");
    auto *pages = findItem("pdfExportSelectedPages");
    auto *range = findItem("pdfExportPageRange");
    auto *lossless = findItem("pdfExportLosslessImages");
    auto *jpeg = findItem("pdfExportJpegImages");
    auto *quality = findItem("pdfExportJpegQuality");
    auto *reduceImages = findItem("pdfExportReduceImageResolution");
    auto *resolution = findItem("pdfExportImageResolution");
    auto *viewPdf = findItem("pdfExportViewAfterExport");
    auto *next = findItem("pdfExportOptionsAccept");
    auto *cancel = findItem("pdfExportOptionsCancel");
    QVERIFY(all && pages && range && lossless && jpeg && quality && next &&
            cancel && reduceImages && resolution && viewPdf);
    QVERIFY(!viewPdf->property("checked").toBool());
    auto *viewerAccessible = QAccessible::queryAccessibleInterface(viewPdf);
    QVERIFY(viewerAccessible);
    QCOMPARE(viewerAccessible->text(QAccessible::Name), QString("View PDF after export"));
    QVERIFY(resolution->isEnabled() && reduceImages->property("checked").toBool());
    QCOMPARE(resolution->property("editText").toString(), QString("300"));
    auto *resolutionAccessible = QAccessible::queryAccessibleInterface(resolution);
    QVERIFY(resolutionAccessible);
    QCOMPARE(resolutionAccessible->text(QAccessible::Name),
             QString("Change image resolution to:"));
    QTRY_VERIFY(all->hasActiveFocus() && all->property("checked").toBool());
    QVERIFY(!range->isEnabled() && next->isEnabled() && !picker());
    capture("classic-pdf-page-options-all");
    QVERIFY(jpeg->property("checked").toBool() &&
            !lossless->property("checked").toBool());
    QVERIFY(quality->isEnabled());
    QCOMPARE(quality->property("value").toInt(), 90);
    auto *qualityAccessible = QAccessible::queryAccessibleInterface(quality);
    QVERIFY(qualityAccessible);
    QCOMPARE(qualityAccessible->text(QAccessible::Name), QString("Quality:"));
    auto *qualityEditor = quality->property("contentItem").value<QQuickItem *>();
    QVERIFY(qualityEditor);
    QVERIFY(quality->setProperty("value", 100));
    QTRY_VERIFY(qualityEditor->property("contentWidth").toReal() <=
                qualityEditor->width() -
                    qualityEditor->property("leftPadding").toReal() -
                    qualityEditor->property("rightPadding").toReal());
    qualityEditor->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(qualityEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Backspace);
    QTRY_VERIFY(!next->isEnabled());
    QTest::keyClick(window, Qt::Key_4);
    QTest::keyClick(window, Qt::Key_2);
    QTRY_COMPARE(quality->property("value").toInt(), 42);
    QVERIFY(next->isEnabled());
    capture("classic-pdf-jpeg-quality");
    auto *resolutionEditor = resolution->property("contentItem").value<QQuickItem *>();
    QVERIFY(resolutionEditor);
    resolutionEditor->forceActiveFocus(Qt::TabFocusReason);
    QTRY_VERIFY(resolutionEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Backspace);
    QTRY_VERIFY(!next->isEnabled());
    QTest::keyClick(window, Qt::Key_2);
    QTest::keyClick(window, Qt::Key_4);
    QTest::keyClick(window, Qt::Key_0);
    QTRY_COMPARE(resolution->property("editText").toString(), QString("240"));
    QVERIFY(next->isEnabled());
    capture("classic-pdf-image-resolution");
    pressRenderedButton(viewPdf);
    QTRY_VERIFY(viewPdf->property("checked").toBool());
    pressRenderedButton(next);
    QTRY_VERIFY(picker() && picker()->property("visible").toBool());
    QCOMPARE(picker()->property("pdfJpegQuality").toInt(), 42);
    QCOMPARE(picker()->property("pdfImageResolution").toInt(), 240);
    QVERIFY(picker()->property("pdfViewAfterExport").toBool());
    QVERIFY(!picker()->property("pdfLosslessImages").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!picker() || !picker()->property("visible").toBool());
    QVERIFY(exported.isEmpty());
    QVERIFY(pdfViewer.urls.isEmpty());

    QVERIFY(commands->trigger("file.exportPdfOptions"));
    QTRY_VERIFY(options->property("visible").toBool());
    QVERIFY(!viewPdf->property("checked").toBool());
    QCOMPARE(quality->property("value").toInt(), 90);
    auto *losslessAccessible = QAccessible::queryAccessibleInterface(lossless);
    QVERIFY(losslessAccessible);
    QCOMPARE(losslessAccessible->text(QAccessible::Name), QString("Lossless compression"));
    pressRenderedButton(lossless);
    QTRY_VERIFY(lossless->property("checked").toBool());
    QVERIFY(!quality->isEnabled());
    QVERIFY(resolution->isEnabled());
    QCOMPARE(resolution->property("editText").toString(), QString("300"));
    capture("classic-pdf-options-lossless");
    pressRenderedButton(pages);
    QTRY_VERIFY(range->hasActiveFocus() && !next->isEnabled());
    const auto *accessible = QAccessible::queryAccessibleInterface(range);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Page range"));
    QTest::keyClick(window, Qt::Key_4);
    QCOMPARE(range->property("text").toString(), QString("4"));
    QVERIFY(!next->isEnabled());
    QTest::keyClick(window, Qt::Key_Return);
    QVERIFY(!picker() && options->property("visible").toBool());
    capture("classic-pdf-page-options-invalid");
    cancel->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!options->property("visible").toBool() && document->hasActiveFocus());
    QVERIFY(exported.isEmpty());

    QVERIFY(commands->trigger("file.exportPdfOptions"));
    QTRY_VERIFY(options->property("visible").toBool());
    QVERIFY(jpeg->property("checked").toBool());
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(options->property("title").toString(), QString::fromUtf8("PDF 选项"));
    QTRY_COMPARE(losslessAccessible->text(QAccessible::Name), QString::fromUtf8("无损压缩"));
    QTRY_COMPARE(qualityAccessible->text(QAccessible::Name), QString::fromUtf8("质量:"));
    QTRY_COMPARE(resolutionAccessible->text(QAccessible::Name),
                 QString::fromUtf8("将图像分辨率更改为:"));
    QTRY_COMPARE(viewerAccessible->text(QAccessible::Name),
                 QString::fromUtf8("导出后查看 PDF"));
    viewPdf->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(viewPdf->property("checked").toBool());
    lossless->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(lossless->property("checked").toBool());
    pressRenderedButton(reduceImages);
    QTRY_VERIFY(!resolution->isEnabled());
    pressRenderedButton(pages);
    QTRY_VERIFY(range->hasActiveFocus());
    QCOMPARE(accessible->text(QAccessible::Name), QString::fromUtf8("页码范围"));
    QTest::keyClick(window, Qt::Key_3);
    QTRY_VERIFY(next->isEnabled());
    capture("classic-pdf-page-options-zh-cn");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(picker() && picker()->property("visible").toBool());
    QCOMPARE(picker()->property("pdfPageRange").toString(), QString("3"));
    QVERIFY(picker()->property("pdfLosslessImages").toBool());
    QCOMPARE(picker()->property("pdfJpegQuality").toInt(), 0);
    QCOMPARE(picker()->property("pdfImageResolution").toInt(), 0);
    QVERIFY(picker()->property("pdfViewAfterExport").toBool());
    QQuickItem *filename = nullptr;
    QTRY_VERIFY((filename = visibleFileNameField()));
    const QString name = "Selected Writer page.pdf";
    filename->forceActiveFocus();
    QGuiApplication::clipboard()->setText(name);
    QTest::keyClick(filename->window(), Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(filename->window(), Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(), name);
    const auto target = QUrl::fromLocalFile(temporary.path() + "/" + name);
    auto *accept = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(accept);
    pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), target);
    QCOMPARE(pdfViewer.urls, QList<QUrl>{target});
    QProcess oracle;
    oracle.start("pdftotext", {target.toLocalFile(), "-"});
    QVERIFY(oracle.waitForFinished(10000));
    QCOMPARE(oracle.exitCode(), 0);
    const auto rendered = QString::fromUtf8(oracle.readAllStandardOutput()).split(u'\f');
    QCOMPARE(rendered.size(), 2);
    QCOMPARE(rendered.first().trimmed(), QString("Right-page chapter starts here"));
    QVERIFY(rendered.last().isEmpty());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(session->documentUrl(), source);
    QVERIFY(session->readOnly() && !session->dirty());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(uiLanguage->setLocale("en"));
  }
  void classicPdfExportWorkflow() {
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source=temporary.path()+"/PDF UI source 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("mixed script formatting.odt"),source));
    const auto bytes=[](const QString &path) {QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy exported(session,&lm::DocumentSession::exportedPdf),saved(session,&lm::DocumentSession::saved);
    QPointer<QObject> picker;
    const auto currentPicker=[&] {return window->property("pdfExportDialog").value<QObject *>();};
    const auto cleanup=qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("pdf-export-failure");
      if (auto *dialog=currentPicker()) QMetaObject::invokeMethod(dialog,"close");
      if (auto *dialog=window->findChild<QObject *>("unsavedDocumentDialog")) QMetaObject::invokeMethod(dialog,"close");
      session->close(true);QCoreApplication::processEvents();
    });
    auto *action=commands->get("file.exportPdf");QVERIFY(action && action->enabled);
    auto *tool=findItem("tool-file.exportPdf");QVERIFY(tool && tool->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(tool);QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name), QStringLiteral("Export Directly as PDF"));
    pressRenderedButton(tool);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QQuickItem *filename=nullptr;QTRY_VERIFY((filename=visibleFileNameField()));
    QCOMPARE(filename->window(),window);QCOMPARE(picker->property("fileMode").toInt(),2);
    QCOMPARE(picker->property("nameFilters").toStringList(),QStringList{"PDF Document (*.pdf)"});
    const auto checkCancelLabel = [&](const QString &label) {
      QQuickItem *cancel = nullptr;
      QTRY_VERIFY((cancel = standardRoleButton(window->contentItem(), 1)));
      QTRY_COMPARE(cancel->property("text").toString(), label);
      auto *iface = QAccessible::queryAccessibleInterface(cancel);
      QVERIFY(iface);
      QTRY_COMPARE(iface->text(QAccessible::Name), label);
    };
    checkCancelLabel("Cancel");
    capture("classic-pdf-export-picker",true,filename->window());
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(exported.isEmpty() && saved.isEmpty() && !session->dirty());QCOMPARE(bytes(source),original);
    QSignalSpy selection(session,&lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll");session->requestSelection();QTRY_VERIFY(!selection.isEmpty());
    session->paste("PDF export 中文\nSecond line");QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto url=session->documentUrl();const auto title=session->title();
    const auto target=temporary.path()+"/PDF UI exported 中文.pdf";
    const auto openPicker=[&] {
      QVERIFY(commands->trigger("file.exportPdf"));
      QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
      QTRY_VERIFY((filename=visibleFileNameField()));
    };
    configure(0, 0, false, false, "zh");
    QTRY_COMPARE(accessible->text(QAccessible::Name), QStringLiteral("直接导出为 PDF"));
    pressRenderedButton(tool);
    QTRY_VERIFY((picker = currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{QStringLiteral("PDF 文档 (*.pdf)")});
    checkCancelLabel(QStringLiteral("取消"));
    capture("classic-pdf-export-picker-zh", true, filename->window());
    pressRenderedButton(standardRoleButton(window->contentItem(), 1));
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(exported.isEmpty() && saved.isEmpty() && session->dirty());
    QCOMPARE(bytes(source), original);
    configure(0, 0, false, false, "en");
    QTRY_COMPARE(accessible->text(QAccessible::Name), QStringLiteral("Export Directly as PDF"));
    const auto chooseName=[&](const QString &name) {
      filename->forceActiveFocus();QTRY_VERIFY(filename->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
      QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(),name);
    };
    const auto acceptPicker=[&] {
      auto *button=standardRoleButton(filename->window()->contentItem(),0);QVERIFY(button);
      pressRenderedButton(button);
    };
    openPicker();chooseName(QFileInfo(target).fileName());capture("classic-pdf-export-dirty-selection",true);
    acceptPicker();QTRY_COMPARE_WITH_TIMEOUT(exported.size(),1,10000);QVERIFY(exported.last()[0].toBool());
    QVERIFY(session->dirty() && !session->exportPending());QCOMPARE(saved.size(),0);QCOMPARE(bytes(source),original);
    QCOMPARE(session->documentUrl(),url);QCOMPARE(session->title(),title);QVERIFY(bytes(target).startsWith("%PDF-"));
    auto *notice=findItem("documentErrorNotice");QTRY_VERIFY(notice && notice->isVisible());
    QCOMPARE(notice->property("severity").toString(),QString("success"));
    QVERIFY(notice->property("text").toString().contains("Unsaved edits"));
    capture("classic-pdf-export-confirmed-unsaved");QTRY_VERIFY(document->hasActiveFocus());
    const auto before=bytes(target);
    openPicker();chooseName(QFileInfo(target).fileName());acceptPicker();
    QQuickItem *no=nullptr;QTRY_VERIFY((no=standardRoleButton(window->contentItem(),6)));
    capture("classic-pdf-export-overwrite",true);pressRenderedButton(no);
    QCOMPARE(bytes(target),before);QCOMPARE(exported.size(),1);QVERIFY(session->dirty());
    if (picker && picker->property("visible").toBool()) QMetaObject::invokeMethod(picker,"close");
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    // A real failure must reach the existing error notice without a Save ack.
    QFile blocker(temporary.path()+"/pdf-ui-blocker");QVERIFY(blocker.open(QIODevice::WriteOnly));blocker.write("owned blocker");blocker.close();
    openPicker();chooseName("pdf-ui-blocker/failure.pdf");acceptPicker();
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),2,10000);QVERIFY(!exported.last()[0].toBool());
    QVERIFY(session->dirty());QCOMPARE(saved.size(),0);QCOMPARE(bytes(source),original);
    QTRY_COMPARE(notice->property("severity").toString(),QString("error"));capture("classic-pdf-export-failure-notice");
    // Default export is independent of Save. Own helper signals make the busy
    // UI checks deterministic rather than racing a fast export completion.
#ifdef Q_OS_UNIX
    const auto pid=pid_t(session->engineProcessId());QVERIFY(pid>0);QVERIFY(::kill(pid,SIGSTOP)==0);
    const auto resume=qScopeGuard([&] {if(session->engineProcessId()==pid)::kill(pid,SIGCONT);});
#endif
    openPicker();chooseName(QFileInfo(target).fileName());acceptPicker();
    QQuickItem *yes=nullptr;QTRY_VERIFY((yes=standardRoleButton(window->contentItem(),5)));pressRenderedButton(yes);
#ifdef Q_OS_UNIX
    QTRY_VERIFY(session->exportPending());QVERIFY(!action->enabled && !commands->get("file.save")->enabled && !commands->get("file.saveAs")->enabled);
    session->close();auto *protection=window->findChild<QObject *>("unsavedDocumentDialog");QVERIFY(protection);
    QTRY_VERIFY(protection->property("visible").toBool());
    QVERIFY(!findItem("protectionSave")->isEnabled() && !findItem("protectionDiscard")->isEnabled());
    pressRenderedButton(findItem("protectionSave"));
    pressRenderedButton(findItem("protectionDiscard"));
    for(const auto name:{"protectionSave","protectionDiscard"}) {
      findItem(name)->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    }
    QVERIFY(protection->property("visible").toBool() && session->ready() && session->dirty() && session->exportPending());
    QCOMPARE(saved.size(),0); QCOMPARE(exported.size(),2); QCOMPARE(bytes(source),original);
    QVERIFY(!window->property("waitingForSave").toBool());
    capture("classic-pdf-export-close-protection");pressRenderedButton(findItem("protectionCancel"));
    QTRY_VERIFY(!protection->property("visible").toBool());QVERIFY(session->ready());
    session->paste(" Later edit");QVERIFY(::kill(pid,SIGCONT)==0);
#else
    session->paste(" Later edit");
#endif
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),3,10000);QVERIFY(exported.last()[0].toBool());
    QVERIFY(session->dirty());QCOMPARE(saved.size(),0);QCOMPARE(bytes(source),original);QCOMPARE(session->documentUrl(),url);
    QTRY_VERIFY(commands->get("file.save")->enabled);QVERIFY(commands->trigger("file.save"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_pdf_export.py"),target,source});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if (const auto evidence=qEnvironmentVariable("LM_EXPORT_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(target,evidence+"/ui-pdf-export.pdf"));QVERIFY(QFile::copy(source,evidence+"/ui-save-after-pdf.odt"));
    }
    session->open(url);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());
    selection.clear();commands->trigger("edit.selectAll");session->requestSelection();QTRY_VERIFY(!selection.isEmpty());
    QCOMPARE(selection.last()[0].toString().trimmed(),QString("PDF export 中文\nSecond line Later edit"));capture("classic-pdf-export-editable-reopened");
    // Palette and official nested menu use the direct Registry identity,
    // separate from the options entry.
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
    auto *search=findItem("paletteSearch");QTRY_VERIFY(search && search->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Export Directly as PDF");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());QTRY_VERIFY((filename=visibleFileNameField()));
    QTest::keyClick(filename->window(),Qt::Key_Escape);QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu=window->findChild<QObject *>("classicReferenceMenu");QVERIFY(menu);
    QTRY_VERIFY(menu->property("visible").toBool());
    auto *chrome=findItem("classicChrome");auto *entries=findItem("classicMenuEntries");QVERIFY(chrome && entries);
    // Derive the official row from the same immutable menu reference used by
    // the structural test; currentItems can be a converted QVariantList.
    const auto menus=chrome->property("menus").value<QJSValue>().toVariant().toList();QVERIFY(!menus.isEmpty());
    const auto list=menus.first().toMap()["children"].toList();int exportIndex=-1;
    for(int i=0;i<list.size();++i) if(list[i].toMap()["uno"].toString()==".uno:ExportAsMenu") exportIndex=i;
    QVERIFY(exportIndex>=0);QVERIFY(QMetaObject::invokeMethod(entries,"positionViewAtIndex",Q_ARG(int,exportIndex),Q_ARG(int,0)));
    QQuickItem *submenu=nullptr;QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:ExportAsMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-file.exportPdf")) && entry->isVisible());
    auto *options = findItem("classic-menu-entry-file.exportPdfOptions");
    QVERIFY(options && options->isEnabled());
    capture("classic-pdf-export-official-menu");pressRenderedButton(entry);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    const auto epoch=session->documentEpoch();session->open(url);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->documentEpoch()!=epoch);QTRY_VERIFY(!picker || !picker->property("visible").toBool());QCOMPARE(exported.size(),3);
    const auto readonly=temporary.path()+"/readonly PDF UI.odt";QVERIFY(QFile::copy(dir.filePath("readonly formatting.odt"),readonly));
    const auto readonlyBytes=bytes(readonly);session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly() && action->enabled);
    openPicker();chooseName("readonly UI.pdf");acceptPicker();QTRY_COMPARE_WITH_TIMEOUT(exported.size(),4,10000);QVERIFY(exported.last()[0].toBool());
    QVERIFY(session->readOnly() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);QCOMPARE(session->documentUrl(),QUrl::fromLocalFile(readonly));capture("classic-pdf-export-readonly");
    for(const auto useEnter:{true,false}) {
      const auto name=useEnter ? QString("keyboard PDF Enter 中文.pdf") : QString("keyboard PDF Space 中文.pdf");
      const auto expected=QUrl::fromLocalFile(temporary.path()+"/"+name);
      openPicker();chooseName(name); const auto count=exported.size();
      if(useEnter) {
        QTest::keyClick(filename->window(),Qt::Key_Return);
        QTRY_COMPARE(picker->property("selectedFile").toUrl(),expected);
        QCOMPARE(exported.size(),count);
      }
      auto *saveButton=standardRoleButton(filename->window()->contentItem(),0);QVERIFY(saveButton);
      for(int i=0;i<8 && !saveButton->hasActiveFocus();++i) QTest::keyClick(filename->window(),Qt::Key_Tab);
      QTRY_VERIFY(saveButton->hasActiveFocus());
      QTest::keyClick(filename->window(),useEnter ? Qt::Key_Return : Qt::Key_Space);
      QTRY_COMPARE_WITH_TIMEOUT(exported.size(),count+1,10000);
      QVERIFY(exported.last()[0].toBool());QCOMPARE(exported.last()[1].toUrl(),expected);
      QVERIFY(bytes(expected.toLocalFile()).startsWith("%PDF-"));QCOMPARE(bytes(readonly),readonlyBytes);
      QCOMPARE(session->documentUrl(),QUrl::fromLocalFile(readonly));QVERIFY(session->readOnly() && !session->dirty());
    }
    session->close();QTRY_VERIFY(!session->ready());QVERIFY(!action->enabled);QTRY_VERIFY(currentPicker()==nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("pdfExportDialog").size(),0);
  }
  void classicSaveAsPickerWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode", false); window->setProperty("scaleMode", false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source=temporary.path()+"/Save As UI 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("mixed script formatting.odt"),source));
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView"); QVERIFY(document);
    document->forceActiveFocus(); QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy saved(session,&lm::DocumentSession::saved);
    // Failure evidence must survive, but a failed modal workflow must not
    // leave its window or document active in the rest of the shared suite.
    const auto cleanup = qScopeGuard([&] {
      auto *dialog=window->property("saveAsDialog").value<QObject *>();
      if (QTest::currentTestFailed()) {
        QJsonObject state{{"ready",session->ready()},{"dirty",session->dirty()},
                         {"savedSignals",saved.size()},{"pickerVisible",dialog && dialog->property("visible").toBool()}};
        if (dialog) state["selectedFileName"]=QFileInfo(dialog->property("selectedFile").toUrl().toLocalFile()).fileName();
        // Observe the original failed value and the first fully rendered,
        // Ready folder model separately. This never rewrites a filename or
        // retries the original assertion: the failure remains a failure.
        if (dialog && dialog->property("visible").toBool()) {
          if (auto *filename=visibleFileNameField()) {
            state["afterModelReadySelectedFileName"] = QFileInfo(dialog->property("selectedFile").toUrl().toLocalFile()).fileName();
            state["afterModelReadyEditorText"] = filename->property("text").toString();
            for (auto *item:filename->window()->findChildren<QQuickItem *>("fileDialogListView"))
              if (item->isVisible()) {
                state["afterModelReadyViewCount"] = item->property("count").toInt();
                if (auto *model=item->property("model").value<QObject *>())
                  state["afterModelReadyStatus"] = model->property("status").toInt();
                break;
              }
          }
        }
        QFile file(evidence+"/save-as-failure-state.json");
        if (file.open(QIODevice::WriteOnly)) file.write(QJsonDocument(state).toJson());
        for (auto *win:QGuiApplication::allWindows())
          if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
            capture(QString("save-as-failure-surface-%1").arg(quick==window ? "application" : "dialog"),true,quick);
      }
      if (dialog) QMetaObject::invokeMethod(dialog,"close");
      if (auto *warning=window->findChild<QObject *>("saveAsFormatWarning")) QMetaObject::invokeMethod(warning,"close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    QPointer<QObject> picker;
    const auto currentPicker = [&]() -> QObject * {
      return window->property("saveAsDialog").value<QObject *>();
    };
    const auto filterIndex = [&]() {
      auto *current=picker ? picker->property("selectedNameFilter").value<QObject *>() : nullptr;
      return current ? current->property("index").toInt() : -1;
    };
    auto *action=commands->get("file.saveAs"); QVERIFY(action && action->enabled);
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QCOMPARE(picker->property("fileMode").toInt(),2);
    QCOMPARE(picker->property("selectedFile").toUrl(),QUrl::fromLocalFile(source));
    QQuickItem *filename=nullptr; QTRY_VERIFY((filename=visibleFileNameField()));
    auto *surface=filename->window(); QVERIFY(surface);
    // The public Item fallback shares the application window. A separate
    // quick dialog window can steal initial file selection on activation.
    QCOMPARE(picker->property("popupType").toInt(),0); // Popup.Item
    QCOMPARE(surface,window);
    capture("classic-save-as-picker",false,surface);
    QTest::keyClick(surface,Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QVERIFY(saved.isEmpty() && !session->dirty());
    QTRY_VERIFY(document->hasActiveFocus());
    const auto bytes = [](const QString &path) {
      QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    const auto target = temporary.path()+"/另存 UI.docx";
    // Select a real filter with keyboard input, then paste a Unicode filename
    // into the platform fallback's actual text field. Calling accept() would
    // bypass the behavior and overwrite confirmation this test must exercise.
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QQuickItem *filter=nullptr;
    for (auto *item:filename->parentItem()->childItems())
      if (QByteArray(item->metaObject()->className()).contains("ComboBox")) filter=item;
    QVERIFY(filter); filter->forceActiveFocus(); QTRY_VERIFY(filter->hasActiveFocus());
    QTest::keyClick(filter->window(),Qt::Key_End);
    QTRY_COMPARE(filterIndex(),1);
    waitForFilePickerModel(filename);
    filename->forceActiveFocus(); QGuiApplication::clipboard()->setText(QFileInfo(target).fileName());
    QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QFileInfo(target).fileName());
    QQuickItem *saveButton=nullptr; QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0)));
    capture("classic-save-as-docx-selection",true,filename->window());
    pressRenderedButton(saveButton);
    auto *warning=window->findChild<QObject *>("saveAsFormatWarning"); QVERIFY(warning);
    QTRY_VERIFY(warning->property("visible").toBool());
    QCOMPARE(saved.size(),0); QVERIFY(!QFile::exists(target));
    capture("classic-save-as-format-warning");
    for (const auto &config:QList<QList<int>>{{0,0,0,0,1440},{1,1,1,0,800},{0,2,0,0,390},{1,2,1,1,390}}) {
      configure(config[0],config[1],config[2],config[3],config[4]==390 ? "zh" : "en");
      window->resize(config[4],760);
      auto *keep=findItem("saveAsUseOdt"); auto *use=findItem("saveAsUseDocx");
      QVERIFY(keep && use); checkLabels(window->contentItem());
      for (auto *button:{keep,use,findItem("saveAsFormatCancel")}) {
        QVERIFY(button && button->isVisible() && button->isEnabled());
        QTRY_VERIFY(([&] {
          const auto bounds=button->mapRectToScene(QRectF(0,0,button->width(),button->height()));
          return bounds.left()>=0 && bounds.right()<=window->width() && bounds.top()>=0 && bounds.bottom()<=window->height();
        })());
        auto *accessible=QAccessible::queryAccessibleInterface(button); QVERIFY(accessible);
        QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
      }
      capture(QString("classic-save-as-warning-%1-%2-%3-%4").arg(config[0]).arg(config[1]).arg(config[3]).arg(config[4]));
    }
    configure(0,0,false,false,"en"); window->resize(1440,900);
    auto *docxButton=findItem("saveAsUseDocx"); QVERIFY(docxButton); pressRenderedButton(docxButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000); QVERIFY(saved.last().first().toBool());
    QCOMPARE(QFileInfo(session->documentUrl().toLocalFile()).canonicalFilePath(),QFileInfo(target).canonicalFilePath());
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(source),original); QVERIFY(!bytes(target).isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());
    const auto targetBefore=bytes(target);
    // An existing destination must offer a separate overwrite choice. Reject
    // it first and prove neither the bytes nor the save acknowledgement change.
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    capture("classic-save-as-existing-target-before-confirm",true,filename->window());
    QTRY_VERIFY(picker->property("selectedFile").toUrl().isLocalFile());
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QQuickItem *noButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((noButton=standardRoleButton(quick->contentItem(),6))) return true;
      return false;
    })());
    capture("classic-save-as-overwrite-confirmation",true,noButton->window());
    pressRenderedButton(noButton);
    QCOMPARE(saved.size(),1); QCOMPARE(bytes(target),targetBefore);
    if (picker && picker->property("visible").toBool()) {
      QTRY_VERIFY((filename=visibleFileNameField()));
      QTest::keyClick(filename->window(),Qt::Key_Escape);
    }
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    // Confirm the same existing destination after an actual edit.
    session->paste(" UI overwrite 中文"); QVERIFY(session->dirty());
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QQuickItem *yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton);
    QTRY_VERIFY(warning->property("visible").toBool());
    // Cancelling the format warning is another no-save boundary, even after
    // the destination's overwrite choice has already been confirmed.
    auto *cancelFormat=findItem("saveAsFormatCancel"); QVERIFY(cancelFormat); pressRenderedButton(cancelFormat);
    QTRY_VERIFY(!warning->property("visible").toBool());
    QCOMPARE(saved.size(),1); QCOMPARE(bytes(target),targetBefore); QVERIFY(session->dirty());
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton); QTRY_VERIFY(warning->property("visible").toBool());
    docxButton=findItem("saveAsUseDocx"); QVERIFY(docxButton); pressRenderedButton(docxButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000); QVERIFY(saved.last().first().toBool());
    QVERIFY(!session->dirty()); QVERIFY(bytes(target)!=targetBefore); QCOMPARE(bytes(source),original);
    QTRY_VERIFY(document->hasActiveFocus());
    session->open(QUrl::fromLocalFile(target)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QSignalSpy selection(session,&lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll"); session->requestSelection(); QTRY_VERIFY(!selection.isEmpty());
    QVERIFY(selection.last().first().toString().contains(" UI overwrite 中文"));
    document->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs()>=0 && session->pendingTileCount()==0,10000);
    capture("classic-save-as-docx-reopened");
    // Choose ODT from the foreign-format warning. An existing ODT needs a NEW
    // overwrite confirmation; the old DOCX confirmation cannot authorize it.
    const auto odtTarget=temporary.path()+"/另存 UI.odt";
    QFile odtGuard(odtTarget); QVERIFY(odtGuard.open(QIODevice::WriteOnly));
    odtGuard.write("owned ODT destination guard"); odtGuard.close();
    const auto guardedOdt=bytes(odtTarget);
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton); QTRY_VERIFY(warning->property("visible").toBool());
    auto *odtButton=findItem("saveAsUseOdt"); QVERIFY(odtButton); pressRenderedButton(odtButton);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool()); QCOMPARE(saved.size(),2);
    QTRY_COMPARE(filterIndex(),0);
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_COMPARE(filename->property("text").toString(),QFileInfo(odtTarget).fileName());
    // Qt 6.11.2's fallback can seed a filename while its unfiltered initial
    // index lies outside the filtered list. Preserve that negative evidence;
    // this path verifies a real user's explicit filename commit, not an
    // assertion that native automatic preselection works with mixed files.
    filename->forceActiveFocus();QTRY_VERIFY(filename->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QFileInfo(odtTarget).fileName());
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QFileInfo(odtTarget).fileName());QTest::keyClick(window,Qt::Key_Tab);
    QCOMPARE(picker->property("selectedFile").toUrl(),QUrl::fromLocalFile(odtTarget));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    noButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((noButton=standardRoleButton(quick->contentItem(),6))) return true;
      return false;
    })());
    pressRenderedButton(noButton); QCOMPARE(bytes(odtTarget),guardedOdt); QCOMPARE(saved.size(),2);
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),3,10000); QVERIFY(saved.last().first().toBool());
    QCOMPARE(QFileInfo(session->documentUrl().toLocalFile()).canonicalFilePath(),odtTarget);
    QVERIFY(!session->dirty()); QCOMPARE(bytes(source),original); QVERIFY(bytes(odtTarget)!=guardedOdt);
    capture("classic-save-as-odt-return");
    // A pending dialog belongs to one document epoch, including reopening the
    // same filename. No stale target may be applied to the replacement document.
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    const auto epoch=session->documentEpoch();
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->documentEpoch()!=epoch); QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(saved.size(),3); QCOMPARE(bytes(source),original);
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool()); QTRY_VERIFY((filename=visibleFileNameField()));
    const auto oldDocxBytes=bytes(target);
    filter=nullptr;
    for (auto *item:filename->parentItem()->childItems())
      if (QByteArray(item->metaObject()->className()).contains("ComboBox")) filter=item;
    QVERIFY(filter); filter->forceActiveFocus(); QTRY_VERIFY(filter->hasActiveFocus());
    QTest::keyClick(filter->window(),Qt::Key_End);
    QTRY_COMPARE(filterIndex(),1);
    waitForFilePickerModel(filename);
    filename->forceActiveFocus(); QTRY_VERIFY(filename->hasActiveFocus());
    QGuiApplication::clipboard()->setText("stale warning.docx");
    QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QString("stale warning.docx"));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QTRY_VERIFY(warning->property("visible").toBool());
    QCOMPARE(warning->property("target").toUrl(),QUrl::fromLocalFile(temporary.path()+"/stale warning.docx"));
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY(!warning->property("visible").toBool()); QCOMPARE(saved.size(),3);
    QVERIFY(!QFile::exists(temporary.path()+"/stale warning.docx"));
    QCOMPARE(bytes(target),oldDocxBytes);
    for (const auto useEnter : {true,false}) {
      QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
      QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
      QTRY_VERIFY((filename=visibleFileNameField())); filename->forceActiveFocus();
      QTRY_VERIFY(filename->hasActiveFocus());
      const auto name=useEnter ? QString("keyboard Enter 中文.odt") : QString("keyboard Tab Space 中文.odt");
      const auto expected=QUrl::fromLocalFile(temporary.path()+"/"+name);
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
      QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(),name);
      const auto count=saved.size();
      if(useEnter) {
        // Qt's public fallback TextField commits on Return; it is not a
        // default Save button. Verify that commit independently, then use
        // actual Tab navigation and Return on the actual Save button.
        QTest::keyClick(filename->window(),Qt::Key_Return);
        QTRY_COMPARE(picker->property("selectedFile").toUrl(),expected);
        QCOMPARE(saved.size(),count);
      }
      QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0)));
      for(int i=0;i<8 && !saveButton->hasActiveFocus();++i) QTest::keyClick(filename->window(),Qt::Key_Tab);
      QTRY_VERIFY(saveButton->hasActiveFocus());
      QTest::keyClick(filename->window(),useEnter ? Qt::Key_Return : Qt::Key_Space);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000); QVERIFY(saved.last()[0].toBool());
      QCOMPARE(session->documentUrl(),expected); QVERIFY(QFile::exists(expected.toLocalFile())); QVERIFY(!session->dirty());
      QCOMPARE(bytes(target),oldDocxBytes);
    }
    // The File menu is the official primary entry, including its unchanged
    // source order. A palette/menu launch must not steal the modal's focus.
    auto *fileMenu=findItem("classic-menu-0"); QVERIFY(fileMenu); pressRenderedButton(fileMenu);
    QQuickItem *menuEntry=nullptr; QTRY_VERIFY((menuEntry=findItem("classic-menu-entry-file.saveAs")) && menuEntry->isVisible());
    QVERIFY(menuEntry->isEnabled()); pressRenderedButton(menuEntry);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    fileMenu->forceActiveFocus(); QVERIFY(!document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool()); QTRY_VERIFY((filename=visibleFileNameField()));
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
    auto *paletteSearch=findItem("paletteSearch"); QTRY_VERIFY(paletteSearch && paletteSearch->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Save As");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Return); QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    filename->forceActiveFocus(); QTRY_VERIFY(filename->hasActiveFocus());
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    // Read-only means no mutation/in-place save, but a genuine new copy is
    // still a usable Save As operation. The import's readonly flag stays true.
    const auto readonly=temporary.path()+"/Read only UI 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),readonly));
    const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY(session->readOnly()); QVERIFY(action->enabled); document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    filename->forceActiveFocus(); QGuiApplication::clipboard()->setText("readonly copy 中文.odt");
    QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QString("readonly copy 中文.odt"));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),6,10000); QVERIFY(saved.last().first().toBool());
    QVERIFY(session->readOnly() && !session->dirty()); QCOMPARE(bytes(readonly),readonlyBytes);
    QVERIFY(QFile::exists(temporary.path()+"/readonly copy 中文.odt"));
    session->close(); QTRY_VERIFY(!session->ready()); QVERIFY(!action->enabled);
    QTRY_VERIFY(currentPicker()==nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("saveAsDialog").size(),0);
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
  app.setApplicationName("ClassicExportMetadataUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicExportMetadataUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicExportMetadataUiTests.moc"
