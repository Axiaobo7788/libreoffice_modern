// Classic UI search, replace, regex, page navigation & pending-cancellation fault workflows.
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
#include "tests/support/SessionTestAccess.h"
#include <QWheelEvent>
#ifdef Q_OS_UNIX
#include <csignal>
#endif

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicSearchNavigationUiTests : public QObject {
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
  void classicPhysicalPageNavigation_data() {
    QTest::addColumn<int>("skin");QTest::addColumn<int>("density");QTest::addColumn<int>("width");QTest::addColumn<bool>("readonly");
    QTest::newRow("classic-compact-desktop")<<0<<0<<1440<<false;
    QTest::newRow("classic-standard-desktop")<<0<<1<<1280<<false;
    QTest::newRow("classic-readonly-desktop")<<0<<1<<1440<<true;
    QTest::newRow("md3-touch-tablet")<<1<<2<<800<<false;
    QTest::newRow("readonly-phone")<<1<<1<<390<<true;
  }
  void classicPhysicalPageNavigation() {
    QFETCH(int,skin);QFETCH(int,density);QFETCH(int,width);QFETCH(bool,readonly);
    const auto name=QString::fromLatin1(QTest::currentDataTag());
    configure(skin,density,skin==1,readonly,readonly?"zh":"en");window->resize(width,width<800?760:900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Go to page UI "+name+" 中文.odt";
    const auto fixture=qEnvironmentVariable("LM_TEST_DOCUMENT");
    QVERIFY(QFile::copy(readonly ? QFileInfo(fixture).dir().filePath("readonly multi-page.odt") : fixture,source));
    QFile file(source);QVERIFY(file.open(QIODevice::ReadOnly));const auto original=file.readAll();file.close();
    auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("go-to-page-failure-"+name);session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);document->forceActiveFocus();
    auto *action=commands->get("edit.gotoPage");QVERIFY(action);QTRY_VERIFY(action->enabled && session->pageNavigationAvailable());
    QCOMPARE(session->currentPhysicalPage(),1);QCOMPARE(session->physicalPageCount(),8);QCOMPARE(session->readOnly(),readonly);
    QSignalSpy selectedFind(session,&lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("Architecture validation",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selectedFind.size(),1,10000);QVERIFY(selectedFind.last()[2].toBool());
    QTRY_VERIFY(session->textSelectionValid() && session->anchorPosition()!=session->cursorPosition());
    QTRY_VERIFY(session->pageNavigationAvailable() && action->enabled);QVERIFY(!session->dirty());
    QSignalSpy navigated(session,&lm::DocumentSession::pageNavigationFinished),triggered(commands,&lm::CommandRegistry::triggered);
    auto *dialog=window->findChild<QObject *>("goToPageDialog");QVERIFY(dialog && !dialog->property("visible").toBool());
    if(width>=1280) {
      pressRenderedButton(findItem("classic-menu-1"));auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int n=0;n<40;++n){auto *entry=list->property("currentItem").value<QQuickItem *>();if(entry && entry->objectName()=="classic-menu-entry-edit.gotoPage")break;QTest::keyClick(window,Qt::Key_Down);}
      auto *entry=list->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->objectName()=="classic-menu-entry-edit.gotoPage");
      if(width==1440)pressRenderedButton(entry);else QTest::keyClick(window,Qt::Key_Return);
    } else if(readonly)QTest::keyClick(window,Qt::Key_F5,Qt::ControlModifier|Qt::ShiftModifier);
    else QTest::keyClick(window,Qt::Key_G,Qt::ControlModifier);
    QTRY_VERIFY(dialog->property("visible").toBool());QCOMPARE(triggered.size(),1);
    auto *number=findItem("goToPageNumber"),*accept=findItem("goToPageAccept"),*cancel=findItem("goToPageCancel");QVERIFY(number && accept && cancel);
    auto *field=number->property("contentItem").value<QQuickItem *>();QVERIFY(field);QTRY_VERIFY(field->hasActiveFocus());
    QCOMPARE(number->property("value").toInt(),1);QCOMPARE(number->property("to").toInt(),8);
    auto *accessible=QAccessible::queryAccessibleInterface(number);QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    const auto type=[&](const QString &text){field->forceActiveFocus();QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);};
    type("9");QVERIFY(!field->property("acceptableInput").toBool());QVERIFY(!accept->isEnabled());
    QTest::keyClick(window,Qt::Key_Return);QVERIFY(navigated.isEmpty() && dialog->property("visible").toBool());
    type("8");QTRY_COMPARE(number->property("value").toInt(),8);QVERIFY(accept->isEnabled());checkLabels(dialog->property("contentItem").value<QQuickItem *>());capture("classic-go-to-page-open-"+name);
    if(width>=1280)QTest::keyClick(window,Qt::Key_Return);
    else if(readonly){accept->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    else pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY2(navigated.last()[4].toString().isEmpty(),qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());QTRY_COMPARE(session->currentPhysicalPage(),8);
    // LOK reports a zero-width caret, so QRectF::intersects is always false.
    // Verify the actual painted caret is fully inside the document viewport.
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle()));
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000);QVERIFY(!session->dirty());capture("classic-go-to-page-last-"+name);
    if (width >= 1280) {
      auto *pageStatus = findItem("statusBarPageDetail");
      auto *modifiedStatus = findItem("statusBarModifiedStatus");
      QVERIFY(pageStatus && modifiedStatus);
      QTRY_VERIFY(pageStatus->isVisible() && pageStatus->isEnabled());
      auto *pageAccessible = QAccessible::queryAccessibleInterface(pageStatus);
      QVERIFY(pageAccessible && !pageAccessible->state().disabled);
      QCOMPARE(pageAccessible->role(), QAccessible::PushButton);
      QCOMPARE(pageAccessible->text(QAccessible::Name), session->pageStatus());
      QCOMPARE(pageAccessible->text(QAccessible::Description),
               readonly ? QString::fromUtf8("打开“转到页”对话框")
                        : QString("Open the Go to Page dialog"));
      const auto activation = triggered.size();
      if (width == 1440) {
        pressRenderedButton(pageStatus);
      } else {
        modifiedStatus->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Tab);
        QTRY_VERIFY(pageStatus->hasActiveFocus() && pageAccessible->state().focused);
        QTest::keyClick(window, Qt::Key_Space);
      }
      QTRY_COMPARE(triggered.size(), activation + 1);
      QCOMPARE(triggered.last()[0].toString(), QString("edit.gotoPage"));
    } else {
      QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier);
    }
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(number->property("value").toInt(), 8);
    QTRY_VERIFY(field->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(cancel->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());QCOMPARE(navigated.size(),1);
    QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),original);file.close();QVERIFY(!session->dirty());
    QTest::keyClick(window,Qt::Key_G,Qt::ControlModifier);QTRY_VERIFY(dialog->property("visible").toBool());session->close();QTRY_VERIFY(!dialog->property("visible").toBool());QVERIFY(!action->enabled);
  }
  void classicFindWorkflow_data() {
    QTest::addColumn<int>("skin"); QTest::addColumn<int>("density"); QTest::addColumn<int>("width"); QTest::addColumn<bool>("readonly");
    QTest::newRow("classic-desktop") << 0 << 0 << 1440 << false;
    QTest::newRow("md3-tablet") << 1 << 2 << 800 << false;
    QTest::newRow("readonly-phone") << 1 << 1 << 390 << true;
  }
  void classicFindWorkflow() {
    QFETCH(int,skin);QFETCH(int,density);QFETCH(int,width);QFETCH(bool,readonly);
    const auto name=QString::fromLatin1(QTest::currentDataTag());
    configure(skin,density,skin==1,readonly,readonly?"zh":"en");window->resize(width,width<800?760:900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Find UI "+name+" 中文.odt";
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(readonly?"readonly search.odt":"search validation.odt");
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &p){QFile f(p);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("find-failure-"+name);session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);document->forceActiveFocus();
    QTRY_VERIFY(session->findAvailable() && commands->get("edit.find")->enabled);QCOMPARE(session->readOnly(),readonly);
    QSignalSpy found(session,&lm::DocumentSession::findFinished),
        foundAll(session,&lm::DocumentSession::findAllFinished),
        triggered(commands,&lm::CommandRegistry::triggered);
    auto *bar=findItem("classicFindBar");QVERIFY(bar && !bar->isVisible());
    if(width==1440) {
      pressRenderedButton(findItem("classic-menu-1"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int i=0;i<32;++i){auto *entry=list->property("currentItem").value<QQuickItem *>();if(entry && entry->objectName()=="classic-menu-entry-edit.find")break;QTest::keyClick(window,Qt::Key_Down);}
      QTRY_VERIFY(list->property("currentItem").value<QQuickItem *>() && list->property("currentItem").value<QQuickItem *>()->objectName()=="classic-menu-entry-edit.find");
      QTest::keyClick(window,Qt::Key_Return);
    }
    else QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    QTRY_VERIFY(bar->isVisible());auto *query=findItem("find-query");QVERIFY(query);QTRY_VERIFY(query->hasActiveFocus());
    const auto feedbackIsVisible = [&] {
      auto *result = findItem("find-result-label");
      if (!result || !result->isVisible() || result->width() <= 0 || result->height() <= 0)
        return false;
      const auto feedbackRect = result->mapRectToItem(
          bar, QRectF(0, 0, result->width(), result->height()));
      return QRectF(0, 0, bar->width(), bar->height()).contains(feedbackRect) &&
             query->hasActiveFocus() && !result->hasActiveFocus();
    };
    QCOMPARE(triggered.size(),1);QVERIFY(!findItem("find-next")->isEnabled());
    QVERIFY(findItem("find-all-reference") && !findItem("find-all-reference")->isEnabled());
    auto *diacritics = findItem("find-match-diacritics");
    QVERIFY(diacritics && diacritics->isEnabled() && !diacritics->property("checked").toBool());
    QVERIFY(findItem("find-replace") && findItem("find-replace")->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(query);QVERIFY(accessible);QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    const auto type=[&](const QString &text){query->forceActiveFocus();QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(query->property("text").toString(),text);};
    auto *initialCase=findItem("find-match-case");if(initialCase->property("checked").toBool()) { initialCase->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(!initialCase->property("checked").toBool()); }
    type("alpha");QTRY_VERIFY(findItem("find-all-reference")->isEnabled());capture("classic-find-initial-"+name);
    int count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);
    QCOMPARE(found.last()[3].toString(),QString("Alpha"));QVERIFY(found.last()[5].toString().isEmpty() && query->hasActiveFocus() && !session->dirty());
    const auto rect=found.last()[4].toRectF();QTRY_VERIFY(document->documentRectToItem(rect).intersects(QRectF(0,0,document->width(),document->height())));
    count=found.size();QTest::keyClick(window,Qt::Key_F3);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("alpha"));
    count=found.size();QTest::keyClick(window,Qt::Key_Return,Qt::ShiftModifier);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("Alpha"));
    if(width>=800) {
      count=found.size();pressRenderedButton(findItem("find-next"));QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("alpha"));
      auto *previous=findItem("find-previous");previous->forceActiveFocus();count=found.size();QTest::keyClick(window,Qt::Key_Space);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("Alpha"));QTRY_VERIFY(query->hasActiveFocus());
      auto *match=findItem("find-match-case");match->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(match->property("checked").toBool());
      type("alpha");count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("alpha"));
    }
    auto *allCase=findItem("find-match-case");QVERIFY(allCase);
    if(allCase->property("checked").toBool()){allCase->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(!allCase->property("checked").toBool());}
    type("alpha");auto *findAll=findItem("find-all-reference");QVERIFY(findAll && findAll->isEnabled());
    auto *findAllAccessible=QAccessible::queryAccessibleInterface(findAll);QVERIFY(findAllAccessible && !findAllAccessible->text(QAccessible::Name).isEmpty());
    findAll->forceActiveFocus();const auto allCount=foundAll.size();
    if(width>=1280)pressRenderedButton(findAll);else QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(foundAll.size(),allCount+1,10000);QCOMPARE(foundAll.last()[2].toInt(),3);
    QVERIFY(foundAll.last()[4].toString().isEmpty() && query->hasActiveFocus() && !session->dirty());
    const auto allBounds=foundAll.last()[3].toRectF();QVERIFY(!allBounds.isEmpty());
    QTRY_VERIFY(document->documentRectToItem(allBounds).intersects(QRectF(0,0,document->width(),document->height())));
    QTRY_VERIFY(bar->property("resultText").toString().contains("3"));
    QTRY_VERIFY(feedbackIsVisible());
    QCOMPARE(bar->property("matchedText").toString(),QString());capture("classic-find-all-"+name);
    type("中文查找");count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("中文查找"));capture("classic-find-chinese-"+name);
    type("NO_MATCH_UI_BA72");count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QVERIFY(!found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QTRY_VERIFY(!bar->property("resultText").toString().isEmpty());
    QTRY_VERIFY(feedbackIsVisible());
    capture("classic-find-not-found-"+name);QVERIFY(!session->dirty());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);QTRY_COMPARE(query->property("selectedText").toString(),QString("NO_MATCH_UI_BA72"));
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!bar->isVisible() && document->hasActiveFocus());
    // Find must not capture the official document-level F3/Shift+F3 bindings.
    count=found.size();QTest::keyClick(window,Qt::Key_F3);QTest::keyClick(window,Qt::Key_F3,Qt::ShiftModifier);QCoreApplication::processEvents();QCOMPARE(found.size(),count);QVERIFY(!bar->isVisible());
    QCOMPARE(bytes(source),original);QVERIFY(!session->dirty());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);QTRY_VERIFY(bar->isVisible());
    session->close(true);QTRY_VERIFY(!bar->isVisible());QVERIFY(!commands->get("edit.find")->enabled);
    QCOMPARE(bytes(source),original);
  }
  void classicFindDiacritics() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Classic diacritic search.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("diacritic search.odt");
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->findAvailable(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
    auto *query = findItem("find-query");
    auto *diacritics = findItem("find-match-diacritics");
    auto *matchCase = findItem("find-match-case");
    auto *allButton = findItem("find-all-reference");
    QTRY_VERIFY(query && diacritics && matchCase && allButton && query->hasActiveFocus());
    const auto previousMatchCase = matchCase->property("checked");
    auto restoreMatchCase = qScopeGuard([&] { matchCase->setProperty("checked", previousMatchCase); });
    QVERIFY(matchCase->setProperty("checked", false));
    auto *accessible = QAccessible::queryAccessibleInterface(diacritics);
    QVERIFY(accessible && accessible->role() == QAccessible::CheckBox);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Match Diacritics"));
    QVERIFY(!accessible->state().checked && !accessible->state().disabled);
    for (const auto key : {Qt::Key_C, Qt::Key_A, Qt::Key_F, Qt::Key_E})
      QTest::keyClick(window, key);
    QTRY_VERIFY(allButton->isEnabled());
    QSignalSpy all(session, &lm::DocumentSession::findAllFinished);
    const auto findAll = [&](int count, const QString &image) {
      const auto size = all.size();
      pressRenderedButton(allButton);
      QTRY_COMPARE_WITH_TIMEOUT(all.size(), size + 1, 10000);
      QVERIFY2(all.last()[4].toString().isEmpty(), qPrintable(all.last()[4].toString()));
      QCOMPARE(all.last()[2].toInt(), count);
      QTRY_VERIFY(query->hasActiveFocus() && session->pendingTileCount() == 0);
      QVERIFY(!session->dirty());
      capture(image);
    };
    findAll(4, "classic-find-diacritics-default");
    pressRenderedButton(diacritics);
    QVERIFY(accessible->state().checked);
    findAll(2, "classic-find-diacritics-strict");
    matchCase->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(matchCase->property("checked").toBool());
    findAll(1, "classic-find-diacritics-and-case");

    pressRenderedButton(findItem("find-replace"));
    auto *dialog = window->findChild<QObject *>("literalReplaceDialog");
    QTRY_VERIFY(dialog && dialog->property("visible").toBool());
    auto *replaceDiacritics = findItem("replaceMatchDiacritics");
    auto *replaceAll = findItem("replaceAllReference");
    auto *replacement = findItem("replaceWithText");
    QTRY_VERIFY(replaceDiacritics && replaceDiacritics->isVisible() &&
                replaceDiacritics->property("checked").toBool());
    QVERIFY(replaceAll && replacement);
    QTRY_VERIFY(replacement->hasActiveFocus());
    for (const auto key : {Qt::Key_T, Qt::Key_E, Qt::Key_A})
      QTest::keyClick(window, key);
    QSignalSpy replaced(session, &lm::DocumentSession::literalReplaceAllFinished);
    QTRY_VERIFY(replaceAll->isEnabled());
    pressRenderedButton(replaceAll);
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[1].toBool(), qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), QString("tea café Cafe Café"));
    QTRY_VERIFY(session->dirty());
    capture("classic-replace-diacritics-preserved");
    pressRenderedButton(findItem("replaceClose"));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QFile copy(source), original(fixture);
    QVERIFY(copy.open(QIODevice::ReadOnly) && original.open(QIODevice::ReadOnly));
    QCOMPARE(copy.readAll(), original.readAll());
  }
  void classicFindAllInReadonlySelection() {
    configure(0, 1, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto target = temporary.path() + "/Scoped readonly Find All.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("readonly scoped search.odt");
    QVERIFY(QFile::copy(fixture, target));
    auto cleanup = qScopeGuard([&] {
      session->close();
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_End, Qt::ShiftModifier);
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    auto *query = findItem("replaceFindText");
    auto *options = findItem("replaceOtherOptions");
    auto *scope = findItem("replaceSelectionOnly");
    auto *findAll = findItem("replaceFindAll");
    auto *replaceAll = findItem("replaceAllReference");
    auto *result = findItem("replaceResultLabel");
    QVERIFY(query && options && scope && findAll && replaceAll && result);
    QTRY_VERIFY(query->hasActiveFocus());
    QGuiApplication::clipboard()->setText("target");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    pressRenderedButton(options);
    QTRY_VERIFY(scope->isVisible() && scope->isEnabled());
    pressRenderedButton(scope);
    QTRY_VERIFY(scope->property("checked").toBool() && findAll->isEnabled());
    QVERIFY(!replaceAll->isEnabled());
    pressRenderedButton(findAll);
    QTRY_COMPARE_WITH_TIMEOUT(result->property("text").toString(),
                              QString("2 matches selected"), 15000);
    QVERIFY(scope->property("checked").toBool() &&
            !replaceAll->isEnabled() && !session->dirty());
    QTRY_VERIFY(!findAll->isEnabled());
    capture("classic-scoped-find-all-readonly");
  }
  void classicRepeatedDocumentNavigation_data() {
    QTest::addColumn<bool>("atEnd");
    QTest::addColumn<bool>("readonly");
    QTest::newRow("end-writable") << true << false;
    QTest::newRow("home-writable") << false << false;
    QTest::newRow("end-readonly") << true << true;
    QTest::newRow("home-readonly") << false << true;
  }
  void classicRepeatedDocumentNavigation() {
    QFETCH(bool,atEnd); QFETCH(bool,readonly);
    configure(0,1,false,false,"en");window->resize(readonly ? 390 : 1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Repeated navigation owned 中文.odt";
    QFile::remove(source);QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"),source));
    QFile file(source);QVERIFY(file.open(QIODevice::ReadOnly));const auto original=file.readAll();file.close();
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture(QString("navigation-repeat-failure-%1").arg(QTest::currentDataTag()));
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source),readonly);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    const auto barrier=[&] {
      QSignalSpy selected(session,&lm::DocumentSession::selectionReady);
      session->requestSelection();QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(),10000);
    };
    // Official Writer HOME_MOD1 / END_MOD1. Exercise the real view's key
    // mapping and Core, not direct session commands or a simulated caret.
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);barrier();
    QTRY_VERIFY(session->surroundingText().contains("Page 8, line 18."));
    if(!atEnd) {QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);barrier();QTRY_VERIFY(session->surroundingText().contains("page 1"));}
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    const auto nativeCaret=session->caret();
    // A controlled viewport displacement represents manual scrolling;
    // the caret must stay unchanged until the explicit repeat navigation.
    document->setScrollY(atEnd ? 0 : document->contentHeight());
    QTRY_VERIFY(!QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    QCOMPARE(session->caret(),nativeCaret);QTRY_COMPARE(session->pendingTileCount(),0);
    capture(QString("classic-navigation-repeat-before-%1").arg(QTest::currentDataTag()));
    QSignalSpy cursorCallbacks(session,&lm::DocumentSession::caretChanged);
    QTest::keyClick(window,atEnd ? Qt::Key_End : Qt::Key_Home,Qt::ControlModifier);barrier();
    qInfo()<<"repeat navigation actual caret callbacks"<<cursorCallbacks.size()<<"native caret"<<session->caret()<<"scrollY"<<document->scrollY();
    QCOMPARE(session->caret(),nativeCaret);
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    QVERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());
    QTRY_COMPARE(session->pendingTileCount(),0);capture(QString("classic-navigation-repeat-after-%1").arg(QTest::currentDataTag()));
    QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),original);
  }
  void classicFindLongDocumentAndFocus() {
    configure(0,1,false,false,"en");window->resize(390,760);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Find long owned 中文.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"),source));
    QFile originalFile(source);QVERIFY(originalFile.open(QIODevice::ReadOnly));const auto original=originalFile.readAll();originalFile.close();
    auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("find-long-focus-failure");session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(session->findAvailable());
    document->setScrollY(0);QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *query=findItem("find-query");QTRY_VERIFY(query && query->hasActiveFocus());
    const QString text="Page 8, line 18.";QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(query->property("text").toString(),text);
    QSignalSpy found(session,&lm::DocumentSession::findFinished);
    QTRY_VERIFY(document->visibleTileCount()>0 && session->pendingTileCount()==0);
    capture("classic-find-long-before");QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());QCOMPARE(found.last()[3].toString(),text);
    const auto rect=found.last()[4].toRectF();QVERIFY(rect.y()>4*document->height());
    QTRY_VERIFY(document->documentRectToItem(rect).intersects(QRectF(0,0,document->width(),document->height())));
    QTRY_VERIFY(document->scrollY()>document->height() && query->hasActiveFocus());QTRY_COMPARE(session->pendingTileCount(),0);capture("classic-find-long-visible");
    // Repeating the same rectangle explicitly must reveal it again after manual scroll.
    document->setScrollY(0);QTest::keyClick(window,Qt::Key_F3,Qt::ShiftModifier);QTRY_COMPARE_WITH_TIMEOUT(found.size(),2,10000);
    QCOMPARE(found.last()[3].toString(),text);QTRY_VERIFY(document->scrollY()>document->height());
    QTest::keyClick(window,Qt::Key_Tab);auto *previous=findItem("find-previous");QTRY_VERIFY(previous->hasActiveFocus());
    for(const auto &name:{"find-previous","find-next","find-all-reference","find-match-case"}) {
      auto *control=findItem(name);QTRY_VERIFY(control->hasActiveFocus());
      const auto rendered=QRectF(control->mapToScene(QPointF()),QSizeF(control->width(),control->height()));
      QVERIFY2(rendered.left()>=0 && rendered.right()<=window->width(),qPrintable(QString("Focused Find control outside clipped viewport: ")+name));
      auto *accessible=QAccessible::queryAccessibleInterface(control);QVERIFY(accessible && accessible->state().focused);
      if(QString(name)!="find-match-case")QTest::keyClick(window,Qt::Key_Tab);
    }
    QTRY_COMPARE(session->pendingTileCount(),0);capture("classic-find-long-keyboard-focus");
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(findItem("find-all-reference")->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(findItem("find-next")->hasActiveFocus());
    // CtrlF brings the entry back even when it already owns focus after a swipe.
    query->forceActiveFocus();auto *viewport=findItem("findViewport");QVERIFY(viewport && viewport->property("contentX").isValid());
    viewport->setProperty("contentX",viewport->property("contentWidth").toDouble()-viewport->width());QVERIFY(query->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);QTRY_COMPARE(query->property("selectedText").toString(),text);
    QTRY_VERIFY(query->mapToScene(QPointF()).x()>=0 && query->mapToScene(QPointF(query->width(),0)).x()<=window->width());
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!findItem("classicFindBar")->isVisible() && document->hasActiveFocus());
    QVERIFY(!session->dirty());QFile unchanged(source);QVERIFY(unchanged.open(QIODevice::ReadOnly));QCOMPARE(unchanged.readAll(),original);
  }
  void classicLiteralReplaceWorkflow_data() {
    QTest::addColumn<int>("skin"); QTest::addColumn<int>("density");
    QTest::addColumn<int>("width"); QTest::addColumn<bool>("dark");
    QTest::addColumn<bool>("readonly"); QTest::addColumn<QString>("language");
    QTest::newRow("classic-compact-desktop") << 0 << 0 << 1440 << false << false << QString("en");
    QTest::newRow("md3-touch-tablet") << 1 << 2 << 800 << true << false << QString("zh");
    QTest::newRow("readonly-phone") << 0 << 1 << 390 << false << true << QString("zh");
  }
  void classicLiteralReplaceWorkflow() {
    QFETCH(int,skin); QFETCH(int,density); QFETCH(int,width); QFETCH(bool,dark);
    QFETCH(bool,readonly); QFETCH(QString,language);
    const auto name=QString::fromLatin1(QTest::currentDataTag());
    configure(skin,density,dark,readonly,language); window->resize(width,width<800?760:900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Replace UI "+name+" 中文.odt";
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(readonly?"readonly search.odt":"search validation.odt");
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &p){QFile f(p);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source); QVERIFY(!original.isEmpty());
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("literal-replace-failure-"+name);
      session->close(true); configure(0,0,false,false,"en"); window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView"); QVERIFY(document); document->forceActiveFocus();
    auto *directAction=commands->get("edit.findReplace");
    auto *dialog=window->findChild<QObject *>("literalReplaceDialog");
    QVERIFY(directAction && dialog); QTRY_VERIFY(directAction->enabled);
    QSignalSpy directTriggered(commands,&lm::CommandRegistry::triggered);
    if(width>=1280) {
      pressRenderedButton(findItem("classic-menu-1"));
      auto *list=findItem("classicMenuEntries"); QVERIFY(list); list->forceActiveFocus(); list->setProperty("currentIndex",0);
      for(int i=0;i<32;++i){auto *item=list->property("currentItem").value<QQuickItem *>();if(item && item->objectName()=="classic-menu-entry-edit.findReplace")break;QTest::keyClick(window,Qt::Key_Down);}
      auto *officialEntry=list->property("currentItem").value<QQuickItem *>();
      QVERIFY(officialEntry && officialEntry->objectName()=="classic-menu-entry-edit.findReplace" && officialEntry->isEnabled());
      pressRenderedButton(officialEntry);
    } else QTest::keyClick(window,Qt::Key_H,Qt::ControlModifier);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(directTriggered.size(),1);
    QCOMPARE(directTriggered.last()[0].toString(),QString("edit.findReplace"));
    auto *directFind=findItem("replaceFindText"); QVERIFY(directFind); QTRY_VERIFY(directFind->hasActiveFocus());
    QCOMPARE(directFind->property("text").toString(),QString());
    capture("classic-literal-replace-official-entry-"+name);
    auto *dialogFindAll = findItem("replaceFindAll");
    auto *dialogFindPrevious = findItem("replaceFindPrevious");
    auto *dialogReplace = findItem("replaceCurrent");
    auto *dialogResult = findItem("replaceResultLabel");
    QVERIFY(dialogFindAll && dialogFindPrevious && dialogReplace && dialogResult);
    QVERIFY(!dialogFindAll->isEnabled() && !dialogFindPrevious->isEnabled());
    auto *findAllAccessible = QAccessible::queryAccessibleInterface(dialogFindAll);
    auto *previousAccessible = QAccessible::queryAccessibleInterface(dialogFindPrevious);
    QVERIFY(findAllAccessible && previousAccessible);
    QCOMPARE(findAllAccessible->text(QAccessible::Name),
             language == "zh" ? QString("查找全部") : QString("Find All"));
    QCOMPARE(previousAccessible->text(QAccessible::Name),
             language == "zh" ? QString("查找上一项") : QString("Find Previous"));
    QSignalSpy dialogFoundAll(session, &lm::DocumentSession::findAllFinished);
    QSignalSpy dialogFound(session, &lm::DocumentSession::findFinished);
    QGuiApplication::clipboard()->setText("alpha");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(dialogFindAll->isEnabled());
    const bool undoBeforeSearch = commands->get("edit.undo")->enabled;
    const bool redoBeforeSearch = commands->get("edit.redo")->enabled;
    if (width >= 1280) {
      pressRenderedButton(dialogFindAll);
    } else {
      dialogFindAll->forceActiveFocus();
      QTRY_VERIFY(dialogFindAll->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(dialogFoundAll.size(), 1, 10000);
    QCOMPARE(dialogFoundAll.last()[2].toInt(), 3);
    QVERIFY(dialogFoundAll.last()[4].toString().isEmpty());
    QTRY_COMPARE(dialogResult->property("text").toString(),
                 language == "zh" ? QString("已选中 3 个匹配项") : QString("3 matches selected"));
    QVERIFY(!dialogReplace->isEnabled() && session->findMatchTicket() == 0);
    capture("classic-literal-replace-find-all-"+name);
    QTRY_VERIFY(dialogFindPrevious->isEnabled());
    dialogFindPrevious->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(dialogFound.size(), 1, 10000);
    QVERIFY(dialogFound.last()[2].toBool() && dialogFound.last()[5].toString().isEmpty());
    QCOMPARE(dialogFound.last()[3].toString().toLower(), QString("alpha"));
    if (!readonly)
      QTRY_VERIFY(session->literalReplaceAvailable());
    QCOMPARE(commands->get("edit.undo")->enabled, undoBeforeSearch);
    QCOMPARE(commands->get("edit.redo")->enabled, redoBeforeSearch);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(source), original);
    QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *bar=findItem("classicFindBar"),*query=findItem("find-query");
    QTRY_VERIFY(bar && bar->isVisible() && query && query->hasActiveFocus());
    QGuiApplication::clipboard()->setText("alpha"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("alpha"));
    QSignalSpy found(session,&lm::DocumentSession::findFinished),
        replaced(session,&lm::DocumentSession::literalReplaceFinished),
        replacedAll(session,&lm::DocumentSession::literalReplaceAllFinished);
    QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    auto *entry=findItem("find-replace"); QVERIFY(entry && entry->isEnabled());
    entry->forceActiveFocus(); QTRY_VERIFY(entry->hasActiveFocus());
    if(width>=1280)pressRenderedButton(entry);else QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *findText=findItem("replaceFindText"),*replacement=findItem("replaceWithText");
    auto *findNext=findItem("replaceFindNext"),*replace=findItem("replaceCurrent");
    auto *replaceAll=findItem("replaceAllReference"),*close=findItem("replaceClose");
    QVERIFY(findText && replacement && findNext && replace && replaceAll && close);
    QCOMPARE(findText->property("text").toString(),QString("alpha"));
    QTRY_VERIFY(replacement->hasActiveFocus()); QVERIFY(findNext->isEnabled());
    if(readonly) QVERIFY(!replaceAll->isEnabled());
    else QTRY_VERIFY(replaceAll->isEnabled());
    for(auto *item:{findText,replacement,findNext,replace,replaceAll,close}) {
      auto *accessible=QAccessible::queryAccessibleInterface(item); QVERIFY(accessible);
      QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    }
    QGuiApplication::clipboard()->setText("BETA"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(replacement->property("text").toString(),QString("BETA"));
    if(readonly) {
      QVERIFY(!session->literalReplaceAvailable() && !replace->isEnabled());
      QVERIFY(!session->literalReplaceAllAvailable() && !replaceAll->isEnabled());
      capture("classic-literal-replace-readonly-"+name);
      replace->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
      replaceAll->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
      QCoreApplication::processEvents();
      QVERIFY(replaced.isEmpty() && replacedAll.isEmpty() && !session->dirty());
      QCOMPARE(bytes(source),original); QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!dialog->property("visible").toBool() && query->hasActiveFocus());
      return;
    }
    QTRY_VERIFY(session->literalReplaceAvailable() && replace->isEnabled());
    QTRY_VERIFY(session->literalReplaceAllAvailable() && replaceAll->isEnabled());
    capture("classic-literal-replace-open-"+name);
    replace->forceActiveFocus();
    if(width>=1280)pressRenderedButton(replace);else QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(),1,15000);
    QVERIFY2(replaced.last()[2].toBool(),qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool()); QTRY_VERIFY(session->dirty());
    QTRY_VERIFY(findItem("replaceResultLabel")->property("text").toString().contains(language=="zh"?QString("已替换"):QString("replaced"),Qt::CaseInsensitive));
    capture("classic-literal-replace-result-"+name);
    QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && query->hasActiveFocus());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(bytes(source),original);

    query->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("中文查找");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("中文查找"));
    entry->forceActiveFocus();
    if(width>=1280)pressRenderedButton(entry);else QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(findText->property("text").toString(),QString("中文查找"));
    replacement->forceActiveFocus();
    QGuiApplication::clipboard()->setText("已替换");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(replacement->property("text").toString(),QString("已替换"));
    QTRY_VERIFY(replaceAll->isEnabled());
    replaceAll->forceActiveFocus();
    if(width>=1280)pressRenderedButton(replaceAll);
    else QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(),1,35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QTRY_VERIFY(session->dirty());
    QTRY_VERIFY(findItem("replaceResultLabel")->property("text").toString()
                    .contains(language=="zh"?QString("全部"):QString("All"),
                              Qt::CaseInsensitive));
    capture("classic-literal-replace-all-result-"+name);
    QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && query->hasActiveFocus());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(bytes(source),original);
  }
  void classicFindReplaceCoexistsWithDocument_data() {
    QTest::addColumn<bool>("desktop");
    QTest::addColumn<bool>("fromFindBar");
    QTest::newRow("desktop-shortcut") << true << false;
    QTest::newRow("desktop-find-bar") << true << true;
    QTest::newRow("phone") << false << false;
  }
  void classicFindReplaceCoexistsWithDocument() {
    QFETCH(bool, desktop);
    QFETCH(bool, fromFindBar);
    configure(0, 1, false, false, "en");
    window->resize(desktop ? 1280 : 390, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Find focus " +
                        QString::fromLatin1(QTest::currentDataTag()) + ".odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("search validation.odt");
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] {
      if (!desktop) {
        if (auto *dialog = window->findChild<QObject *>("literalReplaceDialog"))
          dialog->setProperty("desktopPosition", QPointF(-1, -1));
      }
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    if (fromFindBar) {
      QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
      auto *barQuery = findItem("find-query");
      auto *barReplace = findItem("find-replace");
      QVERIFY(barQuery && barReplace);
      QTRY_VERIFY(barQuery->hasActiveFocus());
      QGuiApplication::clipboard()->setText("alpha");
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      QTRY_VERIFY(barReplace->isEnabled());
      pressRenderedButton(barReplace);
    } else {
      QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    }
    auto *dialog = window->findChild<QObject *>("literalReplaceDialog");
    auto *query = findItem("replaceFindText");
    auto *replacement = findItem("replaceWithText");
    auto *next = findItem("replaceFindNext");
    auto *replace = findItem("replaceCurrent");
    QVERIFY(dialog && query && replacement && next && replace);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(dialog->property("modal").toBool(), !desktop);
    if (fromFindBar) {
      QTRY_VERIFY(replacement->hasActiveFocus());
    } else {
      QTRY_VERIFY(query->hasActiveFocus());
      QGuiApplication::clipboard()->setText("alpha");
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      replacement->forceActiveFocus();
    }
    QCOMPARE(query->property("text").toString(), QString("alpha"));
    QGuiApplication::clipboard()->setText("BETA");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(next->isEnabled());
    pressRenderedButton(next);
    QTRY_VERIFY(replace->isEnabled());

    auto *heading = dialog->property("header").value<QQuickItem *>();
    QVERIFY(heading);
    const auto *headingAccessible = QAccessible::queryAccessibleInterface(heading);
    QVERIFY(headingAccessible);
    QCOMPARE(headingAccessible->text(QAccessible::Name), QString("Find and Replace"));
    const auto headingOrigin = heading->mapToScene(QPointF()).toPoint();
    const auto dragStart = heading->mapToScene(QPointF(24, heading->height() / 2)).toPoint();
    // The desktop dialog keeps its last position. Drag back into the
    // viewport when testing the Find bar after the shortcut row clamps it.
    const QPoint movement = fromFindBar ? QPoint(-110, -85) : QPoint(110, 85);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, dragStart);
    QTest::mouseMove(window, dragStart + movement);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, dragStart + movement);
    QTRY_COMPARE(heading->mapToScene(QPointF()).toPoint(),
                 desktop ? headingOrigin + movement : headingOrigin);
    QVERIFY(replace->isEnabled());
    if (desktop) {
      const auto movedTitle = heading->mapToScene(QPointF(24, heading->height() / 2)).toPoint();
      const QPoint nearEdge(window->width() - 2, window->height() - 2);
      QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, movedTitle);
      QTest::mouseMove(window, nearEdge);
      QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, nearEdge);
      QTRY_COMPARE(heading->mapToScene(QPointF()).x() +
                       dialog->property("width").toReal(), qreal(window->width()));
      QTRY_COMPARE(heading->mapToScene(QPointF()).y() +
                       dialog->property("height").toReal(), qreal(window->height()));
      QVERIFY(replace->isEnabled());
    }

    const auto point = document->mapToScene(QPointF(4, 4)).toPoint();
    auto *dialogContent = dialog->property("contentItem").value<QQuickItem *>();
    QVERIFY(dialogContent);
    QVERIFY(!dialogContent->contains(dialogContent->mapFromScene(point)));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
    QVERIFY(dialog->property("visible").toBool());
    if (desktop) {
      QTRY_VERIFY(document->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Home);
      QTRY_VERIFY(!replace->isEnabled() && !session->dirty());
      QCOMPARE(query->property("text").toString(), QString("alpha"));
      const auto before = session->surroundingText();
      QTest::keyClick(window, Qt::Key_Z);
      QTRY_VERIFY(session->dirty() && session->surroundingText() != before);
      QVERIFY(dialog->property("visible").toBool() && document->hasActiveFocus());
      QCOMPARE(query->property("text").toString(), QString("alpha"));
      QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
      QTRY_COMPARE(session->surroundingText(), before);
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      // Raw keyboard edits preserve unresolved dirty state after Core
      // restores the text. A real save must clear that protection.
      QTRY_VERIFY(session->dirty() && session->dirtyStateUnknown());
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QVERIFY(dialog->property("visible").toBool() && document->hasActiveFocus());
      capture("classic-find-replace-document-focus-" +
              QString::fromLatin1(QTest::currentDataTag()));
      QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    } else {
      QVERIFY(!document->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Escape);
    }
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
  }
  void classicReplaceAllInCurrentSelection() {
    configure(0, 1, false, false, "zh");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto target = temporary.path() + "/Scoped replace workflow.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("scoped search.odt");
    QVERIFY(QFile::copy(fixture, target));
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    const auto selectFirstLine = [&] {
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTest::keyClick(window, Qt::Key_End, Qt::ShiftModifier);
    };
    selectFirstLine();
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    auto *dialog = window->findChild<QObject *>("literalReplaceDialog");
    auto *query = findItem("replaceFindText");
    auto *replacement = findItem("replaceWithText");
    auto *options = findItem("replaceOtherOptions");
    auto *scope = findItem("replaceSelectionOnly");
    auto *all = findItem("replaceAllReference");
    auto *next = findItem("replaceFindNext");
    auto *result = findItem("replaceResultLabel");
    QVERIFY(dialog && query && replacement && options && scope && all && next && result);
    QTRY_VERIFY(query->hasActiveFocus());
    QGuiApplication::clipboard()->setText("target");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    replacement->forceActiveFocus();
    QGuiApplication::clipboard()->setText("CHANGED");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QVERIFY(!scope->isVisible());
    pressRenderedButton(options);
    QTRY_VERIFY(scope->isVisible() && scope->isEnabled());
    const auto *accessible = QAccessible::queryAccessibleInterface(scope);
    QVERIFY(accessible && accessible->text(QAccessible::Name) == QString("仅在当前选中范围内"));
    scope->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(scope->property("checked").toBool() && all->isEnabled());
    QVERIFY(!next->isEnabled());
    const auto selectedCaret = dialog->property("selectionScopeCaret").toRectF();
    capture("classic-replace-all-in-selection");

    const auto point = document->mapToScene(QPointF(4, 4)).toPoint();
    auto *dialogContent = dialog->property("contentItem").value<QQuickItem *>();
    QVERIFY(dialogContent && !dialogContent->contains(dialogContent->mapFromScene(point)));
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, point);
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_VERIFY(!all->isEnabled() && !session->dirty());
    QTRY_VERIFY(!session->literalScopedReplaceAvailable());
    QVERIFY(scope->property("checked").toBool() && !next->isEnabled());
    QTRY_VERIFY(result->property("text").toString().startsWith("请重新选择文本"));
    selectFirstLine();
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    QTRY_COMPARE(session->caret(), selectedCaret);
    QVERIFY(!all->isEnabled());
    pressRenderedButton(scope);
    QTRY_VERIFY(!scope->property("checked").toBool() && scope->isEnabled());
    pressRenderedButton(scope);
    QTRY_VERIFY(scope->property("checked").toBool());
    QTRY_COMPARE(dialog->property("selectionScopeCaret").toRectF(), selectedCaret);
    QTRY_VERIFY(all->isEnabled());
    QSignalSpy replaced(session, &lm::DocumentSession::literalReplaceAllFinished);
    pressRenderedButton(all);
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(), qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), QString("Scope CHANGED CHANGED"));
    QVERIFY(session->dirty());
    capture("classic-replace-all-in-selection-applied");
  }
  void classicRegularExpressionFindWorkflow_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("desktop") << false;
    QTest::newRow("readonly-phone-zh") << true;
  }
  void classicRegularExpressionFindWorkflow() {
    QFETCH(bool, readonly);
    configure(0, 1, false, readonly, readonly ? "zh" : "en");
    window->resize(readonly ? 390 : 1280, readonly ? 760 : 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir()
        .filePath(readonly ? "readonly regular expression search.odt"
                           : "regular expression search.odt");
    const auto path = temporary.filePath("Regular expression search " +
                                        QString::fromLatin1(QTest::currentDataTag()) + ".odt");
    QVERIFY(QFile::copy(fixture, path));
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-regular-expression-failure");
      if (auto *dialog = window->findChild<QObject *>("literalReplaceDialog"))
        dialog->setProperty("desktopPosition", QPointF(-1, -1));
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    if (auto *dialog = window->findChild<QObject *>("literalReplaceDialog"))
      dialog->setProperty("desktopPosition", QPointF(-1, -1));
    session->open(QUrl::fromLocalFile(path));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QCOMPARE(session->readOnly(), readonly);
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    auto *findText = findItem("replaceFindText");
    auto *caseSensitive = findItem("replaceMatchCase");
    auto *other = findItem("replaceOtherOptions");
    auto *regexp = findItem("replaceRegularExpression");
    auto *next = findItem("replaceFindNext");
    auto *previous = findItem("replaceFindPrevious");
    auto *all = findItem("replaceFindAll");
    auto *replace = findItem("replaceCurrent");
    auto *replaceAll = findItem("replaceAllReference");
    QVERIFY(findText && caseSensitive && other && regexp && next && previous &&
            all && replace && replaceAll);
    QTRY_VERIFY(findText->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Alpha[0-9]+");
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(findText->property("text").toString(), QString("Alpha[0-9]+"));
    pressRenderedButton(caseSensitive);
    pressRenderedButton(other);
    QTRY_VERIFY(regexp->isVisible() && regexp->isEnabled() &&
                regexp->mapToScene(QPointF(regexp->width() / 2,
                                           regexp->height() / 2)).y() <
                    window->height());
    auto *accessible = QAccessible::queryAccessibleInterface(regexp);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             readonly ? QString::fromUtf8("正则表达式") : QString("Regular expressions"));
    QVERIFY(!regexp->property("checked").toBool());
    if (readonly) {
      regexp->forceActiveFocus(Qt::TabFocusReason);
      QTest::keyClick(window, Qt::Key_Space);
    } else {
      pressRenderedButton(regexp);
    }
    QTRY_VERIFY(regexp->property("checked").toBool() && next->isEnabled());
    QVERIFY(all->isEnabled() && !replace->isEnabled());
    QTRY_COMPARE(replaceAll->isEnabled(), !readonly);
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    pressRenderedButton(next);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha12"));
    QTRY_VERIFY(next->isEnabled());
    pressRenderedButton(next);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 2, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha34"));
    QTRY_VERIFY(previous->isEnabled());
    pressRenderedButton(previous);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 3, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha12"));
    QTRY_COMPARE(replace->isEnabled(), !readonly);
    QTRY_COMPARE(replaceAll->isEnabled(), !readonly);
    QVERIFY(!session->dirty());
    capture(readonly ? "classic-regexp-find-readonly-zh" : "classic-regexp-find");
    auto *result = findItem("replaceResultLabel");
    QVERIFY(result);
    QSignalSpy allFound(session, &lm::DocumentSession::findAllFinished);
    QVERIFY(all->isEnabled());
    if (readonly) {
      all->forceActiveFocus(Qt::TabFocusReason);
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(all);
    }
    QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), 1, 10000);
    QCOMPARE(allFound[0][2].toInt(), 2);
    QTRY_COMPARE(result->property("text").toString(),
                 readonly ? QString::fromUtf8("已选中 2 个匹配项")
                          : QString("2 matches selected"));
    auto *accessibleResult = QAccessible::queryAccessibleInterface(result);
    QVERIFY(accessibleResult);
    QCOMPARE(accessibleResult->text(QAccessible::Name), result->property("text").toString());
    QVERIFY(!replace->isEnabled() && !session->dirty());
    QCOMPARE(replaceAll->isEnabled(), !readonly);
    capture(readonly ? "classic-regexp-all-readonly-zh" : "classic-regexp-all");
    auto *close = findItem("replaceClose");
    QVERIFY(close);
    close->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Return);
    auto *document = findItem("documentView");
    QVERIFY(document);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());
  }
  void classicRegularExpressionReplaceWorkflow_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable-desktop") << false;
    QTest::newRow("readonly-phone-zh") << true;
  }
  void classicRegularExpressionReplaceWorkflow() {
    QFETCH(bool, readonly);
    const QString original = "Alpha12 plain alpha50 Alpha34.";
    const QString afterOne = "12-Alpha plain alpha50 Alpha34.";
    const QString afterAll = "12-Alpha plain alpha50 34-Alpha.";
    configure(0, 1, false, readonly, readonly ? "zh" : "en");
    window->resize(readonly ? 390 : 1280, readonly ? 760 : 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
        .dir().filePath(readonly ? "readonly regular expression search.odt"
                                 : "regular expression search.odt");
    const auto source = temporary.filePath(
        "Regular expression replace " +
        QString::fromLatin1(QTest::currentDataTag()) + ".odt");
    QVERIFY(QFile::copy(fixture, source));
    QFile sourceFile(source);
    QVERIFY(sourceFile.open(QIODevice::ReadOnly));
    const auto originalBytes = sourceFile.readAll();
    sourceFile.close();
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-regular-expression-replace-failure");
      if (auto *dialog = window->findChild<QObject *>("literalReplaceDialog"))
        dialog->setProperty("desktopPosition", QPointF(-1, -1));
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    if (auto *dialog = window->findChild<QObject *>("literalReplaceDialog"))
      dialog->setProperty("desktopPosition", QPointF(-1, -1));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QCOMPARE(session->readOnly(), readonly);
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    auto *findText = findItem("replaceFindText");
    auto *replacement = findItem("replaceWithText");
    auto *matchCase = findItem("replaceMatchCase");
    auto *wholeWords = findItem("replaceWholeWords");
    auto *other = findItem("replaceOtherOptions");
    auto *selectionOnly = findItem("replaceSelectionOnly");
    auto *regexp = findItem("replaceRegularExpression");
    auto *next = findItem("replaceFindNext");
    auto *replace = findItem("replaceCurrent");
    auto *replaceAll = findItem("replaceAllReference");
    auto *result = findItem("replaceResultLabel");
    QVERIFY(findText && replacement && matchCase && wholeWords && other &&
            selectionOnly && regexp && next && replace && replaceAll && result);
    QTRY_VERIFY(findText->hasActiveFocus());
    QGuiApplication::clipboard()->setText("(Alpha)([0-9]+)");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    replacement->forceActiveFocus();
    QGuiApplication::clipboard()->setText("$2-$1");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    pressRenderedButton(matchCase);
    pressRenderedButton(other);
    QTRY_VERIFY(regexp->isVisible() && regexp->isEnabled());
    if (readonly) {
      regexp->forceActiveFocus(Qt::TabFocusReason);
      QTest::keyClick(window, Qt::Key_Space);
    } else {
      pressRenderedButton(regexp);
    }
    QTRY_VERIFY(regexp->property("checked").toBool());
    QVERIFY(!wholeWords->isEnabled() && !wholeWords->property("checked").toBool());
    QVERIFY(!selectionOnly->isEnabled() &&
            !selectionOnly->property("checked").toBool());
    QVERIFY(!replace->isEnabled());
    QTRY_COMPARE(replaceAll->isEnabled(), !readonly);
    QVERIFY(result->property("text").toString().isEmpty());

    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    pressRenderedButton(next);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha12"));
    if (readonly) {
      QVERIFY(!replace->isEnabled() && !replaceAll->isEnabled());
      replace->forceActiveFocus(Qt::TabFocusReason);
      QTest::keyClick(window, Qt::Key_Space);
      replaceAll->forceActiveFocus(Qt::TabFocusReason);
      QTest::keyClick(window, Qt::Key_Space);
      QTest::qWait(50);
      QCOMPARE(session->surroundingText(), original);
      QVERIFY(!session->dirty());
      capture("classic-regexp-replace-readonly-zh");
      QTest::keyClick(window, Qt::Key_Escape);
      auto *document = findItem("documentView");
      QVERIFY(document);
      QTRY_VERIFY(document->hasActiveFocus());
      QVERIFY(sourceFile.open(QIODevice::ReadOnly));
      QCOMPARE(sourceFile.readAll(), originalBytes);
      return;
    }

    QTRY_VERIFY(replace->isEnabled() && replaceAll->isEnabled());
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceFinished);
    pressRenderedButton(replace);
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QTRY_COMPARE(session->surroundingText(), afterOne);
    QTRY_COMPARE(result->property("text").toString(),
                 QString("Match replaced; next match selected"));
    QTRY_VERIFY(replace->isEnabled() && replaceAll->isEnabled());
    capture("classic-regexp-replace-current");

    pressRenderedButton(regexp);
    QTRY_VERIFY(!regexp->property("checked").toBool() && !replace->isEnabled());
    pressRenderedButton(regexp);
    QTRY_VERIFY(regexp->property("checked").toBool() && replaceAll->isEnabled());

    QSignalSpy replacedAll(session,
                           &lm::DocumentSession::literalReplaceAllFinished);
    pressRenderedButton(replaceAll);
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 1, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), afterAll);
    QTRY_COMPARE(result->property("text").toString(),
                 QString("All matches replaced"));
    capture("classic-regexp-replace-all");

    QTest::keyClick(window, Qt::Key_Escape);
    auto *document = findItem("documentView");
    QVERIFY(document);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->surroundingText(), afterOne);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_COMPARE(session->surroundingText(), afterAll);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(session->surroundingText(), afterAll);
  }
  void classicRegularExpressionScopedWorkflow_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable-desktop") << false;
    QTest::newRow("readonly-phone-zh") << true;
  }
  void classicRegularExpressionScopedWorkflow() {
    QFETCH(bool, readonly);
    configure(0, 1, false, readonly, readonly ? "zh" : "en");
    window->resize(readonly ? 390 : 1280, readonly ? 760 : 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
        .dir().filePath(readonly ? "readonly regular expression search.odt"
                                 : "regular expression search.odt");
    const auto source = temporary.filePath(
        "Regular expression scoped " +
        QString::fromLatin1(QTest::currentDataTag()) + ".odt");
    QFile::remove(source);
    QProcess builder;
    builder.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral("-c"),
         QStringLiteral(
             "import sys, zipfile\n"
             "src, dst = sys.argv[1], sys.argv[2]\n"
             "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
             "new = ("
             "'<text:p text:style-name=\"Uniform\">Alpha00 mid Alpha12 Alpha34 tail Alpha99.</text:p>'"
             "'<text:p text:style-name=\"Uniform\">Outside Alpha56 mid Alpha78.</text:p>'"
             "'<text:p text:style-name=\"Uniform\">Alpha00 mid Alpha12 Alpha34 tail Alpha99.</text:p>')\n"
             "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
             "  for item in zin.infolist():\n"
             "    data = zin.read(item.filename)\n"
             "    if item.filename == 'content.xml':\n"
             "      text = data.decode('utf-8')\n"
             "      assert old in text\n"
             "      data = text.replace(old, new, 1).encode('utf-8')\n"
             "    zout.writestr(item, data)\n"),
         fixture, source});
    QVERIFY(builder.waitForFinished(10000));
    QVERIFY2(builder.exitStatus() == QProcess::NormalExit &&
                 builder.exitCode() == 0,
             builder.readAllStandardError().constData());
    QFile sourceFile(source);
    QVERIFY(sourceFile.open(QIODevice::ReadOnly));
    const auto originalBytes = sourceFile.readAll();
    sourceFile.close();
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-regular-expression-scoped-failure");
      if (auto *dialog = window->findChild<QObject *>("literalReplaceDialog"))
        dialog->setProperty("desktopPosition", QPointF(-1, -1));
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    if (auto *dialog = window->findChild<QObject *>("literalReplaceDialog"))
      dialog->setProperty("desktopPosition", QPointF(-1, -1));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QCOMPARE(session->readOnly(), readonly);
    QVERIFY(session->scopedRegularExpressionSupported());

    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    const QString scopedSpan = readonly
        ? QStringLiteral("Alpha00 mid Alpha12")
        : QStringLiteral("mid Alpha12 Alpha34 tail");
    const auto selectPartialP1 = [&](int offset = -1, int len = -1,
                                     const QString &expected = QString()) {
      const int useOffset = offset >= 0 ? offset : (readonly ? 0 : 8);
      const int useLen = len >= 0 ? len : (readonly ? 19 : 24);
      const QString useExpected = expected.isEmpty() ? scopedSpan : expected;
      document->forceActiveFocus();
      QTRY_VERIFY(document->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY(lm::test::SessionTestAccess::currentTextSelection(*session).isEmpty());
      for (int i = 0; i < useOffset; ++i)
        QTest::keyClick(window, Qt::Key_Right);
      for (int i = 0; i < useLen; ++i)
        QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
      QTRY_COMPARE(lm::test::SessionTestAccess::currentTextSelection(*session), useExpected);
    };

    // Collapsed cursor leaves Current selection only disabled; multi-paragraph
    // selection (Ctrl+A) is rejected fail-closed by worker scope verification.
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(!session->literalScopedFindAllAvailable() &&
                !session->literalScopedReplaceAvailable());
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    auto *dialog = window->findChild<QObject *>("literalReplaceDialog");
    auto *findText = findItem("replaceFindText");
    auto *replacement = findItem("replaceWithText");
    auto *matchCase = findItem("replaceMatchCase");
    auto *wholeWords = findItem("replaceWholeWords");
    auto *other = findItem("replaceOtherOptions");
    auto *selectionOnly = findItem("replaceSelectionOnly");
    auto *regexp = findItem("replaceRegularExpression");
    auto *findAll = findItem("replaceFindAll");
    auto *previous = findItem("replaceFindPrevious");
    auto *next = findItem("replaceFindNext");
    auto *replace = findItem("replaceCurrent");
    auto *replaceAll = findItem("replaceAllReference");
    auto *result = findItem("replaceResultLabel");
    auto *close = findItem("replaceClose");
    QVERIFY(dialog && findText && replacement && matchCase && wholeWords &&
            other && selectionOnly && regexp && findAll && previous && next &&
            replace && replaceAll && result && close);
    QTRY_VERIFY(findText->hasActiveFocus());
    pressRenderedButton(other);
    QTRY_VERIFY(selectionOnly->isVisible());
    QVERIFY(!selectionOnly->isEnabled());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(!lm::test::SessionTestAccess::currentTextSelection(*session).isEmpty());
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    QTRY_VERIFY(findText->hasActiveFocus());
    QGuiApplication::clipboard()->setText("(Alpha)([0-9]+)");
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    if (!other->property("checked").toBool())
      pressRenderedButton(other);
    QTRY_VERIFY(selectionOnly->isVisible() && regexp->isVisible());
    if (selectionOnly->isEnabled()) {
      if (readonly) {
        regexp->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
        selectionOnly->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
      } else {
        pressRenderedButton(regexp);
        pressRenderedButton(selectionOnly);
      }
      QTRY_VERIFY(regexp->property("checked").toBool() &&
                  selectionOnly->property("checked").toBool() &&
                  findAll->isEnabled());
      QSignalSpy multiFind(session, &lm::DocumentSession::findAllFinished);
      if (readonly) {
        findAll->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(findAll);
      }
      QTRY_COMPARE_WITH_TIMEOUT(multiFind.size(), 1, 10000);
      QCOMPARE(multiFind.last()[2].toInt(), 0);
      QTRY_COMPARE(result->property("text").toString(),
                   readonly ? QString::fromUtf8("所选范围已经改变或无法核实")
                            : QString("The selected range changed or cannot be verified"));
      QVERIFY(!session->dirty());
    }
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());

    // Select partial single-paragraph span in P1.
    selectPartialP1();
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    QTRY_COMPARE(session->literalScopedReplaceAvailable(), !readonly);

    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    QTRY_VERIFY(findText->hasActiveFocus());
    QGuiApplication::clipboard()->setText("(Alpha)([0-9]+)");
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    if (!readonly) {
      replacement->forceActiveFocus();
      QGuiApplication::clipboard()->setText("$2-$1");
      QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    }
    pressRenderedButton(matchCase);
    if (!other->property("checked").toBool())
      pressRenderedButton(other);
    QTRY_VERIFY(selectionOnly->isVisible() && selectionOnly->isEnabled() &&
                regexp->isVisible() && regexp->isEnabled());

    const auto toggleOption = [&](QQuickItem *option) {
      if (readonly) {
        option->forceActiveFocus(Qt::TabFocusReason);
        QTest::keyClick(window, Qt::Key_Space);
      } else {
        pressRenderedButton(option);
      }
    };

    // Order 1: Regular expressions -> Current selection only.
    toggleOption(regexp);
    QTRY_VERIFY(regexp->property("checked").toBool());
    QVERIFY(!wholeWords->isEnabled() && !wholeWords->property("checked").toBool());
    QVERIFY(selectionOnly->isEnabled());
    toggleOption(selectionOnly);
    QTRY_VERIFY(selectionOnly->property("checked").toBool());

    // Uncheck both, then Order 2: Current selection only -> Regular expressions.
    toggleOption(selectionOnly);
    QTRY_VERIFY(!selectionOnly->property("checked").toBool());
    toggleOption(regexp);
    QTRY_VERIFY(!regexp->property("checked").toBool());
    toggleOption(selectionOnly);
    QTRY_VERIFY(selectionOnly->property("checked").toBool() &&
                regexp->isEnabled());
    toggleOption(regexp);
    QTRY_VERIFY(regexp->property("checked").toBool());
    QVERIFY(!wholeWords->isEnabled() && !wholeWords->property("checked").toBool());

    QVERIFY(!next->isEnabled() && !previous->isEnabled() && !replace->isEnabled());
    QTRY_VERIFY(findAll->isEnabled());
    QCOMPARE(replaceAll->isEnabled(), !readonly);
    QTRY_COMPARE(result->property("text").toString(),
                 readonly ? QString::fromUtf8("操作仅作用于选中的文本。")
                          : QString("Actions are limited to the selected text."));

    if (readonly) {
      for (auto *item : {selectionOnly, regexp, findAll, replaceAll, close}) {
        QVERIFY(item->isVisible());
        const auto tl = item->mapToScene(QPointF(0, 0));
        const auto br = item->mapToScene(QPointF(item->width(), item->height()));
        QVERIFY(tl.x() >= 0 && tl.y() >= 0 &&
                br.x() <= window->width() && br.y() <= window->height());
      }
    }

    // No-match inside partial selection preserves scopeCurrent == true.
    findText->forceActiveFocus();
    QGuiApplication::clipboard()->setText("Outside|Alpha56|Alpha99");
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(findText->property("text").toString(),
                 QString("Outside|Alpha56|Alpha99"));
    QTRY_VERIFY(findAll->isEnabled());
    QSignalSpy allFound(session, &lm::DocumentSession::findAllFinished);
    pressRenderedButton(findAll);
    QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), 1, 10000);
    QCOMPARE(allFound.last()[2].toInt(), 0);
    QTRY_COMPARE(result->property("text").toString(),
                 readonly ? QString::fromUtf8("未找到查找内容")
                          : QString("Search key not found"));
    QVERIFY(dialog->property("scopeCurrent").toBool());
    QVERIFY(findAll->isEnabled());
    QCOMPARE(replaceAll->isEnabled(), !readonly);
    QCOMPARE(lm::test::SessionTestAccess::currentTextSelection(*session), scopedSpan);

    // Scoped Find All selects the 2 scoped matches and invalidates scopeCurrent.
    findText->forceActiveFocus();
    QGuiApplication::clipboard()->setText("(Alpha)([0-9]+)");
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(findText->property("text").toString(),
                 QString("(Alpha)([0-9]+)"));
    QTRY_VERIFY(findAll->isEnabled());
    pressRenderedButton(findAll);
    QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), 2, 10000);
    QCOMPARE(allFound.last()[2].toInt(), 2);
    QTRY_COMPARE(result->property("text").toString(),
                 readonly ? QString::fromUtf8("已选中 2 个匹配项")
                          : QString("2 matches selected"));
    QTRY_VERIFY(!dialog->property("scopeCurrent").toBool() &&
                !findAll->isEnabled() && !replaceAll->isEnabled());
    QVERIFY(!session->dirty());
    capture(readonly ? "classic-regexp-scoped-find-all-readonly-zh"
                     : "classic-regexp-scoped-find-all");

    if (readonly) {
      QVERIFY(!replaceAll->isEnabled());
      replaceAll->forceActiveFocus(Qt::TabFocusReason);
      QTest::keyClick(window, Qt::Key_Space);
      QTest::qWait(50);
      QVERIFY(!session->dirty());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!dialog->property("visible").toBool() &&
                  document->hasActiveFocus());
      QVERIFY(sourceFile.open(QIODevice::ReadOnly));
      QCOMPARE(sourceFile.readAll(), originalBytes);
      return;
    }

    // Writable: re-select partial P1, re-toggle Current selection only, Replace All.
    selectPartialP1();
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    toggleOption(selectionOnly);
    QTRY_VERIFY(!selectionOnly->property("checked").toBool());
    toggleOption(selectionOnly);
    QTRY_VERIFY(selectionOnly->property("checked").toBool() &&
                dialog->property("scopeCurrent").toBool() &&
                replaceAll->isEnabled());
    QSignalSpy replacedAll(session,
                           &lm::DocumentSession::literalReplaceAllFinished);
    pressRenderedButton(replaceAll);
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 1, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(),
                 QString("Alpha00 mid 12-Alpha 34-Alpha tail Alpha99."));
    QTRY_COMPARE(result->property("text").toString(),
                 QString("All matches replaced"));
    QVERIFY(session->dirty());
    QTRY_VERIFY(!dialog->property("scopeCurrent").toBool() &&
                !findAll->isEnabled() && !replaceAll->isEnabled());
    capture("classic-regexp-scoped-replace-all");

    // Legacy fallback check: scopedRegularExpressionSupported == false restores
    // mutual exclusion in QML in both toggle orders.
    selectPartialP1(8, 26, QStringLiteral("mid 12-Alpha 34-Alpha tail"));
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    toggleOption(selectionOnly);
    QTRY_VERIFY(!selectionOnly->property("checked").toBool());
    const auto epoch = session->documentEpoch();
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, false);
    QTRY_VERIFY(!session->scopedRegularExpressionSupported());
    QVERIFY(regexp->property("checked").toBool() && !selectionOnly->isEnabled());

    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, true);
    QTRY_VERIFY(session->scopedRegularExpressionSupported() &&
                selectionOnly->isEnabled());
    toggleOption(regexp);
    QTRY_VERIFY(!regexp->property("checked").toBool());
    toggleOption(selectionOnly);
    QTRY_VERIFY(selectionOnly->property("checked").toBool());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, false);
    QTRY_VERIFY(!session->scopedRegularExpressionSupported());
    QVERIFY(selectionOnly->property("checked").toBool() && !regexp->isEnabled());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, true);
    QTRY_VERIFY(session->scopedRegularExpressionSupported() &&
                regexp->isEnabled());

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(session->surroundingText(),
                 QString("Alpha00 mid 12-Alpha 34-Alpha tail Alpha99."));
    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
         "--phase", source,
         R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])"});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
  }
  void classicWholeWordReplaceWorkflow_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable-desktop") << false;
    QTest::newRow("readonly-phone-zh") << true;
  }
  void classicWholeWordReplaceWorkflow() {
    QFETCH(bool, readonly);
    const QString original = "cater cat scatter CAT catfish.";
    const QString replacedText = "cater DOG scatter DOG catfish.";
    configure(0, 1, false, readonly, readonly ? "zh" : "en");
    window->resize(readonly ? 390 : 1280, readonly ? 760 : 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Whole word search " +
                        QString::fromLatin1(QTest::currentDataTag()) + ".odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
        .dir().filePath(readonly ? "readonly whole word search.odt"
                                : "whole word search.odt");
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-whole-word-search-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    auto *findText = findItem("replaceFindText");
    auto *wholeWords = findItem("replaceWholeWords");
    auto *matchCase = findItem("replaceMatchCase");
    auto *findAll = findItem("replaceFindAll");
    auto *findNext = findItem("replaceFindNext");
    auto *replacement = findItem("replaceWithText");
    auto *replace = findItem("replaceCurrent");
    auto *replaceAll = findItem("replaceAllReference");
    QVERIFY(findText && wholeWords && matchCase && findAll && findNext &&
            replacement && replace && replaceAll);
    QTRY_VERIFY(findText->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(wholeWords);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             readonly ? QString("全字匹配") : QString("Whole words only"));
    QVERIFY(!wholeWords->property("checked").toBool());
    QGuiApplication::clipboard()->setText("cat");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QSignalSpy foundAll(session, &lm::DocumentSession::findAllFinished);
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QTRY_VERIFY(findAll->isEnabled());
    pressRenderedButton(findAll);
    QTRY_COMPARE_WITH_TIMEOUT(foundAll.size(), 1, 10000);
    QCOMPARE(foundAll.last()[2].toInt(), 5);
    QVERIFY(foundAll.last()[4].toString().isEmpty());

    wholeWords->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(wholeWords->property("checked").toBool());
    pressRenderedButton(findAll);
    QTRY_COMPARE_WITH_TIMEOUT(foundAll.size(), 2, 10000);
    QCOMPARE(foundAll.last()[2].toInt(), 2);
    QVERIFY(foundAll.last()[4].toString().isEmpty());
    capture(readonly ? "classic-whole-word-search-readonly" : "classic-whole-word-search");

    pressRenderedButton(matchCase);
    QTRY_VERIFY(matchCase->property("checked").toBool());
    pressRenderedButton(findAll);
    QTRY_COMPARE_WITH_TIMEOUT(foundAll.size(), 3, 10000);
    QCOMPARE(foundAll.last()[2].toInt(), 1);
    QVERIFY(foundAll.last()[4].toString().isEmpty() && !session->dirty());
    pressRenderedButton(matchCase);
    QTRY_VERIFY(!matchCase->property("checked").toBool());
    if (readonly) {
      QVERIFY(!replace->isEnabled() && !replaceAll->isEnabled());
      QCOMPARE(session->surroundingText(), original);
      return;
    }

    replacement->forceActiveFocus();
    QGuiApplication::clipboard()->setText("DOG");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    pressRenderedButton(findNext);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString().toLower(), QString("cat"));
    QTRY_VERIFY(replace->isEnabled());
    QVERIFY(!session->replaceCurrentLiteral(
        "cat", "DOG", false, session->documentEpoch(),
        session->findMatchTicket(), session->textContextGeneration(), false));
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    pressRenderedButton(wholeWords);
    QTRY_VERIFY(!wholeWords->property("checked").toBool() && !replace->isEnabled());
    pressRenderedButton(wholeWords);
    QTRY_VERIFY(wholeWords->property("checked").toBool() && replaceAll->isEnabled());
    QSignalSpy replaced(session, &lm::DocumentSession::literalReplaceAllFinished);
    pressRenderedButton(replaceAll);
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(), qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Escape);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(session->surroundingText(), replacedText);
  }
  void classicLiteralReplaceChangedQueryWhilePending() {
#ifdef Q_OS_UNIX
    configure(0,1,false,false,"en"); window->resize(1280,800);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Replace pending query 中文.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("search validation.odt"),source));
    auto cleanup=qScopeGuard([&]{session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *query=findItem("find-query"); QTRY_VERIFY(query && query->hasActiveFocus());
    QGuiApplication::clipboard()->setText("alpha"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QSignalSpy found(session,&lm::DocumentSession::findFinished),
        replaced(session,&lm::DocumentSession::literalReplaceFinished),
        replacedAll(session,&lm::DocumentSession::literalReplaceAllFinished);
    QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    auto *entry=findItem("find-replace"); QVERIFY(entry); pressRenderedButton(entry);
    auto *dialog=window->findChild<QObject *>("literalReplaceDialog");
    auto *findText=findItem("replaceFindText"),*replacement=findItem("replaceWithText"),*replace=findItem("replaceCurrent");
    QTRY_VERIFY(dialog && dialog->property("visible").toBool() && findText && replacement && replace);
    QGuiApplication::clipboard()->setText("BETA"); replacement->forceActiveFocus(); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_VERIFY(replace->isEnabled());
    const auto pid=session->engineProcessId(); QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    bool paused=true; auto resume=qScopeGuard([&]{if(paused && session->engineProcessId()==pid)::kill(pid,SIGCONT);});
    pressRenderedButton(replace); QVERIFY(session->literalReplacePending());
    findText->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("omega"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QVERIFY(::kill(pid,SIGCONT)==0); paused=false;
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(),1,15000); QVERIFY(replaced.last()[2].toBool());
    QTRY_VERIFY(!session->literalReplacePending());
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QCOMPARE(findItem("replaceResultLabel")->property("text").toString(),QString());
    QVERIFY(!replace->isEnabled() && session->dirty());
    QTest::keyClick(window,Qt::Key_Escape); QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());

    query->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("中文查找"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("中文查找"));
    pressRenderedButton(entry); QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(findText->property("text").toString(),QString("中文查找"));
    replacement->forceActiveFocus(); QGuiApplication::clipboard()->setText("已替换");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    auto *replaceAll=findItem("replaceAllReference");
    QTRY_VERIFY(replaceAll && replaceAll->isEnabled());
    const auto allPid=session->engineProcessId(); QVERIFY(allPid>0 && ::kill(allPid,SIGSTOP)==0);
    bool allPaused=true;
    auto allResume=qScopeGuard([&]{if(allPaused && session->engineProcessId()==allPid)::kill(allPid,SIGCONT);});
    pressRenderedButton(replaceAll); QVERIFY(session->literalReplacePending());
    findText->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("omega"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QVERIFY(::kill(allPid,SIGCONT)==0); allPaused=false;
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(),1,35000);
    QVERIFY(replacedAll.last()[1].toBool() && replacedAll.last()[2].toString().isEmpty());
    QTRY_VERIFY(!session->literalReplacePending());
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QCOMPARE(findItem("replaceResultLabel")->property("text").toString(),QString());
    // Replace All is valid for the user's new query without a prior Find.
    // The completed old request must stay unlabeled, while a new request may
    // be issued explicitly for the edited fields.
    QVERIFY(replaceAll->isEnabled() && session->dirty());
    QTest::keyClick(window,Qt::Key_Escape); QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
#endif
  }
  void classicReplaceDialogFindAllChangedQueryWhilePending_data() {
    QTest::addColumn<bool>("toggleWholeWords");
    QTest::newRow("new-query") << false;
    QTest::newRow("whole-word-option") << true;
  }
  void classicReplaceDialogFindAllChangedQueryWhilePending() {
#ifdef Q_OS_UNIX
    QFETCH(bool, toggleWholeWords);
    configure(0, 1, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Find All pending " +
                        QString::fromLatin1(QTest::currentDataTag()) + ".odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("search validation.odt");
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTest::keyClick(window, Qt::Key_H, Qt::ControlModifier);
    auto *findText = findItem("replaceFindText");
    auto *findAll = findItem("replaceFindAll");
    auto *result = findItem("replaceResultLabel");
    auto *replace = findItem("replaceCurrent");
    QVERIFY(findText && findAll && result && replace);
    QTRY_VERIFY(findText->hasActiveFocus());
    QGuiApplication::clipboard()->setText("alpha");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(findAll->isEnabled());
    QSignalSpy finished(session, &lm::DocumentSession::findAllFinished);
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    bool paused = true;
    auto resume = qScopeGuard([&] {
      if (paused && session->engineProcessId() == pid)
        ::kill(pid, SIGCONT);
    });
    pressRenderedButton(findAll);
    QVERIFY(session->findPending() && !findAll->isEnabled());
    const auto typeMissingQuery = [&] {
      findText->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
      QGuiApplication::clipboard()->setText("absent-739B");
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      QCOMPARE(findText->property("text").toString(), QString("absent-739B"));
    };
    if (toggleWholeWords) {
      auto *wholeWords = findItem("replaceWholeWords");
      QVERIFY(wholeWords);
      pressRenderedButton(wholeWords);
      QVERIFY(wholeWords->property("checked").toBool());
    } else {
      typeMissingQuery();
    }
    QVERIFY(::kill(pid, SIGCONT) == 0);
    paused = false;
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QCOMPARE(finished.last()[2].toInt(), 3);
    QVERIFY(finished.last()[4].toString().isEmpty());
    QCOMPARE(result->property("text").toString(), QString());
    QVERIFY(!replace->isEnabled() && session->findMatchTicket() == 0);
    if (toggleWholeWords)
      typeMissingQuery();
    QTRY_VERIFY(findAll->isEnabled());
    pressRenderedButton(findAll);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QCOMPARE(finished.last()[2].toInt(), 0);
    QVERIFY(finished.last()[4].toString().isEmpty());
    QTRY_COMPARE(result->property("text").toString(), QString("Search key not found"));
    QVERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Escape);
    auto *dialog = window->findChild<QObject *>("literalReplaceDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(!dialog->property("visible").toBool());
#endif
  }
  void classicFindChangedOptionsWhilePending_data() {
    QTest::addColumn<QString>("change");
    QTest::addColumn<bool>("initialMatchCase");
    QTest::newRow("query-edited") << QString("query") << false;
    QTest::newRow("case-on") << QString("case") << false;
    QTest::newRow("case-off") << QString("case") << true;
    QTest::newRow("diacritics-on") << QString("diacritics") << false;
  }
  void classicFindChangedOptionsWhilePending() {
    QFETCH(QString, change); QFETCH(bool, initialMatchCase);
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Find pending options "+QTest::currentDataTag()+" 中文.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly search.odt"),source));
    QFile file(source); QVERIFY(file.open(QIODevice::ReadOnly)); const auto original=file.readAll(); file.close();
    auto cleanup=qScopeGuard([&] { session->close(true); configure(0,0,false,false,"en"); window->resize(1440,900); });
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly()); QTRY_VERIFY(session->findAvailable());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *query=findItem("find-query"), *matchCase=findItem("find-match-case"), *bar=findItem("classicFindBar");
    QTRY_VERIFY(query && matchCase && bar && query->hasActiveFocus());
    matchCase->setProperty("checked",initialMatchCase);
    QGuiApplication::clipboard()->setText("alpha"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("alpha"));
#ifdef Q_OS_UNIX
    const auto pid=pid_t(session->engineProcessId()); QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    bool paused=true;
    auto resume=qScopeGuard([&] { if(paused && session->engineProcessId()==pid) ::kill(pid,SIGCONT); });
#endif
    QSignalSpy found(session,&lm::DocumentSession::findFinished);
    QTest::keyClick(window,Qt::Key_Return); QVERIFY(session->findPending());
    if(change=="query") {
      QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); QGuiApplication::clipboard()->setText("omega");
      QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier); QCOMPARE(query->property("text").toString(),QString("omega"));
    } else if (change=="case") {
      matchCase->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
      QCOMPARE(matchCase->property("checked").toBool(),!initialMatchCase);
    } else {
      auto *diacritics = findItem("find-match-diacritics");
      QVERIFY(diacritics && diacritics->isEnabled() && !diacritics->property("checked").toBool());
      diacritics->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(diacritics->property("checked").toBool());
    }
