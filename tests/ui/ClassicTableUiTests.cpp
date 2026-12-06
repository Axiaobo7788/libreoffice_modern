// Classic UI table creation, structure, borders, conversion & sorting workflows.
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
#include <LibreOfficeKit/LibreOfficeKitEnums.h>

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicTableUiTests : public QObject {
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
  void classicTableDimensionCommit_data() {
    QTest::addColumn<QString>("field");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("activation");
    QTest::addColumn<int>("wantedRows");
    QTest::addColumn<int>("wantedColumns");
    QTest::newRow("mouse-last-column") << "Columns" << "3" << "mouse" << 2 << 3;
    QTest::newRow("return-in-column") << "Columns" << "3" << "return" << 2 << 3;
    QTest::newRow("tab-space-last-row") << "Rows" << "3" << "space" << 3 << 2;
    QTest::newRow("over-budget-no-blur") << "Columns" << "17" << "overflow" << 0 << 0;
    QTest::newRow("empty-no-blur") << "Columns" << "" << "mouse" << 0 << 0;
    QTest::newRow("zero-no-blur") << "Columns" << "0" << "mouse" << 0 << 0;
  }
  void classicTableDimensionCommit() {
    QFETCH(QString,field);QFETCH(QString,typed);QFETCH(QString,activation);
    QFETCH(int,wantedRows);QFETCH(int,wantedColumns);
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source=temporary.path()+"/dimension source "+QString::fromLatin1(QTest::currentDataTag())+".odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &p){QFile f(p);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};const auto original=bytes(source);
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);
    const auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("dimension-failure-"+QString::fromLatin1(QTest::currentDataTag()));QMetaObject::invokeMethod(dialog,"close");session->close(true);QCoreApplication::processEvents();});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved);
    QVERIFY(commands->trigger("writer.insertTable"));QTRY_VERIFY(dialog->property("visible").toBool());
    auto *accept=findItem("tableInsertionAccept");auto *control=findItem("tableInsertion"+field);QVERIFY(accept && control);
    const auto type=[&](QQuickItem *spin,const QString &text){auto *input=spin->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();QTRY_VERIFY(input->hasActiveFocus());QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Backspace);if(!text.isEmpty()){QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);}QTRY_COMPARE(input->property("text").toString(),text);};
    if(activation=="overflow"){type(findItem("tableInsertionRows"),"16");QTest::keyClick(window,Qt::Key_Tab);}
    type(control,typed); // Deliberately do not blur the final edited field.
    capture("classic-table-dimension-"+QString::fromLatin1(QTest::currentDataTag()));
    if(!wantedRows){QVERIFY(!accept->isEnabled());pressRenderedButton(accept);QTest::keyClick(window,Qt::Key_Return);QVERIFY(dialog->property("visible").toBool());QVERIFY(!session->dirty());QCOMPARE(results.size(),0);QCOMPARE(bytes(source),original);return;}
    if(activation=="return")QTest::keyClick(window,Qt::Key_Return);
    else if(activation=="space"){for(int i=0;i<12 && !accept->hasActiveFocus();++i)QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(accept->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else pressRenderedButton(accept);
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(),10000);QTRY_VERIFY(document->hasActiveFocus());
    const auto output=temporary.path()+"/dimension result "+QString::fromLatin1(QTest::currentDataTag())+".odt";session->save(QUrl::fromLocalFile(output));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.first()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--dimensions",QString::number(wantedRows),QString::number(wantedColumns),fixture,output});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(output,evidence+"/"+QFileInfo(output).fileName()));QFile result(evidence+"/dimension-"+QString::fromLatin1(QTest::currentDataTag())+".json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());}
  }
  void classicTableQuickGridWorkflow() {
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=temporary.path()+"/quick grid source.odt";QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};const auto original=bytes(source);
    auto *popup=window->findChild<QObject *>("classicTableQuickPopup");
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");
    auto *document=findItem("documentView");
    QVERIFY(popup && dialog && document);
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("classic-table-quick-grid-failure",true);
      QMetaObject::invokeMethod(popup,"close");QMetaObject::invokeMethod(dialog,"close");
      session->close(true);QCoreApplication::processEvents();
    });
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->textContextValid());
    auto *primary=findItem("tool-writer.insertTable");
    auto *dropDown=findItem("classic-dropdown-.uno:InsertTable");
    QVERIFY(primary && dropDown && primary->isEnabled() && dropDown->isEnabled());

    // The primary action remains the complete dialog; only the separate arrow
    // owns Writer's 10x15 quick-grid controller.
    pressRenderedButton(primary);QTRY_VERIFY(dialog->property("visible").toBool());
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    auto *grid=findItem("classicTableQuickGrid");QVERIFY(grid);QTRY_VERIFY(grid->hasActiveFocus());
    auto *accessible=QAccessible::queryAccessibleInterface(grid);QVERIFY(accessible);
    QCOMPARE(accessible->role(),QAccessible::Table);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Choose table size"));
    QCOMPARE(popup->property("selectedColumns").toInt(),0);
    QCOMPARE(popup->property("selectedRows").toInt(),0);
    QTest::keyClick(window,Qt::Key_Right);QTest::keyClick(window,Qt::Key_Right);QTest::keyClick(window,Qt::Key_Down);
    QTRY_COMPARE(popup->property("selectedColumns").toInt(),2);
    QTRY_COMPARE(popup->property("selectedRows").toInt(),2);
    QTRY_COMPARE(accessible->text(QAccessible::Name),QString::fromUtf8("Insert 2 × 2 table"));
    capture("classic-table-quick-grid-keyboard",true);
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),QString::fromUtf8("插入 2 × 2 表格"));
    capture("classic-table-quick-grid-keyboard-zh",true);
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),QString::fromUtf8("Insert 2 × 2 table"));
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(dropDown->hasActiveFocus());QVERIFY(!session->dirty());

    // The official More Options row must still route to the existing complete
    // dialog rather than inventing a second parameter workflow.
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    auto *more=findItem("classicTableQuickMoreOptions");QVERIFY(more && more->isEnabled());
    auto *moreAccessible=QAccessible::queryAccessibleInterface(more);QVERIFY(moreAccessible);
    QCOMPARE(moreAccessible->text(QAccessible::Name),QString("More table options"));
    pressRenderedButton(more);QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(dialog->property("visible").toBool());QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());

    // A document replacement invalidates the captured epoch and closes the
    // popup before a late click can mutate the replacement document.
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    const auto staleEpoch=session->documentEpoch();session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch()!=staleEpoch,20000);
    QTRY_VERIFY(!popup->property("visible").toBool());QVERIFY(!session->dirty());
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->tableInsertionAvailable() && session->textContextValid());

    // Use the rendered grid, not an internal API, for the real 3x2 insertion.
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    auto *cell=findItem("classicTableQuickCell-3-2");QVERIFY(cell);
    const auto center=cell->mapToScene(QPointF(cell->width()/2,cell->height()/2)).toPoint();
    QTest::mouseMove(window,center);
    QTRY_COMPARE(popup->property("selectedColumns").toInt(),3);
    QTRY_COMPARE(popup->property("selectedRows").toInt(),2);
    capture("classic-table-quick-grid-mouse",true);
    const auto from=results.size();QTest::mouseClick(window,Qt::LeftButton,{},center);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable",from),10000);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    const auto output=temporary.path()+"/quick grid 3x2.odt";
    session->save(QUrl::fromLocalFile(output));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);
    QVERIFY(saved.first()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--dimensions","2","3",fixture,output});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());

    const auto readonly=temporary.path()+"/quick grid readonly.odt";
    QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),readonly));const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY(session->readOnly() && !dropDown->isEnabled());
    pressRenderedButton(dropDown);QVERIFY(!popup->property("visible").toBool());
    QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-table-quick-grid-readonly");
  }
  void classicTableInsertionWorkflow() {
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=temporary.path()+"/Table UI source 中文.odt";QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};const auto original=bytes(source);
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);
    const auto hasTableGrid=[&] {
      window->update();const auto frame=window->grabWindow();if(frame.isNull())return false;
      const auto r=document->mapRectToScene(document->boundingRect());const auto dpr=window->devicePixelRatio();
      const auto crop=QRect(qRound(r.x()*dpr),qRound(r.y()*dpr),qRound(r.width()*dpr),qRound(r.height()*dpr)).intersected(frame.rect());
      const int minimum=qRound(crop.width()*.45);int bands=0;bool previous=false;
      for(int y=crop.top();y<=crop.bottom();++y){int covered=0;for(int x=crop.left();x<=crop.right();++x){auto c=frame.pixelColor(x,y);covered+=c.red()<128 && c.green()<128 && c.blue()<128;}const bool line=covered>minimum;if(line && !previous)++bands;previous=line;}
      return bands>=3;
    };
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);
    const auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("table-insertion-failure");QMetaObject::invokeMethod(dialog,"close");session->close(true);QCoreApplication::processEvents();});
    auto *action=commands->get("writer.insertTable");QVERIFY(action && action->enabled);auto *tool=findItem("tool-writer.insertTable");QVERIFY(tool && tool->isEnabled());
    const auto setDimension=[&](QQuickItem *control,const char *number){
      auto *input=control->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();QTRY_VERIFY(input->hasActiveFocus());
      QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QGuiApplication::clipboard()->setText(QString::fromLatin1(number));QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Tab);
    };
    document->forceActiveFocus();pressRenderedButton(tool);QTRY_VERIFY(dialog->property("visible").toBool());
    auto *columns=findItem("tableInsertionColumns"),*rows=findItem("tableInsertionRows"),*accept=findItem("tableInsertionAccept"),*cancel=findItem("tableInsertionCancel");QVERIFY(columns && rows && accept && cancel);
    auto *generalTitle=findItem("tableInsertionGeneralTitle"),*optionsTitle=findItem("tableInsertionOptionsTitle"),*name=findItem("tableInsertionName"),*heading=findItem("tableInsertionHeading"),*repeatHeading=findItem("tableInsertionRepeatHeading"),*headingRows=findItem("tableInsertionHeadingRows"),*dontSplit=findItem("tableInsertionDontSplit"),*limit=findItem("tableInsertionLimit");
    QVERIFY(generalTitle && optionsTitle && name && heading && repeatHeading && headingRows && dontSplit && limit);
    QCOMPARE(generalTitle->property("text").toString(),QString("General"));
    QCOMPARE(optionsTitle->property("text").toString(),QString("Options"));
    QVERIFY(!name->isEnabled() && heading->isEnabled() && !repeatHeading->isEnabled() && !headingRows->isEnabled() && dontSplit->isEnabled());
    QCOMPARE(heading->property("checked").toBool(),false);QCOMPARE(repeatHeading->property("checked").toBool(),true);
    QCOMPARE(headingRows->property("value").toInt(),1);QCOMPARE(dontSplit->property("checked").toBool(),false);
    auto *a11y=QAccessible::queryAccessibleInterface(columns);QVERIFY(a11y);QCOMPARE(a11y->text(QAccessible::Name),QString("Columns"));
    auto *nameA11y=QAccessible::queryAccessibleInterface(name);QVERIFY(nameA11y);QCOMPARE(nameA11y->text(QAccessible::Name),QString("Name"));
    auto *headingA11y=QAccessible::queryAccessibleInterface(heading);QVERIFY(headingA11y);QCOMPARE(headingA11y->text(QAccessible::Name),QString("Heading"));
    QCOMPARE(columns->property("value").toInt(),2);QCOMPARE(rows->property("value").toInt(),2);capture("classic-table-dialog");
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(generalTitle->property("text").toString(),QString::fromUtf8("常规"));
    QTRY_COMPARE(optionsTitle->property("text").toString(),QString::fromUtf8("选项"));
    QTRY_COMPARE(a11y->text(QAccessible::Name),QString::fromUtf8("列数"));
    QTRY_COMPARE(nameA11y->text(QAccessible::Name),QString::fromUtf8("名称"));
    QTRY_COMPARE(headingA11y->text(QAccessible::Name),QString::fromUtf8("表头"));
    capture("classic-table-dialog-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(generalTitle->property("text").toString(),QString("General"));
    QTRY_COMPARE(a11y->text(QAccessible::Name),QString("Columns"));
    heading->forceActiveFocus();QTRY_VERIFY(heading->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(heading->property("checked").toBool());QCOMPARE(repeatHeading->property("checked").toBool(),true);
    QVERIFY(headingA11y->state().checked);QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(!heading->property("checked").toBool());
    dontSplit->forceActiveFocus();QTRY_VERIFY(dontSplit->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(dontSplit->property("checked").toBool());auto *dontSplitA11y=QAccessible::queryAccessibleInterface(dontSplit);QVERIFY(dontSplitA11y && dontSplitA11y->state().checked);
    QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(!dontSplit->property("checked").toBool());
    const auto before=results.size();setDimension(columns,"32");setDimension(rows,"32");QTRY_COMPARE(columns->property("value").toInt(),32);QTRY_COMPARE(rows->property("value").toInt(),32);
    QVERIFY(!accept->isEnabled());pressRenderedButton(accept);QVERIFY(dialog->property("visible").toBool() && !session->dirty());QCOMPARE(results.size(),before);QCOMPARE(bytes(source),original);capture("classic-table-limit");
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());
    // Original official Table menu shares the same local parameter workflow.
    const auto menus=scriptVariant(findItem("classicChrome")->property("menus")).toList();int index=-1;for(int i=0;i<menus.size();++i)if(menus[i].toMap()["uno"]==QString(".uno:TableMenu"))index=i;QVERIFY(index>=0);
    auto *menu=findItem(QString("classic-menu-%1").arg(index));QVERIFY(menu);pressRenderedButton(menu);QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.insertTable")) && entry->isVisible() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible);
    QCOMPARE(entry->property("displayLabel").toString(), action->label);
    QCOMPARE(entryAccessible->text(QAccessible::Name), action->label);
    capture("classic-table-official-menu");pressRenderedButton(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Insert Table");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(dialog->property("visible").toBool());
    const auto oldEpoch=session->documentEpoch();session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch()!=oldEpoch && session->tableInsertionAvailable(),20000);
    QTRY_VERIFY(!dialog->property("visible").toBool());QVERIFY(!session->dirty());
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(tool);QTRY_VERIFY(dialog->property("visible").toBool());QCOMPARE(columns->property("value").toInt(),2);QCOMPARE(rows->property("value").toInt(),2);
    QCOMPARE(heading->property("checked").toBool(),false);QCOMPARE(dontSplit->property("checked").toBool(),false);
    dontSplit->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(dontSplit->property("checked").toBool());
    auto *input=columns->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();
    for(int i=0;i<12 && !accept->hasActiveFocus();++i)QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(accept->hasActiveFocus());
    const auto from=results.size();QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable",from),10000);QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_VERIFY(document->hasActiveFocus());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);QTRY_VERIFY_WITH_TIMEOUT(hasTableGrid(),10000);capture("classic-table-inserted");
    const auto inserted=temporary.path()+"/table UI inserted.odt",undo=temporary.path()+"/table UI undo.odt",redo=temporary.path()+"/table UI redo.odt",filled=temporary.path()+"/table UI filled.odt",reopened=temporary.path()+"/table UI reopened.odt";
    auto n=saved.size();session->save(QUrl::fromLocalFile(inserted));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY_WITH_TIMEOUT(!hasTableGrid(),10000);n=saved.size();session->save(QUrl::fromLocalFile(undo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY_WITH_TIMEOUT(hasTableGrid(),10000);n=saved.size();session->save(QUrl::fromLocalFile(redo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    document->forceActiveFocus();QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    // Actual document Tab must reach B1, not leave the canvas for Qt chrome.
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(document->hasActiveFocus());QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    n=saved.size();session->save(QUrl::fromLocalFile(filled));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(!session->textContextValid());QVERIFY(document->hasActiveFocus());
    // The pinned Core loses paragraph focus events after table Undo/Redo.
    // Reject stale surrounding-text edits, rather than expose B1 as A1.
    QVERIFY(!document->inputMethodQuery(Qt::ImSurroundingText).isValid());
    const auto dirtyBeforeRejection=session->dirty(),unknownBeforeRejection=session->dirtyStateUnknown();const auto reasonBeforeRejection=session->dirtyStateReason();const auto resultsBeforeRejection=results.size();
    QInputMethodEvent staleReplacement;staleReplacement.setCommitString("BAD",-1,1);QCoreApplication::sendEvent(document,&staleReplacement);QVERIFY(!staleReplacement.isAccepted());
    QVERIFY(!session->insertTable(2,2,session->documentEpoch()));QVERIFY(session->error().contains("Native text context is unavailable"));QCOMPARE(session->dirty(),dirtyBeforeRejection);QCOMPARE(session->dirtyStateUnknown(),unknownBeforeRejection);QCOMPARE(session->dirtyStateReason(),reasonBeforeRejection);QCOMPARE(results.size(),resultsBeforeRejection);capture("classic-table-context-unavailable");
    // A real selection change makes Core refresh its paragraph. This is an
    // explicit user action, not an automatic workaround for the parked gap.
    QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));QTRY_VERIFY(session->textSelectionValid());
    QCOMPARE(document->inputMethodQuery(Qt::ImCurrentSelection).toString(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(session->textContextValid() && session->cursorPosition()==session->anchorPosition());
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(!session->textContextValid());
    QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(session->textContextValid() && session->cursorPosition()==session->anchorPosition());
    n=saved.size();session->save(QUrl::fromLocalFile(filled));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-cell-input");
    session->close();QTRY_VERIFY(!session->ready());session->open(QUrl::fromLocalFile(filled));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-reopened");
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),fixture,inserted,undo,redo,filled,reopened});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    QProcess optionsOracle;optionsOracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--options",fixture,"no-heading-dontsplit@2x2="+inserted,"undo="+undo,"no-heading-dontsplit@2x2="+redo,"no-heading-dontsplit@2x2="+reopened});QVERIFY(optionsOracle.waitForFinished(10000));QVERIFY2(optionsOracle.exitCode()==0,optionsOracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,inserted,undo,redo,filled,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));QFile result(evidence+"/ui-odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());QFile optionsResult(evidence+"/ui-options-odf-check.json");QVERIFY(optionsResult.open(QIODevice::WriteOnly));optionsResult.write(optionsOracle.readAllStandardOutput());}
    struct Matrix { int skin,density,width;bool dark,contrast;const char *language; };
    int matrixIndex=0;
    for(const auto row:QList<Matrix>{{0,0,1440,false,false,"en"},{0,1,1280,true,false,"zh"},{0,2,390,false,true,"zh"},{1,0,800,true,false,"en"},{1,1,1440,false,false,"en"},{1,2,390,false,false,"zh"}}) {
      configure(row.skin,row.density,row.dark,row.contrast,row.language,0);window->resize(row.width,900);
      QTRY_VERIFY(action->enabled);QVERIFY(commands->trigger("writer.insertTable"));QTRY_VERIFY(dialog->property("visible").toBool());
      QTRY_VERIFY(accept->isEnabled());QVERIFY(theme->property("targetHeight").isValid() && theme->property("targetHeight").toInt()>=30);QTRY_VERIFY(columns->height()>=theme->property("targetHeight").toInt());QTRY_VERIFY(rows->height()>=theme->property("targetHeight").toInt());
      const auto outlineVisible=[&](QQuickItem *control) {
        auto *input=control->property("contentItem").value<QQuickItem *>();if(!input)return false;
        // TextInput's paint boundingRect describes its glyphs. Basic's focus
        // rectangle covers the full public item width/height instead.
        const auto frame=window->grabWindow();const auto dpr=window->devicePixelRatio();const auto r=input->mapRectToScene(QRectF(0,0,input->width(),input->height()));
        const auto color=theme->property("accent").value<QColor>();int pixels=0;
        for(int y=qRound(r.top()*dpr);y<qRound(r.bottom()*dpr);++y)for(int x=qRound(r.left()*dpr);x<qRound((r.left()+2)*dpr);++x)if(frame.rect().contains(x,y) && frame.pixelColor(x,y)==color)++pixels;
        return pixels>=r.height()*dpr*.5;
      };
      for(auto *control:{rows,columns}) {
        QTRY_COMPARE(QQmlProperty::read(control,"palette.highlight").value<QColor>(),theme->property("accent").value<QColor>());
        QTRY_COMPARE(QQmlProperty::read(control,"palette.base").value<QColor>(),theme->property("surface").value<QColor>());
        auto *input=control->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();QTRY_VERIFY(input->hasActiveFocus());QTRY_VERIFY(outlineVisible(control));
      }
      if(row.contrast)QVERIFY(ratio(theme->property("accent").value<QColor>(),theme->property("surface").value<QColor>())>=3.0);
      for(auto *control:{columns,rows,accept,cancel}) {const auto area=control->mapRectToScene(control->boundingRect());QVERIFY(area.left()>=0 && area.top()>=0 && area.right()<=window->width() && area.bottom()<=window->height());}
      checkLabels(window->contentItem());capture(QString("classic-table-dialog-matrix-%1").arg(matrixIndex++));
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());
    }
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    const auto ro=temporary.path()+"/readonly Table UI.odt";QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),ro));const auto roBytes=bytes(ro);session->open(QUrl::fromLocalFile(ro));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !action->enabled && !tool->isEnabled());emit session->commandState(".uno:InsertTable","enabled");QVERIFY(!action->enabled && !commands->trigger("writer.insertTable"));QVERIFY(!session->dirty());QCOMPARE(bytes(ro),roBytes);capture("classic-table-readonly");
  }
  void classicTableCaptionWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/caption UI source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy finished(session,
                        &lm::DocumentSession::tableCaptionFinished);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto *dialog = window->findChild<QObject *>("tableCaptionDialog");
    auto *document = findItem("documentView");
    QVERIFY(dialog && document);
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("table-caption-ui-failure");
      QMetaObject::invokeMethod(dialog, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText() ==
                    QStringLiteral("Beta 字体测试。") &&
                session->cursorPosition() == session->surroundingText().size() &&
                session->tableInsertionAvailable());
    auto from = results.size();
    QVERIFY(session->insertTable(2, 2, session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCaptionAvailable(), 10000);
    auto *action = commands->get("writer.insertTableCaption");
    QVERIFY(action && action->enabled &&
            action->uno == ".uno:InsertCaptionDialog");
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto baseline = temporary.path() + "/caption UI baseline.odt";
    QVERIFY(QFile::copy(source, baseline));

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
    openInsert();
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    QQuickItem *entry = nullptr;
    int captionIndex = -1;
    for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
      list->setProperty("currentIndex", i);
      QCoreApplication::processEvents();
      auto *candidate = list->property("currentItem").value<QQuickItem *>();
      if (candidate && candidate->objectName() ==
                           "classic-menu-entry-writer.insertTableCaption") {
        entry = candidate;
        captionIndex = i;
      }
    }
    QVERIFY(captionIndex >= 0);
    QTRY_VERIFY(entry && entry->isVisible() && entry->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, captionIndex),
                                      Q_ARG(int, 0)));
    QCoreApplication::processEvents();
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible());
    capture("classic-table-caption-official-menu");
    // ListView reuses delegates. Window capture can process a pending layout
    // and recycle the pointer found above, so resolve the rendered entry again
    // before using its geometry for the real mouse activation.
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible());
    const auto visibleEntry =
        entry->mapRectToItem(list, entry->boundingRect())
            .intersected(list->boundingRect());
    QVERIFY2(visibleEntry.width() > 0 &&
                 visibleEntry.height() >= entry->height() - 1.0,
             qPrintable(QStringLiteral(
                            "caption entry rect=%1,%2 %3x%4; visible=%5,%6 "
                            "%7x%8; list=%9x%10 contentY=%11")
                            .arg(entry->mapRectToItem(list,
                                                      entry->boundingRect())
                                     .x())
                            .arg(entry->mapRectToItem(list,
                                                      entry->boundingRect())
                                     .y())
                            .arg(entry->width())
                            .arg(entry->height())
                            .arg(visibleEntry.x())
                            .arg(visibleEntry.y())
                            .arg(visibleEntry.width())
                            .arg(visibleEntry.height())
                            .arg(list->width())
                            .arg(list->height())
                            .arg(list->property("contentY").toReal())));
    QSignalSpy entryClicks(entry, SIGNAL(clicked()));
    QTest::mouseClick(window, Qt::LeftButton, {},
                      list->mapToScene(visibleEntry.center()).toPoint());
    QTRY_COMPARE(entryClicks.size(), 1); // Real mouse activation.
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *text = findItem("tableCaptionText");
    auto *accept = findItem("tableCaptionAccept");
    auto *cancel = findItem("tableCaptionCancel");
    QVERIFY(text && accept && cancel);
    QTRY_VERIFY(text->hasActiveFocus());
    QVERIFY(!accept->isEnabled());
    auto *textA11y = QAccessible::queryAccessibleInterface(text);
    auto *acceptA11y = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(textA11y && acceptA11y);
    QCOMPARE(textA11y->text(QAccessible::Name),
             QString("Table caption text"));
    QVERIFY(textA11y->text(QAccessible::Description).contains("above"));
    QCOMPARE(acceptA11y->text(QAccessible::Name),
             QString("Insert table caption"));
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    // Runtime translation updates the already-instantiated dialog and its
    // accessibility strings without changing the Writer document language.
    configure(0, 1, false, false, "zh");
    QVERIFY(commands->trigger("writer.insertTableCaption"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(dialog->property("title").toString(), QString("题注"));
    QTRY_COMPARE(textA11y->text(QAccessible::Name), QString("表格题注文本"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    configure(0, 1, false, false, "en");
    QTRY_VERIFY(action->enabled);

    // Keyboard traversal of the same original Insert menu must reach the
    // typed entry, then Return in the field must submit the real workflow.
    openInsert();
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    bool reached = false;
    for (int i = 0; i < list->property("count").toInt(); ++i) {
      auto *current = list->property("currentItem").value<QQuickItem *>();
      if (current && current->objectName() ==
                         "classic-menu-entry-writer.insertTableCaption") {
        reached = true;
        break;
      }
      QTest::keyClick(window, Qt::Key_Down);
    }
    QVERIFY(reached);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                text->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Example caption 中文");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(text->property("text").toString(),
                 QString("Example caption 中文"));
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-table-caption-dialog");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    capture("classic-table-caption-applied");
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    const auto readonly = temporary.path() + "/caption UI readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", baseline, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    openInsert();
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible());
    QVERIFY(!entry->isEnabled() && !action->enabled);
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, captionIndex),
                                      Q_ARG(int, 0)));
    QCoreApplication::processEvents();
    pressRenderedButton(entry);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-table-caption-readonly");
  }
  void classicTableStructureWorkflow_data() {
    QTest::addColumn<QString>("mode");QTest::addColumn<QString>("id");QTest::addColumn<int>("activation");
    QTest::addColumn<int>("width");
    QTest::newRow("rows-before") << QString("rows-before") << QString("writer.tableRowsBefore") << 0 << 1440;
    QTest::newRow("rows-after") << QString("rows-after") << QString("writer.tableRowsAfter") << 1 << 1440;
    QTest::newRow("columns-before") << QString("columns-before") << QString("writer.tableColumnsBefore") << 2 << 1440;
    QTest::newRow("columns-after") << QString("columns-after") << QString("writer.tableColumnsAfter") << 3 << 1440;
    QTest::newRow("dock-mouse") << QString("rows-after") << QString("writer.tableRowsAfter") << 4 << 1440;
    QTest::newRow("dock-keyboard") << QString("columns-before") << QString("writer.tableColumnsBefore") << 5 << 1440;
    QTest::newRow("narrow-dock-mouse") << QString("rows-after") << QString("writer.tableRowsAfter") << 4 << 800;
    QTest::newRow("narrow-dock-keyboard") << QString("columns-before") << QString("writer.tableColumnsBefore") << 5 << 800;
  }
  void classicTableStructureWorkflow() {
    QFETCH(QString,mode);QFETCH(QString,id);QFETCH(int,activation);
    QFETCH(int,width);
    configure(0,0,false,false,activation == 5 ? "zh" : "en");window->resize(width,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto route=QString::fromLatin1(QTest::currentDataTag());
    const auto prefix=temporary.path()+"/UI structure "+route,source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("table-structure-failure-"+route);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get(id);QVERIFY(action && action->arguments.isEmpty() && !action->checkable);
    auto *tableDock=findItem("classicBottomDock");
    QVERIFY(tableDock && !tableDock->isVisible());
    auto *objectStatus = findItem("statusObjectInfo");
    QVERIFY(objectStatus && !objectStatus->isVisible());
    QTRY_VERIFY(action->stateObserved);QVERIFY(!action->enabled && !commands->trigger(id));QVERIFY(!session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    auto n=results.size();pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    if (width == 800 && activation == 4) {
      QTRY_VERIFY(objectStatus->isVisible());
      QTRY_COMPARE(objectStatus->property("text").toString(), QStringLiteral("Table1:B1"));
      const auto *accessible = QAccessible::queryAccessibleInterface(objectStatus);
      QVERIFY(accessible && accessible->role() == QAccessible::StaticText);
      QCOMPARE(accessible->text(QAccessible::Name), QStringLiteral("Table1:B1"));
    }
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTest::keyClick(window,Qt::Key_Home);QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(action->enabled);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QTRY_VERIFY(action->enabled);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
      QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableInsertMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    QQuickItem *entry=nullptr;
    if (activation < 4) {
      openMenu();
      QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible() && entry->isEnabled());
      auto *accessible=QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name),action->label);
      // The native row/column parameter dialogs remain disabled fixtures.
      QVERIFY(!findItem("classic-menu-entry-.uno:InsertRowDialog")->isEnabled());
      QVERIFY(!findItem("classic-menu-entry-.uno:InsertColumnDialog")->isEnabled());
      checkLabels(window->contentItem());
      capture("classic-table-structure-menu-"+route);
    }
    n=results.size();
    if (activation >= 4) {
      QTRY_VERIFY(tableDock->isVisible());
      auto *toolbar=findItem("classicTableToolbar");
      auto *statusBar=findItem("statusBar");
      QVERIFY(toolbar && toolbar->isVisible() && statusBar && statusBar->isVisible());
      QCOMPARE(qRound(tableDock->mapToScene(QPointF(0, tableDock->height())).y()),
               qRound(statusBar->mapToScene(QPointF()).y()));
      const auto *toolbarAccessible=QAccessible::queryAccessibleInterface(toolbar);
      QVERIFY(toolbarAccessible && toolbarAccessible->role()==QAccessible::ToolBar);
      QCOMPARE(toolbarAccessible->text(QAccessible::Name),
               activation == 5 ? QString("表格") : QString("Table"));
      QTRY_VERIFY((entry=findItem("tool-"+id)) && entry->isVisible() && entry->isEnabled());
      const auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      QCOMPARE(entryAccessible->text(QAccessible::Name),
               activation == 5 ? QString("在前方插入列") : action->label);
      capture("classic-table-bottom-dock-"+route);
      if (activation==4) {
        pressRenderedButton(entry);
      } else {
        auto *first=findItem("tool-writer.tableRowsBefore");
        QVERIFY(first);
        for (int attempt=0; attempt<5 && !first->hasActiveFocus(); ++attempt)
          QTest::keyClick(window, Qt::Key_F6);
        QTRY_VERIFY(first->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Right);
        QTest::keyClick(window, Qt::Key_Right);
        QTRY_VERIFY(entry->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
      }
    } else if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Down);QCOMPARE(list->property("currentIndex").toInt(),1);
      QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    } else if(activation==2) {
      entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    } else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() && menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!menu->property("visible").toBool());
      QTRY_VERIFY(findItem("classic-menu-6")->hasActiveFocus());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-"+id) && findItem("palette-"+id)->isVisible() && findItem("palette-"+id)->isEnabled());
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,n),10000);
    if (activation==5) {
      // Fixed Writer retains the focused Table button after keyboard insertion.
      QTRY_VERIFY(entry->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Escape);
    }
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-structure-applied-"+route);
    n=saved.size();session->save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    if (width == 800 && activation == 4) {
      const auto undoBeforeFind = session->undoHistory();
      const auto redoBeforeFind = session->redoHistory();
      QSignalSpy found(session, &lm::DocumentSession::findFinished);
      QTest::keyClick(window, Qt::Key_End);
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY_WITH_TIMEOUT(!session->textContextValid() &&
                                  session->findAvailable(), 10000);
      QTRY_VERIFY(tableDock->isVisible());
      QVERIFY(entry->isVisible() && !entry->isEnabled());
      QVERIFY(!session->tableSelectionAvailable());
      QVERIFY(!session->literalReplaceAvailable() &&
              !session->literalReplaceAllAvailable() &&
              !session->literalScopedFindAllAvailable());
      QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
      auto *findBar = findItem("classicFindBar");
      QTRY_VERIFY(findBar && findBar->isVisible());
      auto *query = findItem("find-query");
      QTRY_VERIFY(query && query->hasActiveFocus());
      QGuiApplication::clipboard()->setText("No matching word ZXQ");
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      QTest::keyClick(window, Qt::Key_Return);
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 15000);
      QVERIFY(!found.last()[2].toBool() && found.last()[5].toString().isEmpty());
      QTRY_VERIFY(session->findAvailable() && !session->textContextValid());
      QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
      QGuiApplication::clipboard()->setText("B1 value");
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      QTest::keyClick(window, Qt::Key_Return);
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 2, 15000);
      QVERIFY(found.last()[2].toBool());
      QCOMPARE(found.last()[3].toString(), QStringLiteral("B1 value"));
      QVERIFY(found.last()[5].toString().isEmpty());
      capture("classic-find-after-narrow-table-cell-home");
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!findBar->isVisible() && document->hasActiveFocus());
      QVERIFY(!session->dirty());
      QCOMPARE(session->undoHistory(), undoBeforeFind);
      QCOMPARE(session->redoHistory(), redoBeforeFind);
    }
    QTRY_VERIFY(commands->get("edit.undo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready());QVERIFY(!action->enabled);
    QTRY_VERIFY(!tableDock->isVisible());
    QTRY_VERIFY(!objectStatus->isVisible());
    session->open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--structure",mode,fixture,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/ui-structure-"+route+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    const auto readonly=QFileInfo(fixture).dir().filePath("readonly mixed script.odt");const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!objectStatus->isVisible());
    // Old enabled state cannot override readonly or expose a queued mutation.
    QMetaObject::invokeMethod(session,"commandState",Qt::DirectConnection,Q_ARG(QString,action->uno),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(id));
    configure(1,2,true,true,"zh");window->resize(390,760);openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible());
    QVERIFY(!entry->isEnabled());checkLabels(window->contentItem());n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-table-structure-readonly-"+route);
  }
  void classicSplitTableCellWorkflow_data() {
    QTest::addColumn<bool>("viaDock");
    QTest::newRow("menu") << false;
    QTest::newRow("dock") << true;
  }
  void classicSplitTableCellWorkflow() {
    QFETCH(bool, viaDock);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI split cell"+(viaDock?" dock":""),source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),
        split(session,&lm::DocumentSession::splitTableCellFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("classic-split-cell-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get("writer.tableSplitCell");QVERIFY(action && action->uno==".uno:SplitCell" && action->arguments.isEmpty() && !action->checkable);
    QVERIFY(!action->enabled && !commands->trigger(action->id) && !session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *tableDialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(tableDialog);QTRY_VERIFY(tableDialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->splitTableCellAvailable(),10000);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        QQuickItem *collapsed=nullptr;
        QTRY_VERIFY((collapsed=findItem("classicCollapsedMenu")) && collapsed->isVisible());pressRenderedButton(collapsed);
        QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
    };
    QQuickItem *entry = nullptr;
    if (viaDock) {
      QTRY_VERIFY((entry = findItem("tool-writer.tableSplitCell")) &&
                  entry->isVisible() && entry->isEnabled());
      capture("classic-table-dock-split-cell");
    } else {
      openMenu();
      QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSplitCell")) && entry->isVisible() && entry->isEnabled());
    }
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             viaDock ? QString("Split Cells") : action->label);
    QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    pressRenderedButton(entry);
    auto *dialog=window->findChild<QObject *>("splitTableCellDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    auto *amount=findItem("splitTableCellAmount"),*horizontal=findItem("splitTableCellHorizontal"),
        *vertical=findItem("splitTableCellVertical"),*proportional=findItem("splitTableCellProportional"),
        *accept=findItem("splitTableCellAccept"),*cancel=findItem("splitTableCellCancel");
    QVERIFY(amount && horizontal && vertical && proportional && accept && cancel);
    QCOMPARE(amount->property("from").toInt(),2);QCOMPARE(amount->property("to").toInt(),20);QCOMPARE(amount->property("value").toInt(),2);
    auto *amountInput=amount->property("contentItem").value<QQuickItem *>();QVERIFY(amountInput);QTRY_VERIFY(amountInput->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(amount);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Number of cells"));
    for(auto *control:{horizontal,vertical,proportional}){accessible=QAccessible::queryAccessibleInterface(control);QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());}
    QVERIFY(horizontal->property("checked").toBool() && proportional->isEnabled());
    pressRenderedButton(vertical);QVERIFY(vertical->property("checked").toBool() && !proportional->isEnabled() && !proportional->property("checked").toBool());
    pressRenderedButton(horizontal);QVERIFY(horizontal->property("checked").toBool() && proportional->isEnabled());pressRenderedButton(proportional);QVERIFY(proportional->property("checked").toBool());
    checkLabels(window->contentItem());capture("classic-split-cell-dialog");
    amountInput->forceActiveFocus();QTRY_VERIFY(amountInput->hasActiveFocus());n=split.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(split.size(),n+1,10000);QVERIFY(split.last()[5].toBool() && split.last()[6].toString().isEmpty());
    QCOMPARE(split.last()[2].toInt(),2);QVERIFY(split.last()[3].toBool() && split.last()[4].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-split-cell-applied");QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QMetaObject::invokeMethod(session,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(action->id));
    if (viaDock) {
      auto *button = findItem("tool-writer.tableSplitCell");
      QTRY_VERIFY(button && button->isVisible() && !button->isEnabled());
    }
    configure(1,2,true,true,"zh");window->resize(390,760);
    QTest::qWait(20);
    openMenu();
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSplitCell")) && entry->isVisible());QVERIFY(!entry->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible && accessible->state().disabled);checkLabels(window->contentItem());
    capture("classic-split-cell-readonly");QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void classicSplitTableWorkflow_data() {
    QTest::addColumn<QString>("route");
    QTest::newRow("menu") << "menu";
    QTest::newRow("dock") << "dock";
    QTest::newRow("narrow-dock") << "narrow-dock";
  }
  void classicSplitTableWorkflow() {
    QFETCH(QString, route);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = fixtureDir.filePath("table split validation.odt");
    const auto readonlyFixture =
        fixtureDir.filePath("readonly table split.odt");
    const auto prefix = temporary.path() + "/UI-split-table-" + route;
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undone.odt";
    const auto redone = prefix + " redone.odt";
    const auto reopened = prefix + " reopened.odt";
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, baseline));
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy results(session, &lm::DocumentSession::commandResult),
        saved(session, &lm::DocumentSession::saved),
        split(session, &lm::DocumentSession::splitTableFinished);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == uno)
          return true;
      return false;
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-split-table-failure-" + route);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto openTableMenu = [&]() {
      if (auto *top = findItem("classic-menu-6"); top && top->isVisible()) {
        pressRenderedButton(top);
      } else {
        QQuickItem *collapsed = nullptr;
        QTRY_VERIFY((collapsed = findItem("classicCollapsedMenu")) &&
                    collapsed->isVisible());
        pressRenderedButton(collapsed);
        QQuickItem *table = nullptr;
        QTRY_VERIFY((table = findItem("classic-menu-entry-.uno:TableMenu")) &&
                    table->isVisible());
        pressRenderedButton(table);
      }
    };

    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *action = commands->get("writer.tableSplitTable");
    QVERIFY(action && action->uno == ".uno:SplitTable" &&
            action->arguments.isEmpty() && !action->checkable);
    QVERIFY(!action->enabled && !commands->trigger(action->id) &&
            !session->dirty());

    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    // Enter Table row 0: Split Table remains disabled on menu and dock.
    auto n = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", n));
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(), QStringLiteral("H1"),
                              10000);
    QVERIFY(!action->enabled && !session->splitTableAvailable());
    openTableMenu();
    QQuickItem *menuEntry = nullptr;
    QTRY_VERIFY((menuEntry = findItem("classic-menu-entry-writer.tableSplitTable")) &&
                menuEntry->isVisible());
    QVERIFY(!menuEntry->isEnabled());
    pressRenderedButton(menuEntry);
    QTest::qWait(30);
    auto *dialog = window->findChild<QObject *>("splitTableDialog");
    QVERIFY(dialog && !dialog->property("visible").toBool());
    if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
      QMetaObject::invokeMethod(menu, "close");
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    // Move to row 2 (R2C1 中文): Split Table becomes enabled on menu and dock.
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(), QStringLiteral("R1C1"),
                              10000);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("R2C1 中文"), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->splitTableAvailable(),
                             10000);

    if (route == "narrow-dock") {
      configure(1, 2, true, true, "zh");
      window->resize(390, 760);
      QTest::qWait(30);
    }

    QQuickItem *entry = nullptr;
    if (route == "dock") {
      QTRY_VERIFY((entry = findItem("tool-writer.tableSplitTable")) &&
                  entry->isVisible() && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), QString("Split Table"));
      const auto iconUrl =
          QQmlProperty::read(entry, QStringLiteral("icon.source")).toUrl();
      QVERIFY2(iconUrl.toString().endsWith(
                   QStringLiteral("/assets/classic/colibre/light/splittable.svg")),
               qPrintable(iconUrl.toString()));
      if (iconUrl.isLocalFile())
        QVERIFY(QFileInfo::exists(iconUrl.toLocalFile()));
      capture("classic-table-dock-split-table");
      auto *first = findItem("tool-writer.tableRowsBefore");
      QVERIFY(first);
      for (int i = 0; i < 5 && !first->hasActiveFocus(); ++i)
        QTest::keyClick(window, Qt::Key_F6);
      QTRY_VERIFY(first->hasActiveFocus());
      for (int i = 0; i < 12 && !entry->hasActiveFocus(); ++i)
        QTest::keyClick(window, Qt::Key_Right);
      QTRY_VERIFY(entry->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      openTableMenu();
      QTRY_VERIFY((entry = findItem("classic-menu-entry-writer.tableSplitTable")) &&
                  entry->isVisible() && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name),
               route == "narrow-dock" ? QString("拆分表格...") : action->label);
      if (route == "menu")
        capture("classic-table-menu-split-table");
      pressRenderedButton(entry);
    }

    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *copyRadio = findItem("splitTableCopyHeading");
    auto *customApplyRadio = findItem("splitTableCustomHeadingApplyStyle");
    auto *customRadio = findItem("splitTableCustomHeading");
    auto *noHeadingRadio = findItem("splitTableNoHeading");
    auto *accept = findItem("splitTableAccept");
    auto *cancel = findItem("splitTableCancel");
    QVERIFY(copyRadio && customApplyRadio && customRadio && noHeadingRadio &&
            accept && cancel);
    QTRY_VERIFY(copyRadio->hasActiveFocus());
    QVERIFY(copyRadio->property("checked").toBool());
    QCOMPARE(dialog->property("selectedMode").toInt(), 2);
    for (auto *control :
         {copyRadio, customApplyRadio, customRadio, noHeadingRadio, accept, cancel}) {
      auto *accessible = QAccessible::queryAccessibleInterface(control);
      QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    }
    if (route == "narrow-dock") {
      QCOMPARE(dialog->property("title").toString(), QString("拆分表格"));
      QCOMPARE(copyRadio->property("text").toString(), QString("复制标题"));
      QCOMPARE(customApplyRadio->property("text").toString(),
               QString("自定义标题 (应用样式)"));
      QCOMPARE(customRadio->property("text").toString(), QString("自定义标题"));
      QCOMPARE(noHeadingRadio->property("text").toString(), QString("无标题"));
      QCOMPARE(accept->property("text").toString(), QString("确定"));
      QCOMPARE(cancel->property("text").toString(), QString("取消"));
    }
    checkLabels(window->contentItem());
    capture("classic-split-table-dialog-" + route);

    // Keyboard Up/Down, Tab/Backtab, and Escape cancel restore document focus.
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(customApplyRadio->hasActiveFocus() &&
                customApplyRadio->property("checked").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(customRadio->hasActiveFocus() &&
                customRadio->property("checked").toBool());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_VERIFY(noHeadingRadio->hasActiveFocus() &&
                noHeadingRadio->property("checked").toBool());
    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(customRadio->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(cancel->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());
    QVERIFY(!session->dirty());

    // Reopen, choose mode (1 in dock, 2 in menu/narrow-dock), and apply.
    const int expectedMode = route == "dock" ? 1 : 2;
    if (route == "dock") {
      pressRenderedButton(findItem("tool-writer.tableSplitTable"));
    } else {
      openTableMenu();
      QTRY_VERIFY((entry = findItem("classic-menu-entry-writer.tableSplitTable")) &&
                  entry->isVisible() && entry->isEnabled());
      pressRenderedButton(entry);
    }
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(copyRadio->hasActiveFocus());
    if (expectedMode == 1) {
      QTest::keyClick(window, Qt::Key_Up);
      QTRY_VERIFY(noHeadingRadio->hasActiveFocus() &&
                  noHeadingRadio->property("checked").toBool());
    }
    n = split.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), n + 1, 15000);
    QCOMPARE(split.last()[2].toInt(), expectedMode);
    QVERIFY2(split.last()[3].toBool(),
             qPrintable(split.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    capture("classic-split-table-applied-" + route);
    QCOMPARE(bytes(source), original);

    // Ctrl+Z Undo (returns clean before save) -> Ctrl+Shift+Z Redo -> Save -> Undo -> Redo -> Reopen.
    n = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(receipt(".uno:Undo", n));
    QTRY_VERIFY(!session->dirty());
    n = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(receipt(".uno:Redo", n));
    QTRY_VERIFY(session->dirty());

    auto s = saved.size();
    session->save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), s + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    n = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(receipt(".uno:Undo", n));
    QTRY_VERIFY(session->dirty());
    s = saved.size();
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), s + 1, 10000);

    n = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(receipt(".uno:Redo", n));
    s = saved.size();
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), s + 1, 10000);

    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    s = saved.size();
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), s + 1, 10000);

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_split_table.py"),
         QStringLiteral("--mode"), QString::number(expectedMode), fixture,
         baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // LoadReadonly disables both menu and dock entries at row 2.
    const auto readonlyCopy = prefix + " readonly.odt";
    QVERIFY(QFile::copy(readonlyFixture, readonlyCopy));
    const auto readonlyBytes = bytes(readonlyCopy);
    session->open(QUrl::fromLocalFile(readonlyCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral(QStringLiteral("R2C1 中文"), false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    const QRectF cellRect = found.last()[4].toRectF();
    const QPoint cellPt(qRound(cellRect.center().x()),
                        qRound(cellRect.center().y()));
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, cellPt, 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, cellPt, 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableContextGeneration() > 0 &&
                                 session->surroundingText() ==
                                     QStringLiteral("R2C1 中文"),
                             10000);
    QVERIFY(!action->enabled && !commands->trigger(action->id));
    if (route == "dock") {
      auto *dockBtn = findItem("tool-writer.tableSplitTable");
      QTRY_VERIFY(dockBtn && dockBtn->isVisible() && !dockBtn->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(dockBtn);
      QVERIFY(accessible && accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), QString("Split Table"));
    }
    openTableMenu();
    QTRY_VERIFY((entry = findItem("classic-menu-entry-writer.tableSplitTable")) &&
                entry->isVisible() && !entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    checkLabels(window->contentItem());
    capture("classic-split-table-readonly-" + route);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonlyCopy), readonlyBytes);
  }
  void classicTableDeleteWorkflow_data() {
    QTest::addColumn<QString>("mode");QTest::addColumn<QString>("id");QTest::addColumn<int>("activation");
    QTest::newRow("delete-rows") << QString("delete-rows") << QString("writer.tableDeleteRows") << 0;
    QTest::newRow("delete-columns") << QString("delete-columns") << QString("writer.tableDeleteColumns") << 1;
    QTest::newRow("delete-table") << QString("delete-table") << QString("writer.tableDeleteTable") << 2;
    QTest::newRow("delete-table-palette") << QString("delete-table-palette") << QString("writer.tableDeleteTable") << 3;
  }
  void classicTableDeleteWorkflow() {
    QFETCH(QString,mode);QFETCH(QString,id);QFETCH(int,activation);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI delete "+mode,source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("table-delete-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get(id);QVERIFY(action && action->arguments.isEmpty() && !action->checkable);
    QTRY_VERIFY(action->stateObserved);QVERIFY(!action->enabled && !commands->trigger(id));QVERIFY(!session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    auto n=results.size();pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTest::keyClick(window,Qt::Key_Home);QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(action->enabled);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QTRY_VERIFY(action->enabled);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
      QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableDeleteMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    openMenu();QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible() && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled);
    // Merge/split remain actual disabled official fixtures, not new commands.
    checkLabels(window->contentItem());capture("classic-table-delete-menu-"+mode);
    n=results.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Down);QCOMPARE(list->property("currentIndex").toInt(),1);
      QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    } else if(activation==2) {
      entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    } else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() && menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!menu->property("visible").toBool());
      QTRY_VERIFY(findItem("classic-menu-6")->hasActiveFocus());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-"+id) && findItem("palette-"+id)->isVisible() && findItem("palette-"+id)->isEnabled());
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,n),10000);QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-delete-applied-"+mode);
    n=saved.size();session->save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready());QVERIFY(!action->enabled);
    session->open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--delete",mode=="delete-table-palette" ? "delete-table" : mode,fixture,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/ui-delete-"+mode+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    const auto readonly=prefix+" readonly table.odt";
    QProcess readonlyCopy;readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));QVERIFY(!session->dirty());
    // Old enabled state cannot override readonly or expose a queued mutation.
    QMetaObject::invokeMethod(session,"commandState",Qt::DirectConnection,Q_ARG(QString,action->uno),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(id));
    configure(1,2,true,true,"zh");window->resize(390,760);openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible());
    QVERIFY(!entry->isEnabled());checkLabels(window->contentItem());n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-table-delete-readonly-"+mode);
  }
  void classicTableGeometryWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI table geometry.odt";
    QVERIFY(QFile::copy(fixture, source));
    QSignalSpy updated(session, &lm::DocumentSession::tableLayoutUpdated);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-table-geometry-failure");
      if (auto *dialog = window->findChild<QObject *>("tablePropertiesDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),
                             20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText() == QStringLiteral("Beta 字体测试。"));
    pressRenderedButton(findItem("tool-writer.insertTable"));
    auto *insert = window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(insert);
    QTRY_VERIFY(insert->property("opened").toBool());
    pressRenderedButton(findItem("tableInsertionAccept"));
    QTRY_VERIFY_WITH_TIMEOUT(session->tableLayoutAvailable(), 10000);

    auto *dialog = window->findChild<QObject *>("tablePropertiesDialog");
    QVERIFY(dialog);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("tool-writer.tableProperties")) &&
                entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("opened").toBool(), 15000);
    auto *name = findItem("tableLayoutName");
    auto *automatic = findItem("tableLayoutAutomatic");
    auto *center = findItem("tableLayoutCenter");
    auto *width = findItem("tableLayoutWidth");
    auto *apply = findItem("tablePropertiesLayoutApply");
    QVERIFY(name && automatic && center && width && apply);
    QVERIFY(name->property("readOnly").toBool() && !name->property("text").toString().isEmpty());
    QVERIFY(automatic->property("checked").toBool());
    QVERIFY(!width->isEnabled() && !apply->isEnabled());
    QVERIFY(findItem("tableLayoutLeft") && !findItem("tableLayoutLeft")->isEnabled());
    QVERIFY(findItem("tableLayoutRight") && !findItem("tableLayoutRight")->isEnabled());
    pressRenderedButton(center);
    QTRY_VERIFY(center->property("checked").toBool() && width->isEnabled());
    auto *editor = width->property("contentItem").value<QQuickItem *>();
    QVERIFY(editor);
    pressRenderedButton(editor);
    QTRY_VERIFY(editor->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(width);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Width"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (const auto key : {Qt::Key_4, Qt::Key_Period, Qt::Key_5, Qt::Key_0})
      QTest::keyClick(window, key);
    QTRY_COMPARE(editor->property("text").toString(), QString("4.50"));
    QTRY_VERIFY(apply->isEnabled());
    capture("classic-table-geometry-typed");
    apply->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 20000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("widthHundredths").toInt(), 450);
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-table-geometry-applied");

    QTRY_VERIFY_WITH_TIMEOUT(session->tableLayoutAvailable(), 10000);
    QTRY_VERIFY((entry = findItem("tool-writer.tableProperties")) &&
                entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("opened").toBool(), 15000);
    auto *columns = findItem("tablePropertiesTab-columns");
    QVERIFY(columns && columns->isEnabled());
    pressRenderedButton(columns);
    QTRY_VERIFY(columns->property("checked").toBool());
    auto *first = findItem("tableColumnWidth1");
    auto *second = findItem("tableColumnWidth2");
    QVERIFY(first && second && first->isEnabled() && second->isEnabled());
    QCOMPARE(first->property("text").toString(), QString("2.25"));
    QCOMPARE(second->property("text").toString(), QString("2.25"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(first->hasActiveFocus());
    auto *firstAccessible = QAccessible::queryAccessibleInterface(first);
    QVERIFY(firstAccessible);
    QCOMPARE(firstAccessible->text(QAccessible::Name), QString("Column 1 width in inches"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (const auto key : {Qt::Key_1, Qt::Key_Period, Qt::Key_7, Qt::Key_5})
      QTest::keyClick(window, key);
    QTRY_COMPARE(first->property("text").toString(), QString("1.75"));
    QTRY_COMPARE(second->property("text").toString(), QString("2.75"));
    QVERIFY(apply->isEnabled());
    capture("classic-table-column-width-draft");
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(second->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(apply->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 2, 20000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("columns").toMap().value("widths").toList(),
             (QVariantList{175, 275}));
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    capture("classic-table-column-width-applied");

    QTRY_VERIFY_WITH_TIMEOUT(session->tableLayoutAvailable(), 10000);
    QTRY_VERIFY((entry = findItem("tool-writer.tableProperties")) &&
                entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("opened").toBool(), 15000);
    auto *left = findItem("tableLayoutLeft");
    auto *right = findItem("tableLayoutRight");
    QVERIFY(left && right && left->isEnabled() && right->isEnabled());
    auto *leftAccessible = QAccessible::queryAccessibleInterface(left);
    QVERIFY(leftAccessible && leftAccessible->text(QAccessible::Name) == QString("Left"));
    pressRenderedButton(left);
    QTRY_VERIFY(left->property("checked").toBool());
    QVERIFY(!width->isEnabled() && apply->isEnabled());
    capture("classic-table-left-draft");
    apply->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 3, 20000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("alignment").toInt(), 2);
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(session->tableLayoutAvailable(), 10000);
    QTRY_VERIFY((entry = findItem("tool-writer.tableProperties")) &&
                entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(dialog->property("opened").toBool(), 15000);
    QTRY_VERIFY(left->property("checked").toBool());
    QVERIFY(!apply->isEnabled());
    capture("classic-table-left-native-readback");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
  }
  void classicTableBordersWorkflow_data() {
    QTest::addColumn<bool>("viaDock");
    QTest::newRow("menu") << false;
    QTest::newRow("dock") << true;
  }
  void classicTableBordersWorkflow() {
    QFETCH(bool, viaDock);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI table borders"+(viaDock?" dock":""),source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),
        borders(session,&lm::DocumentSession::tableBorderFinished),
        backgrounds(session,&lm::DocumentSession::tableCellBackgroundFinished),
        alignments(session,&lm::DocumentSession::tableCellVerticalAlignmentFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("classic-table-borders-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get("writer.tableProperties");
    QVERIFY(action && action->uno==".uno:TableDialog" && action->arguments.isEmpty() && !action->checkable);
    QVERIFY(!action->enabled && !commands->trigger(action->id) && !session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *insertDialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(insertDialog);QTRY_VERIFY(insertDialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Border cell 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("Border cell 中文"));
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableBorderAvailable(),10000);
    const auto openTableMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        QQuickItem *collapsed=nullptr;QTRY_VERIFY((collapsed=findItem("classicCollapsedMenu")) && collapsed->isVisible());pressRenderedButton(collapsed);
        QQuickItem *table=nullptr;QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
    };
    QQuickItem *entry = nullptr;
    QQuickItem *menuList = nullptr;
    if (viaDock) {
      QTRY_VERIFY((entry = findItem("tool-writer.tableProperties")) &&
                  entry->isVisible() && entry->isEnabled());
      auto *first = findItem("tool-writer.tableRowsBefore");
      QVERIFY(first);
      for (int i = 0; i < 5 && !first->hasActiveFocus(); ++i)
        QTest::keyClick(window, Qt::Key_F6);
      QTRY_VERIFY(first->hasActiveFocus());
      for (int i = 0; i < 20 && !entry->hasActiveFocus(); ++i)
        QTest::keyClick(window, Qt::Key_Right);
      QTRY_VERIFY(entry->hasActiveFocus());
    } else {
      openTableMenu();
      QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible() && entry->isEnabled());
      // Table Properties is the final official Table-menu entry. Bring the real
      // ListView delegate into its clipped viewport before pointer activation.
      menuList=findItem("classicMenuEntries");QVERIFY(menuList);
      menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);menuList->forceActiveFocus();
      QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.tableProperties"));
      entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
      const auto menuContentHeight =
          menuList->property("contentHeight").toDouble();
      QVERIFY(menuContentHeight > 0.0);
      // The final official entry must be reachable whether this menu needs to
      // scroll at the current density or fits completely in a tall viewport.
      // Requiring overflow made a valid, fully visible 1440x900 menu fail.
      if (menuContentHeight > menuList->height())
        QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
      QTRY_VERIFY(entry->mapToScene(QPointF()).y()>=menuList->mapToScene(QPointF()).y());
      QTRY_VERIFY(entry->mapToScene(QPointF(0,entry->height())).y()<=menuList->mapToScene(QPointF(0,menuList->height())).y());
    }
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled && !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             viaDock ? QString("Table Properties") : action->label);
    if (viaDock) {
      capture("classic-table-dock-properties-keyboard");
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      capture("classic-table-properties-menu");
      pressRenderedButton(entry);
    }
    auto *dialog=window->findChild<QObject *>("tablePropertiesDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("opened").toBool());
    const auto openPage = [&](const QString &name) {
      QTRY_VERIFY(dialog->property("opened").toBool());
      auto *tab = findItem("tablePropertiesTab-" + name);
      QVERIFY(tab && tab->isVisible() && tab->isEnabled());
      auto *viewport = findItem("tablePropertiesTabsViewport");
      QVERIFY(viewport);
      viewport->setProperty("contentX", std::max(0.0, tab->x()));
      pressRenderedButton(tab);
      QTRY_VERIFY(tab->property("checked").toBool() && tab->hasActiveFocus());
    };
    openPage("borders");
    QTest::keyClick(window, Qt::Key_Tab);
    QStringList presets{"none","left","right","left-right","top","bottom","top-bottom","outer"};
    for(const auto &preset:presets) {
      auto *button=findItem("tableBorderPreset-"+preset);QVERIFY(button && button->isVisible() && button->isEnabled());
      accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    }
    auto *none=findItem("tableBorderPreset-none");QTRY_VERIFY(none->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(none);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("None border arrangement"));
    checkLabels(window->contentItem());capture("classic-table-properties-dialog");
    n=borders.size();pressRenderedButton(none);QTRY_COMPARE_WITH_TIMEOUT(borders.size(),n+1,10000);
    QVERIFY(borders.last()[3].toBool() && borders.last()[4].toString().isEmpty());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);
    capture("classic-table-border-none");
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableBorderAvailable(),10000);openTableMenu();
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible() && entry->isEnabled());
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);menuList->forceActiveFocus();
    QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.tableProperties"));
    entry=menuList->property("currentItem").value<QQuickItem *>();
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool());openPage("borders");auto *outer=findItem("tableBorderPreset-outer");QVERIFY(outer && outer->isEnabled());
    outer->forceActiveFocus();QTRY_VERIFY(outer->hasActiveFocus());n=borders.size();QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(borders.size(),n+1,10000);QVERIFY(borders.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());capture("classic-table-border-outer-keyboard");
    // Pinned LOK mutates the official Top/Center/Bottom commands reliably but
    // exposes no restorable checked state. Exercise the bounded action-only UI
    // without presenting any of the three buttons as the current value.
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellVerticalAlignmentAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);QTRY_VERIFY(dialog->property("visible").toBool());
    openPage("textFlow");
    auto *alignTop=findItem("tableCellVerticalAlignment-top"),
        *alignCenter=findItem("tableCellVerticalAlignment-center"),
        *alignBottom=findItem("tableCellVerticalAlignment-bottom");
    for(auto *button:{alignTop,alignCenter,alignBottom}) {
      QVERIFY(button && button->isVisible() && button->isEnabled());
      accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
      QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
      QVERIFY(!accessible->text(QAccessible::Description).isEmpty());
      QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    }
    checkLabels(window->contentItem());capture("classic-table-cell-vertical-alignment");
    n=alignments.size();pressRenderedButton(alignCenter);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),n+1,10000);
    QCOMPARE(alignments.last()[2].toString(),QString("center"));
    QVERIFY(alignments.last()[3].toBool() && alignments.last()[4].toString().isEmpty());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-cell-vertical-center");
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellVerticalAlignmentAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(dialog->property("visible").toBool());
    openPage("textFlow");
    alignBottom=findItem("tableCellVerticalAlignment-bottom");QVERIFY(alignBottom && alignBottom->isEnabled());
    alignBottom->forceActiveFocus();QTRY_VERIFY(alignBottom->hasActiveFocus());
    n=alignments.size();QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),n+1,10000);
    QCOMPARE(alignments.last()[2].toString(),QString("bottom"));QVERIFY(alignments.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    capture("classic-table-cell-vertical-bottom-keyboard");
    // The existing Classic Table Properties entry also exposes the bounded
    // official cell-background slice. It is action-only because pinned LOK
    // cannot reliably restore the selected color after Redo or reopen.
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellBackgroundAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);QTRY_VERIFY(dialog->property("visible").toBool());
    openPage("background");
    auto *noFill=findItem("tableCellBackgroundNone"),*picker=findItem("tableCellBackgroundPicker");
    QVERIFY(noFill && picker && noFill->isVisible() && picker->isVisible() && noFill->isEnabled() && picker->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(noFill);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("No Fill cell background"));
    accessible=QAccessible::queryAccessibleInterface(picker);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Choose cell background color"));
    pressRenderedButton(picker);auto *backgroundPopup=window->findChild<QObject *>("tableCellBackgroundPopup");
    QVERIFY(backgroundPopup);QTRY_VERIFY(backgroundPopup->property("visible").toBool());
    auto *black=findItem("tableCellBackgroundSwatch-0");QVERIFY(black);QTRY_VERIFY(black->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(black);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Black #000000"));
    QTest::keyClick(window,Qt::Key_Right);QTest::keyClick(window,Qt::Key_Down);
    auto *gold=findItem("tableCellBackgroundSwatch-13");QVERIFY(gold);QTRY_VERIFY(gold->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(gold);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Gold #ffbf00"));
    checkLabels(window->contentItem());capture("classic-table-cell-background-palette");
    n=backgrounds.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),n+1,10000);
    QCOMPARE(backgrounds.last()[2].toString(),QString("#ffbf00"));QVERIFY(backgrounds.last()[3].toBool() && backgrounds.last()[4].toString().isEmpty());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-cell-background-gold");
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellBackgroundAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(dialog->property("visible").toBool());
    openPage("background");
    noFill=findItem("tableCellBackgroundNone");QVERIFY(noFill && noFill->isEnabled());
    noFill->forceActiveFocus();QTRY_VERIFY(noFill->hasActiveFocus());n=backgrounds.size();QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),n+1,10000);
    QCOMPARE(backgrounds.last()[2].toString(),QString("none"));QVERIFY(backgrounds.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());capture("classic-table-cell-background-no-fill-keyboard");
    configure(1,2,true,true,"zh");window->resize(390,760);QTest::qWait(20);
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellVerticalAlignmentAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(dialog->property("y").toDouble()>=0);
    QVERIFY(dialog->property("y").toDouble()+dialog->property("height").toDouble()<=window->height());
    const auto insideWindow=[&](QQuickItem *item) {
      const auto top=item->mapToScene(QPointF(0,0));
      const auto bottom=item->mapToScene(QPointF(item->width(),item->height()));
      return top.x()>=0 && top.y()>=0 && bottom.x()<=window->width() && bottom.y()<=window->height();
    };
    QVERIFY(!window->grabWindow().isNull());
    openPage("textFlow");
    for(const auto &name:{"tableCellVerticalAlignment-top","tableCellVerticalAlignment-center",
                          "tableCellVerticalAlignment-bottom","tablePropertiesCancel",
                          "tableCellBackgroundNone","tableCellBackgroundPicker"}) {
      if (QString::fromLatin1(name) == QStringLiteral("tableCellBackgroundNone"))
        openPage("background");
      auto *item=findItem(name);QVERIFY2(item,name);QVERIFY2(item->isVisible(),name);QVERIFY2(item->isEnabled(),name);
      item->ensurePolished();QTRY_VERIFY_WITH_TIMEOUT(insideWindow(item),1000);
      const auto top=item->mapToScene(QPointF(0,0));
      const auto bottom=item->mapToScene(QPointF(item->width(),item->height()));
      const auto geometry=QString("%1 top=(%2,%3) bottom=(%4,%5) window=(%6,%7)")
          .arg(name).arg(top.x()).arg(top.y()).arg(bottom.x()).arg(bottom.y())
          .arg(window->width()).arg(window->height());
      QVERIFY2(insideWindow(item),qPrintable(geometry));
    }
    checkLabels(window->contentItem());capture("classic-table-properties-phone-touch");
    pressRenderedButton(findItem("tablePropertiesCancel"));
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QMetaObject::invokeMethod(session,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(action->id));
    configure(1,2,true,true,"zh");window->resize(390,760);QTest::qWait(20);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible());QVERIFY(!entry->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible && accessible->state().disabled);checkLabels(window->contentItem());
    capture("classic-table-properties-readonly");QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void classicTableSelectionWorkflow_data() {
    QTest::addColumn<int>("activation");
    QTest::newRow("mouse") << 0;
    QTest::newRow("return") << 1;
    QTest::newRow("space") << 2;
    QTest::newRow("palette") << 3;
  }
  void classicTableSelectionWorkflow() {
    QFETCH(int,activation);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI select table "+QString::fromLatin1(QTest::currentDataTag());
    const auto source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),
        selected(session,&lm::DocumentSession::tableSelectionFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("table-selection-failure-"+QString::fromLatin1(QTest::currentDataTag()));
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get("writer.tableSelectTable");QVERIFY(action && action->arguments.isEmpty() && !action->checkable);
    QVERIFY(!action->enabled && !commands->trigger(action->id) && !session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *dialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableSelectionAvailable(),10000);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
      QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableSelectMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    openMenu();QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSelectTable")) && entry->isVisible() && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    for(const auto &id:{"writer.tableSelectCell","writer.tableSelectRow","writer.tableSelectColumn"}) {
      auto *selectionAction=commands->get(id);QVERIFY(selectionAction && selectionAction->enabled);
      auto *selectionEntry=findItem("classic-menu-entry-"+QString::fromLatin1(id));
      QVERIFY(selectionEntry && selectionEntry->isEnabled());
      auto *selectionAccessible=QAccessible::queryAccessibleInterface(selectionEntry);QVERIFY(selectionAccessible);
      QCOMPARE(selectionAccessible->text(QAccessible::Name),selectionAction->label);
      QVERIFY(!selectionAccessible->state().disabled && !selectionAccessible->state().checkable);
    }
    checkLabels(window->contentItem());capture("classic-table-select-menu-"+QString::fromLatin1(QTest::currentDataTag()));
    n=selected.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",3);list->forceActiveFocus();
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.tableSelectTable"));
      QTest::keyClick(window,Qt::Key_Return);
    }
    else if(activation==2) {entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() && menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
      auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-writer.tableSelectTable") && findItem("palette-writer.tableSelectTable")->isVisible() && findItem("palette-writer.tableSelectTable")->isEnabled());
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool() && selected.last()[3].toString().isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());
    // The native selection result and the command-state callback are distinct
    // asynchronous events. Preserve the same strict final state without
    // requiring them to arrive in one event-loop turn.
    QTRY_VERIFY(!action->enabled);
    capture("classic-table-select-applied-"+QString::fromLatin1(QTest::currentDataTag()));
    QCOMPARE(bytes(source),original);
    if(activation==0) {
      const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
      readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
      QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));QTRY_VERIFY(action->enabled);
      openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSelectTable")) && entry->isEnabled());n=selected.size();pressRenderedButton(entry);
      QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);
      capture("classic-table-select-readonly");
    }
  }
  void classicPartialTableSelectionWorkflow_data() {
    QTest::addColumn<QString>("id");QTest::addColumn<int>("activation");QTest::addColumn<int>("menuIndex");
    QTest::newRow("cell-mouse") << QString("writer.tableSelectCell") << 0 << 0;
    QTest::newRow("row-return") << QString("writer.tableSelectRow") << 1 << 1;
    QTest::newRow("column-space") << QString("writer.tableSelectColumn") << 2 << 2;
  }
  void classicPartialTableSelectionWorkflow() {
    QFETCH(QString,id);QFETCH(int,activation);QFETCH(int,menuIndex);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI partial table select "+QString::fromLatin1(QTest::currentDataTag());
    const auto source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),
        selected(session,&lm::DocumentSession::tableSelectionFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("partial-table-selection-failure-"+QString::fromLatin1(QTest::currentDataTag()));
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") &&
                session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *dialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    auto *action=commands->get(id);QTRY_VERIFY(action && action->enabled && session->tableSelectionAvailable());
    const auto openMenu=[&]() {
      pressRenderedButton(findItem("classic-menu-6"));QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableSelectMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    openMenu();QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled);
    capture("classic-partial-table-select-menu-"+QString::fromLatin1(QTest::currentDataTag()));
    n=selected.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",menuIndex);list->forceActiveFocus();
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    } else {entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool());
    // The typed selection result and the command-state callback are separate
    // native events.  Keep the strict final state without requiring both to
    // arrive in the same event-loop turn.
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(!session->dirty() && !action->enabled);
    capture("classic-partial-table-select-applied-"+QString::fromLatin1(QTest::currentDataTag()));
    if(activation==0) {
      const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
      readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
      QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
      session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));QTRY_VERIFY(action->enabled);
      openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isEnabled());n=selected.size();pressRenderedButton(entry);
      QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool() && !session->dirty());
      capture("classic-partial-table-select-readonly");
    }
  }
  void classicTextToTableWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("blank validation.odt");
    const auto prefix = temporary.path() + "/UI text to table";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    const auto selectedText =
        QString::fromUtf8("A1 中文\tB1 value\nA2 first\tB2 结束");
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy selections(session, &lm::DocumentSession::selectionReady);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy prepared(session,
                        &lm::DocumentSession::textToTablePrepared);
    QSignalSpy converted(session,
                         &lm::DocumentSession::textToTableFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("text-to-table-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("textToTableDialog"))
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
    QGuiApplication::clipboard()->setText(selectedText);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    session->requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), 1, 10000);
    QCOMPARE(selections.last()[0].toString(), selectedText);

    auto *action = commands->get("writer.textToTable");
    QVERIFY(action && action->uno == ".uno:ConvertTextToTable" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable() &&
                                 action->enabled,
                             10000);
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
    const auto openConvertMenu = [&](QQuickItem *&entry) {
      entry = nullptr;
      if (auto *top = findItem("classic-menu-6"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *table = nullptr;
        QTRY_VERIFY((table = findItem("classic-menu-entry-.uno:TableMenu")) &&
                    table->isVisible());
        pressRenderedButton(table);
      }
      auto *submenu =
          findCurrentEntry("classic-menu-entry-.uno:TableConvertMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      list = findItem("classicMenuEntries");
      QVERIFY(list);
      QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), 2, 1000);
      list->setProperty("currentIndex", 0);
      QPointer<QQuickItem> typedEntry;
      QTRY_VERIFY_WITH_TIMEOUT(
          (typedEntry = list->property("currentItem").value<QQuickItem *>()) &&
              typedEntry->objectName() ==
                  "classic-menu-entry-writer.textToTable",
          1000);
      QVERIFY(typedEntry->isVisible());
      entry = typedEntry.data();
    };

    QQuickItem *entry = nullptr;
    openConvertMenu(entry);
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Text to Table..."));
    capture("classic-text-to-table-menu");
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[3].toBool(),
             qPrintable(prepared.last()[4].toString()));
    QCOMPARE(prepared.last()[0].toULongLong(), session->documentEpoch());
    QCOMPARE(prepared.last()[1].toULongLong(),
             session->textContextGeneration());
    QVERIFY(prepared.last()[2].toULongLong() > 0);
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.textToTable"));
    auto *dialog = window->findChild<QObject *>("textToTableDialog");
    auto *tabs = findItem("textToTableTabs");
    auto *fixedOptions = findItem("textToTableFixedOptions");
    auto *accept = findItem("textToTableAccept");
    auto *cancel = findItem("textToTableCancel");
    QVERIFY(dialog && tabs && fixedOptions && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(window->property("tableConversionOpen").toBool());
    QVERIFY(tabs->isEnabled() && tabs->property("checked").toBool() &&
            accept->isEnabled());
    QTRY_VERIFY(tabs->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(tabs);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Tabs"));
    QVERIFY(accessible->text(QAccessible::Description).contains("table cells"));
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Convert text to table"));
    QCOMPARE(fixedOptions->property("text").toString(),
             QString("Tabs separate the selected text into table cells."));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("文本转换为表格"));
    QTRY_COMPARE(tabs->property("text").toString(),
                 QString::fromUtf8("制表符"));
    QTRY_COMPARE(accept->property("text").toString(),
                 QString::fromUtf8("转换"));
    QCOMPARE(QAccessible::queryAccessibleInterface(accept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("文本转换为表格"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString("Convert Text to Table"));
    capture("classic-text-to-table-dialog-cancel");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // A current operational preparation rejection is visible through the
    // application error notice without opening the conversion dialog. The
    // notice remains available even when a helper failure makes the session
    // not-ready; successful matching preparation is still the only dialog
    // opening path.
    QVERIFY(!session->prepareTextToTable(session->documentEpoch() + 1,
                                         session->textContextGeneration()));
    auto *notice = findItem("documentErrorNotice");
    QVERIFY(notice);
    QTRY_VERIFY(notice->isVisible());
    QCOMPARE(notice->property("text").toString(),
             session->textToTableError());
    QCOMPARE(notice->property("severity").toString(), QString("error"));
    QVERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    // A prepared ticket belongs to the exact native text selection. Moving
    // the caret closes the rendered dialog, clears the ticket, restores
    // document focus and never dispatches a conversion or edit intent.
    openConvertMenu(entry);
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto invalidationPrepareCount = prepared.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), invalidationPrepareCount + 1,
                              10000);
    QVERIFY2(prepared.last()[3].toBool(),
             qPrintable(prepared.last()[4].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto generation = session->textContextGeneration();
    QVERIFY(dialog->property("requestSelectionTicket").toULongLong() > 0);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1026); // com.sun.star.awt.Key.LEFT
    session->key(LOK_KEYEVENT_KEYUP, 0, 1026);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextGeneration() != generation,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), invalidationPrepareCount + 2,
                              10000);
    QVERIFY(!prepared.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(dialog->property("requestSelectionTicket").toULongLong(), 0ULL);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // Reopen the clean controlled fixture after the invalidation check, then
    // restore the exact native selection. This gives the capture handshake a
    // fresh context instead of racing the callback burst caused by collapsing
    // and immediately re-expanding the same selection.
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    const auto restoredSelectionCount = selections.size();
    session->requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), restoredSelectionCount + 1,
                              10000);
    QCOMPARE(selections.last()[0].toString(), selectedText);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable() && action->enabled,
                             10000);
    // Reopen through keyboard traversal and submit the prepared ticket. The
    // dialog exposes no unverified separators or format options.
    openConvertMenu(entry);
    QVERIFY(entry && entry->isEnabled());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto finalPrepareCount = prepared.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), finalPrepareCount + 1, 10000);
    QVERIFY2(prepared.last()[3].toBool(),
             qPrintable(prepared.last()[4].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(tabs->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    capture("classic-text-to-table-dialog");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), 1, 15000);
    QVERIFY2(converted.last()[3].toBool(),
             qPrintable(converted.last()[4].toString()));
    QCOMPARE(converted.last()[0].toULongLong(), session->documentEpoch());
    QCOMPARE(converted.last()[1].toULongLong(),
             prepared.last()[1].toULongLong());
    QCOMPARE(converted.last()[2].toULongLong(),
             prepared.last()[2].toULongLong());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!session->textToTablePending());
    QTRY_VERIFY(!action->enabled);
    capture("classic-text-to-table-applied");

    const auto readonly = prefix + " readonly.odt";
    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(!session->textToTableAvailable() && !action->enabled);
    openConvertMenu(entry);
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-text-to-table-readonly");
    QCOMPARE(bytes(source), original);
  }
  void classicTableToTextWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = temporary.path() + "/UI table to text";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy converted(session,
                         &lm::DocumentSession::tableToTextFinished);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == uno)
          return true;
      return false;
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-to-text-ui-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("tableToTextDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->tableInsertionAvailable(),
                             20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    // The key event and LOK's A11y paragraph callback are asynchronous.  Do
    // not open the typed dialog against the previous cursor snapshot: wait
    // for the exact controlled fixture paragraph and collapsed end caret.
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QString::fromUtf8("Beta 字体测试。"), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->cursorPosition(),
                              session->surroundingText().size(), 10000);
    pressRenderedButton(findItem("tool-writer.insertTable"));
    auto *insertDialog =
        window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(insertDialog);
    QTRY_VERIFY(insertDialog->property("visible").toBool());
    auto from = results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));
    QTRY_VERIFY(receipt(".uno:InsertTable", from));
    QTRY_VERIFY(document->hasActiveFocus());
    for (const auto &value : {QStringLiteral("A1 中文"),
                              QStringLiteral("B1 value"),
                              QStringLiteral("A2 value"),
                              QStringLiteral("B2 结束")}) {
      QGuiApplication::clipboard()->setText(value);
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(session->surroundingText(), value);
      if (value != QStringLiteral("B2 结束"))
        QTest::keyClick(window, Qt::Key_Tab);
    }
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));

    auto *action = commands->get("writer.tableToText");
    QVERIFY(action && action->uno == ".uno:ConvertTableToText" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableToTextAvailable() &&
                                 action->enabled,
                             10000);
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
    const auto openConvertMenu = [&](QQuickItem *&entry) {
      entry = nullptr;
      if (auto *top = findItem("classic-menu-6"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *table = nullptr;
        QTRY_VERIFY((table = findItem("classic-menu-entry-.uno:TableMenu")) &&
                    table->isVisible());
        pressRenderedButton(table);
      }
      auto *submenu =
          findCurrentEntry("classic-menu-entry-.uno:TableConvertMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      list = findItem("classicMenuEntries");
      QVERIFY(list);
      QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), 2, 1000);
      list->setProperty("currentIndex", 0);
      QPointer<QQuickItem> textToTableEntry;
      QTRY_VERIFY_WITH_TIMEOUT(
          (textToTableEntry =
               list->property("currentItem").value<QQuickItem *>()) &&
              textToTableEntry->objectName() ==
                  "classic-menu-entry-writer.textToTable",
          1000);
      // Text to Table is a real typed command now, but remains correctly
      // disabled while the current native context is already a table cell.
      QVERIFY(textToTableEntry->isVisible() &&
              !textToTableEntry->isEnabled());
      list->setProperty("currentIndex", 1);
      QPointer<QQuickItem> typedEntry;
      QTRY_VERIFY_WITH_TIMEOUT(
          (typedEntry =
               list->property("currentItem").value<QQuickItem *>()) &&
              typedEntry->objectName() ==
                  "classic-menu-entry-writer.tableToText",
          1000);
      QVERIFY(typedEntry->isVisible());
      entry = typedEntry.data();
    };

    QQuickItem *entry = nullptr;
    openConvertMenu(entry);
    QVERIFY(entry);
    auto *chrome = findItem("classicChrome");
    auto *dialog = window->findChild<QObject *>("tableToTextDialog");
    QVERIFY(chrome && dialog);
    // Classic popup actions run after the menu closes.  The action must keep
    // the epoch in which the user chose it instead of opening a dialog for a
    // replacement document that happened to load before Qt.callLater().
    const auto staleTriggerCount = triggered.size();
    const auto staleEpoch = session->documentEpoch();
    QVariantMap staleItem{{"registryId", action->id}, {"uno", action->uno}};
    QVERIFY(QMetaObject::invokeMethod(
        chrome, "activate", Q_ARG(QVariant, QVariant(staleItem))));
    session->open(QUrl::fromLocalFile(baseline), true);
    QVERIFY(session->documentEpoch() != staleEpoch);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), staleTriggerCount);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY_WITH_TIMEOUT(session->tableToTextAvailable() &&
                                 action->enabled,
                             10000);

    openConvertMenu(entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Table to Text..."));
    capture("classic-table-to-text-menu");
    auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.tableToText"));
    auto *tabs = findItem("tableToTextTabs");
    auto *accept = findItem("tableToTextAccept");
    auto *cancel = findItem("tableToTextCancel");
    QVERIFY(tabs && accept && cancel && tabs->isEnabled() &&
            tabs->property("checked").toBool() && accept->isEnabled());
    QTRY_VERIFY(tabs->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(tabs);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Tabs"));
    QVERIFY(accessible->text(QAccessible::Description).contains("one tab"));
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Convert table to text"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("表格转换为文本"));
    QTRY_COMPARE(tabs->property("text").toString(),
                 QString::fromUtf8("制表符"));
    QTRY_COMPARE(accept->property("text").toString(),
                 QString::fromUtf8("转换"));
    QCOMPARE(QAccessible::queryAccessibleInterface(accept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("表格转换为文本"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString("Convert Table to Text"));
    capture("classic-table-to-text-dialog-cancel");
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // A dialog owns the exact table context in which it was opened. A native
    // cursor move invalidates it without dispatching the conversion.
    openConvertMenu(entry);
    QVERIFY(entry);
    pressRenderedButton(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto generation = session->tableContextGeneration();
    // Drive a genuine navigation key into the native document.  Raw GoLeft
    // is intentionally an unclassified generic command and would reserve an
    // edit intent, obscuring the read-only context-invalidation assertion.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1026); // com.sun.star.awt.Key.LEFT
    session->key(LOK_KEYEVENT_KEYUP, 0, 1026);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableContextGeneration() != generation,
                             10000);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // Keyboard traversal reaches the same official entry and application
    // dialog. Only the runtime-proven Tab separator is exposed in v1.
    // The Left key above intentionally moved from the first cell to the
    // preceding paragraph, so re-enter the table through verified navigation
    // before expecting the table-only action to become available again.
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled, 10000);
    openConvertMenu(entry);
    QVERIFY(entry);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(tabs->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    capture("classic-table-to-text-dialog");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), 1, 15000);
    QVERIFY2(converted.last()[3].toBool(),
             qPrintable(converted.last()[4].toString()));
    QCOMPARE(converted.last()[2].toString(), QString("\t"));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!session->tableToTextPending());
    QTRY_VERIFY(!action->enabled);
    capture("classic-table-to-text-applied");

    const auto readonly = prefix + " readonly.odt";
    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY(!session->tableToTextAvailable() && !action->enabled);
    openConvertMenu(entry);
    QVERIFY(entry);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-table-to-text-readonly");
    QCOMPARE(bytes(source), original);
  }
  void classicSortWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    const auto source = temporary.path() + "/UI sort source.odt";
    const auto baseline = temporary.path() + "/UI sort baseline.odt";
    const auto tableBaseline = temporary.path() + "/UI sort table.odt";
    const auto readonly = temporary.path() + "/UI sort readonly.odt";
    const QString selectedText = QStringLiteral("Zulu\nAlpha\nMike");
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy results(session, &lm::DocumentSession::commandResult),
        saved(session, &lm::DocumentSession::saved),
        prepared(session, &lm::DocumentSession::sortSelectionPrepared),
        sorted(session, &lm::DocumentSession::sortSelectionFinished),
        triggered(commands, &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("sort-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("sortDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName").toString() == name)
          return true;
      return false;
    };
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
          if (!QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                         Q_ARG(int, i), Q_ARG(int, 0)))
            return static_cast<QQuickItem *>(nullptr);
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openSortEntry = [&](bool table) -> QQuickItem * {
      pressRenderedButton(findItem(table ? "classic-menu-6" : "classic-menu-8"));
      auto *entry = findCurrentEntry(
          table ? QStringLiteral("classic-menu-entry-writer.tableSort")
                : QStringLiteral("classic-menu-entry-writer.sortSelection"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QGuiApplication::clipboard()->setText(selectedText);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->textSortAvailable(), 10000);

    auto *textAction = commands->get("writer.sortSelection");
    QVERIFY(textAction && textAction->enabled &&
            textAction->uno == ".uno:SortDialog" &&
            textAction->arguments.isEmpty() && !textAction->checkable &&
            !textAction->requiresValue);
    auto *entry = openSortEntry(false);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Sort..."));
    capture("classic-sort-menu-text");
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), triggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.sortSelection"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("sortDialog");
    auto *ascending = findItem("sortAscending");
    auto *descending = findItem("sortDescending");
    auto *accept = findItem("sortAccept");
    auto *cancel = findItem("sortCancel");
    QVERIFY(dialog && ascending && descending && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(window->property("tableConversionOpen").toBool());
    QVERIFY(ascending->property("checked").toBool() &&
            !descending->property("checked").toBool() &&
            accept->isEnabled());
    QTRY_VERIFY(ascending->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(ascending);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Ascending sort order"));
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Sort selected paragraphs"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("排序"));
    QTRY_COMPARE(ascending->property("text").toString(),
                 QString::fromUtf8("升序"));
    QTRY_COMPARE(descending->property("text").toString(),
                 QString::fromUtf8("降序"));
    QCOMPARE(QAccessible::queryAccessibleInterface(accept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("排序所选段落"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(), QString("Sort"));
    capture("classic-sort-dialog-cancel-text");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(sorted.isEmpty() && !session->dirty());

    // A prepared ticket belongs to one live native selection. Changing it
    // closes the rendered dialog and does not dispatch a Sort mutation.
    entry = openSortEntry(false);
    QVERIFY(entry);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 10000);
    QVERIFY(prepared.last()[4].toBool());
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto staleGeneration = session->textContextGeneration();
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1027);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->textContextGeneration() != staleGeneration, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 3, 10000);
    QVERIFY(!prepared.last()[4].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(sorted.isEmpty() && !session->dirty());

    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->textSortAvailable(), 10000);
    entry = openSortEntry(false);
    QVERIFY(entry);
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 4, 10000);
    QVERIFY(prepared.last()[4].toBool());
    QTRY_VERIFY(dialog->property("visible").toBool());
    pressRenderedButton(descending);
    QVERIFY(descending->property("checked").toBool());
    capture("classic-sort-dialog-text");
    pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(sorted.size(), 1, 20000);
    QVERIFY2(sorted.last()[5].toBool(),
             qPrintable(sorted.last()[6].toString()));
    QVERIFY(sorted.last()[4].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-sort-applied-text");

    // Reuse the clean source to establish a real table and verify the original
    // Table > Sort entry plus keyboard activation/focus/Accessible boundary.
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable(), 10000);
    QSignalSpy conversionPrepared(
        session, &lm::DocumentSession::textToTablePrepared);
    QSignalSpy converted(session,
                         &lm::DocumentSession::textToTableFinished);
    const auto conversionEpoch = session->documentEpoch();
    const auto conversionGeneration = session->textContextGeneration();
    QVERIFY(session->prepareTextToTable(conversionEpoch,
                                        conversionGeneration));
    QTRY_COMPARE_WITH_TIMEOUT(conversionPrepared.size(), 1, 10000);
    QVERIFY(conversionPrepared.last()[3].toBool());
    QVERIFY(session->convertTextToTable(
        conversionEpoch, conversionGeneration,
        conversionPrepared.last()[2].toULongLong()));
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), 1, 15000);
    QVERIFY2(converted.last()[3].toBool(),
             qPrintable(converted.last()[4].toString()));
    session->save(QUrl::fromLocalFile(tableBaseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(tableBaseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    // ready() precedes the native accessibility/table-context callbacks.  The
    // SelectTable receipt is meaningful only after that real context gate is
    // available; do not race the command against document-open settling.
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSelectionAvailable(), 10000);
    const auto commandFrom = results.size();
    session->command(".uno:SelectTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectTable", commandFrom), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSortAvailable(), 10000);
    auto *tableAction = commands->get("writer.tableSort");
    QVERIFY(tableAction && tableAction->enabled &&
            tableAction->uno == ".uno:TableSort");
    entry = openSortEntry(true);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Sort..."));
    capture("classic-sort-menu-table");
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 5, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QCOMPARE(prepared.last()[3].toString(), QString("table"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(ascending->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(accept);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Sort selected table rows"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(descending->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(cancel->hasActiveFocus());
    capture("classic-sort-dialog-cancel-table");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(!textAction->enabled && !session->textSortAvailable());
    entry = openSortEntry(false);
    QVERIFY(entry);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-sort-readonly");
    QCOMPARE(bytes(source), original);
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
  app.setApplicationName("ClassicTableUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicTableUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicTableUiTests.moc"