#ifdef Q_OS_UNIX
    QVERIFY(::kill(pid,SIGCONT)==0); paused=false;
#endif
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QCOMPARE(found.last()[3].toString(),initialMatchCase?QString("alpha"):QString("Alpha"));
    QTRY_VERIFY(!session->findPending() && session->pendingTileCount()==0);
    capture(QString("classic-find-pending-")+QTest::currentDataTag());
    // An old request must not relabel the query/options the user changed.
    QCOMPARE(bar->property("resultText").toString(),QString());
    QCOMPARE(findItem("find-result-label")->property("text").toString(),QString());
    QTRY_VERIFY(session->findAvailable()); query->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),2,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QCOMPARE(found.last()[3].toString(),change=="query"?QString("omega"):
             initialMatchCase?QString("Alpha"):QString("alpha"));
    QCOMPARE(bar->property("resultText").toString(),QString("Match selected"));
    QTRY_COMPARE(session->pendingTileCount(),0);
    capture(QString("classic-find-pending-")+QTest::currentDataTag()+"-current");
    QVERIFY(!session->dirty()); session->close(true);
    QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(),original);
  }
#ifdef Q_OS_UNIX
  void classicNavigationRevealCancellation_data() {
    QTest::addColumn<bool>("changeFocus");
    QTest::newRow("focus-cancel") << true;
    QTest::newRow("scroll-cancel") << false;
  }
  void classicNavigationRevealCancellation() {
    QFETCH(bool,changeFocus);
    configure(0,1,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Navigation cancellation owned 中文.odt";
    QFile::remove(source);QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"),source));
    QFile file(source);QVERIFY(file.open(QIODevice::ReadOnly));const auto original=file.readAll();file.close();
    const auto cleanup=qScopeGuard([&]{session->close(true);configure(0,0,false,false,"en");});
    session->open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy handled(session,&lm::DocumentSession::navigationKeyHandled);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);QTRY_COMPARE_WITH_TIMEOUT(handled.size(),1,10000);
    QTRY_VERIFY(session->surroundingText().contains("Page 8, line 18."));
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    const auto epoch=session->documentEpoch(),oldTicket=handled.last()[1].toULongLong();
    document->setScrollY(0);QTRY_COMPARE(session->pendingTileCount(),0);
    const auto pid=pid_t(session->engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    bool paused=true;const auto resume=qScopeGuard([&]{if(paused && session->engineProcessId()==pid)::kill(pid,SIGCONT);});
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    // Explicit fault injection: neither an earlier ticket nor a different
    // document may reveal the pending navigation's cursor.
    QVERIFY(QMetaObject::invokeMethod(session,"navigationKeyHandled",Qt::DirectConnection,Q_ARG(quint64,epoch),Q_ARG(quint64,oldTicket)));
    QVERIFY(QMetaObject::invokeMethod(session,"navigationKeyHandled",Qt::DirectConnection,Q_ARG(quint64,epoch-1),Q_ARG(quint64,oldTicket+1)));
    QCOMPARE(document->scrollY(),qreal(0));
    auto *menu=findItem("classic-menu-0");QVERIFY(menu);
    if(changeFocus) {menu->forceActiveFocus();QTRY_VERIFY(menu->hasActiveFocus());}
    else {
      const auto center=document->mapToScene(QPointF(100,100));
      QWheelEvent wheel(center,window->mapToGlobal(center.toPoint()),{},QPoint(0,-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
      QGuiApplication::sendEvent(window,&wheel);QVERIFY(document->scrollY()>0);
    }
    const auto manualScroll=document->scrollY();const auto previousSignals=handled.size();
    QVERIFY(::kill(pid,SIGCONT)==0);paused=false;
    QTRY_COMPARE_WITH_TIMEOUT(handled.size(),previousSignals+1,10000);
    QCOMPARE(document->scrollY(),manualScroll);if(changeFocus)QVERIFY(menu->hasActiveFocus());
    QTRY_COMPARE(session->pendingTileCount(),0);capture(QString("classic-navigation-cancel-%1").arg(QTest::currentDataTag()));
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(handled.size(),previousSignals+2,10000);
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    QVERIFY(document->hasActiveFocus() && !session->dirty());QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),original);
  }
#endif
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
  app.setApplicationName("ClassicSearchNavigationUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicSearchNavigationUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicSearchNavigationUiTests.moc"
