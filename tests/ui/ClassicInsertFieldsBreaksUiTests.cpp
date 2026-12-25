// Classic UI notes, fields, content controls, special characters, formula & break workflows.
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
#include <QWheelEvent>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>

QString designLabSourceCommit(); // Implemented by the build-generated unit.

class ClassicInsertFieldsBreaksUiTests : public QObject {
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
  void classicNoteWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::addColumn<QString>("commandId"); QTest::addColumn<QString>("uno");
    QTest::addColumn<QString>("label"); QTest::addColumn<QString>("body");
    QTest::addColumn<int>("menuIndex");
    QTest::newRow("footnote-toolbar-mouse") << QString("footnote-toolbar") << 0
      << QString("writer.insertFootnote") << QString(".uno:InsertFootnote")
      << QString("Footnote") << QString("n") << 0;
    QTest::newRow("footnote-insert-menu-return") << QString("footnote-menu") << 1
      << QString("writer.insertFootnote") << QString(".uno:InsertFootnote")
      << QString("Footnote") << QString("n") << 0;
    QTest::newRow("endnote-toolbar-mouse") << QString("endnote-toolbar") << 0
      << QString("writer.insertEndnote") << QString(".uno:InsertEndnote")
      << QString("Endnote") << QString("e") << 1;
    QTest::newRow("endnote-insert-menu-return") << QString("endnote-menu") << 1
      << QString("writer.insertEndnote") << QString(".uno:InsertEndnote")
      << QString("Endnote") << QString("e") << 1;
  }
  void classicNoteWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation); QFETCH(QString,commandId);
    QFETCH(QString,uno); QFETCH(QString,label); QFETCH(QString,body); QFETCH(int,menuIndex);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI note "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==uno)return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("note-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get(commandId);QVERIFY(action && !action->checkable && !action->requiresValue);
    const auto available=[&]{return uno==".uno:InsertFootnote"?session->footnoteAvailable():session->endnoteAvailable();};
    QTRY_VERIFY(action->enabled && available());
    auto *button=findItem("tool-"+commandId);QVERIFY(button && button->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),label);QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    const auto openNotes=[&]{
      openInsert();QQuickItem *submenu=nullptr;QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:InsertFootnotesMenu")) && submenu->isVisible());
      auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto item=scriptVariant(submenu->property("modelData"));
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    };
    const auto count=results.size(),triggerCount=triggered.size();
    if(activation==0){
      auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
      for(int i=0;i<40 && (button->mapToScene(QPointF()).x()<0 || button->mapToScene(QPointF(button->width(),0)).x()>window->width());++i){
        const auto scene=bar->mapToScene(QPointF(bar->width()/2,bar->height()/2));
        const int direction=button->mapToScene(QPointF()).x()<0?120:-120;
        QWheelEvent wheel(scene,window->mapToGlobal(scene.toPoint()),QPoint(),QPoint(direction,0),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QGuiApplication::sendEvent(window,&wheel);QTRY_VERIFY(!bar->property("moving").toBool());
      }
      QVERIFY(button->mapToScene(QPointF()).x()>=0 && button->mapToScene(QPointF(button->width(),0)).x()<=window->width());
      capture("classic-note-control-"+mode);pressRenderedButton(button);
    }else{
      openNotes();QQuickItem *list=nullptr;QTRY_VERIFY((list=findItem("classicMenuEntries")) && list->isVisible());list->forceActiveFocus();list->setProperty("currentIndex",menuIndex);
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-")+commandId);
      auto *entry=list->property("currentItem").value<QQuickItem *>();auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      capture("classic-note-control-"+mode);QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),commandId);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->paste(body);QTRY_COMPARE(session->surroundingText(),body);
    QTRY_COMPARE(session->pendingTileCount(),0);capture("classic-note-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if(activation==1){
      // QML popup dispatch captures the originating document epoch.
      document->forceActiveFocus();openNotes();auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));
      session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      QTest::qWait(50);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);
    }
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
    openNotes();QQuickItem *list=nullptr;QTRY_VERIFY((list=findItem("classicMenuEntries")) && list->isVisible());list->setProperty("currentIndex",menuIndex);
    QQuickItem *entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()==QString("classic-menu-entry-")+commandId && entry->isVisible());
    QVERIFY(!entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-note-readonly-"+mode);QCOMPARE(bytes(source),original);
  }
  void classicPlainTextContentControlWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() +
                        "/UI plain content control source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("plain-content-control-failure");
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
    auto *action = commands->get("writer.insertPlainTextContentControl");
    QVERIFY(action && action->uno == ".uno:InsertPlainTextContentControl");
    QTRY_VERIFY(!action->enabled &&
                !session->plainTextContentControlAvailable());
    for (int i = 0; i < 5; ++i)
      QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    QTRY_VERIFY(session->textSelectionValid() &&
                session->plainTextContentControlAvailable() &&
                action->enabled);

    const auto openEntry = [&](QQuickItem **result) {
      *result = nullptr;
      pressRenderedButton(findItem("classic-menu-7"));
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(menuList);
      menuList->setProperty("currentIndex", 33);
      menuList->forceActiveFocus();
      QQuickItem *submenu = nullptr;
      QTRY_VERIFY((submenu =
                       menuList->property("currentItem").value<QQuickItem *>()) &&
                  submenu->objectName() ==
                      "classic-menu-entry-.uno:ContentControlsMenu" &&
                  submenu->isVisible());
      auto *chrome = findItem("classicChrome");
      QVERIFY(chrome);
      const auto item = scriptVariant(submenu->property("modelData"));
      QVERIFY(QMetaObject::invokeMethod(chrome, "activate",
                                        Q_ARG(QVariant, item)));
      menuList->setProperty("currentIndex", 1);
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry =
                       menuList->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-writer.insertPlainTextContentControl" &&
                  entry->isVisible());
      *result = entry;
    };
    QSignalSpy finished(
        session,
        &lm::DocumentSession::plainTextContentControlFinished);
    QQuickItem *entry = nullptr;
    openEntry(&entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Plain Text Content Control"));
    QVERIFY(!accessible->state().disabled &&
            !accessible->state().checkable);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 1);
    list->forceActiveFocus();
    QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>(), entry);
    capture("classic-plain-content-control-keyboard");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[2].toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
    QTRY_VERIFY(session->plainTextContentControlAvailable());
    openEntry(&entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    capture("classic-plain-content-control-mouse");
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(finished.last()[2].toBool());
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicPageNumberFieldWorkflow() {
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI page number field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertPageNumberField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("page-number-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertPageNumberField");
    QVERIFY(action && action->uno==".uno:InsertPageNumberField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->pageNumberFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto pageEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertPageNumberField");
    };
    capture("classic-page-number-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;pageEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Page Number Field"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertPageNumberField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));const auto fieldText=appliedParagraph.mid(baselineCursor,insertedLength);QVERIFY(!fieldText.isEmpty());for(const auto ch:fieldText)QVERIFY(ch.isDigit());QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-page-number-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);
    fieldAccessible=QAccessible::queryAccessibleInterface(fieldMenu);QVERIFY(fieldAccessible && !fieldAccessible->state().disabled);
    insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    pageEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-page-number-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    // Deferred popup dispatch belongs to the document epoch that opened it.
    document->forceActiveFocus();pressRenderedButton(fieldTool);pageEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->pageNumberFieldAvailable());
    pressRenderedButton(fieldTool);pageEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-page-number-field-readonly");
  }
  void classicPageCountFieldWorkflow() {
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI page count field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertPageCountField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("page-count-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertPageCountField");
    QVERIFY(action && action->uno==".uno:InsertPageCountField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->pageCountFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto pageEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",1);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertPageCountField");
    };
    capture("classic-page-count-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;pageEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Page Count"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertPageCountField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));const auto fieldText=appliedParagraph.mid(baselineCursor,insertedLength);QVERIFY(!fieldText.isEmpty());for(const auto ch:fieldText)QVERIFY(ch.isDigit());QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-page-count-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);
    fieldAccessible=QAccessible::queryAccessibleInterface(fieldMenu);QVERIFY(fieldAccessible && !fieldAccessible->state().disabled);
    insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    pageEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-page-count-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    // Deferred popup dispatch belongs to the document epoch that opened it.
    document->forceActiveFocus();pressRenderedButton(fieldTool);pageEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->pageCountFieldAvailable());
    pressRenderedButton(fieldTool);pageEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-page-count-field-readonly");
  }
  void classicFixedDateFieldWorkflow() {
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI fixed date field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertDateField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("fixed-date-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertFixedDateField");
    QVERIFY(action && action->uno==".uno:InsertDateField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->fixedDateFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto pageEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",3);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertFixedDateField");
    };
    capture("classic-fixed-date-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;pageEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Date (fixed)"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertFixedDateField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));const auto fieldText=appliedParagraph.mid(baselineCursor,insertedLength);QVERIFY(!fieldText.isEmpty());QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-fixed-date-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);
    fieldAccessible=QAccessible::queryAccessibleInterface(fieldMenu);QVERIFY(fieldAccessible && !fieldAccessible->state().disabled);
    insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    pageEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-fixed-date-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    // Deferred popup dispatch belongs to the document epoch that opened it.
    document->forceActiveFocus();pressRenderedButton(fieldTool);pageEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->fixedDateFieldAvailable());
    pressRenderedButton(fieldTool);pageEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-fixed-date-field-readonly");
  }
  void classicTitleFieldWorkflow() {
    configure(0,1,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI title field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    const QString expectedTitle=QStringLiteral("LibreOffice Modern Field Title 中文");
    QProcess fixtureMaker;fixtureMaker.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/make_title_field_fixture.py"),fixture,source,expectedTitle});
    QVERIFY(fixtureMaker.waitForFinished(10000));
    QVERIFY2(fixtureMaker.exitStatus()==QProcess::NormalExit && fixtureMaker.exitCode()==0,
             fixtureMaker.readAllStandardError().constData());
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertTitleField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("title-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertTitleField");
    QVERIFY(action && action->uno==".uno:InsertTitleField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->titleFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto titleEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",7);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertTitleField");
    };
    capture("classic-title-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;titleEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Title"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertTitleField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());
    const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();
    QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor,insertedLength),expectedTitle);
    QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-title-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    titleEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-title-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    document->forceActiveFocus();pressRenderedButton(fieldTool);titleEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->titleFieldAvailable());
    pressRenderedButton(fieldTool);titleEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-title-field-readonly");
  }
  void classicFieldUpdateWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<int>("activation");
    QTest::newRow("update-fields-menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("update-fields-menu-keyboard")
        << QString("menu-keyboard") << 1;
    QTest::newRow("update-fields-f9") << QString("shortcut") << 2;
  }
  void classicFieldUpdateWorkflow() {
    QFETCH(QString, mode);
    QFETCH(int, activation);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("field update validation.odt");
    const auto source = temporary.path() + "/UI fields " + mode + ".odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("field-update-failure-" + mode);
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
    QVERIFY(!session->dirty());

    auto *action = commands->get("writer.updateFields");
    QTRY_VERIFY(action && action->uno == ".uno:UpdateFields" &&
                action->shortcut == "F9" && action->enabled &&
                session->fieldsUpdateAvailable());
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(session,
                        &lm::DocumentSession::fieldsUpdateFinished);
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
                       "classic-menu-entry-writer.updateFields")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    if (activation != 2) {
      openUpdateMenu(entry);
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), QString("Fields"));
      capture("classic-field-update-" + mode);
      if (activation == 1) {
        auto *list = findItem("classicMenuEntries");
        QVERIFY(list);
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(entry);
      }
    } else {
      capture("classic-field-update-shortcut");
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_F9);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[1].toBool(),
             qPrintable(finished.last()[2].toString()));
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.updateFields"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    if (activation == 0) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                                .dir().filePath("readonly field update.odt");
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_VERIFY(!action->enabled && !session->fieldsUpdateAvailable());
      openUpdateMenu(entry);
      QVERIFY(!entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-field-update-readonly");
    }
  }
  void classicSelectedFieldUpdateWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("update-selected-field-menu-mouse")
        << QString("menu-mouse") << false;
    QTest::newRow("update-selected-field-menu-keyboard")
        << QString("menu-keyboard") << true;
  }
  void classicSelectedFieldUpdateWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("field update validation.odt");
    const auto source =
        temporary.path() + "/UI selected field " + mode + ".odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("selected-field-update-failure-" + mode);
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
    const auto moveToReference = [&] {
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
      QTest::keyClick(window, Qt::Key_Left);
      QTRY_VERIFY_WITH_TIMEOUT(session->currentFieldUpdateAvailable(), 10000);
    };
    moveToReference();
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    auto *action = commands->get("writer.updateSelectedField");
    QTRY_VERIFY(action && action->uno == ".uno:UpdateSelectedField" &&
                action->enabled && !action->checkable &&
                !action->requiresValue);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session, &lm::DocumentSession::currentFieldUpdateFinished);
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
                       "classic-menu-entry-writer.updateSelectedField")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    openUpdateMenu(entry);
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Update Selected Field"));
    capture("classic-selected-field-update-" + mode);
    if (keyboard) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[2].toBool() != finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.updateSelectedField"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(bytes(source), original);

    if (!keyboard) {
      // The deferred menu action is captured against this document epoch. A
      // document switch before popup-close dispatch must discard it.
      moveToReference();
      openUpdateMenu(entry);
      auto *chrome = findItem("classicChrome");
      QVERIFY(chrome);
      const auto beforeStale = triggered.size();
      const auto item = scriptVariant(entry->property("modelData"));
      QVERIFY(QMetaObject::invokeMethod(chrome, "activate",
                                        Q_ARG(QVariant, item)));
      const auto alternate =
          QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
              .dir().filePath("mixed script formatting.odt");
      session->open(QUrl::fromLocalFile(alternate));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      QTest::qWait(50);
      QCOMPARE(triggered.size(), beforeStale);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(source), original);

      const auto readonly =
          QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
              .dir().filePath("readonly field update.odt");
      const auto readonlyBytes = bytes(readonly);
      QVERIFY(!readonlyBytes.isEmpty());
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
      QTest::keyClick(window, Qt::Key_Left);
      QTRY_VERIFY(!action->enabled &&
                  !session->currentFieldUpdateAvailable());
      openUpdateMenu(entry);
      QVERIFY(!entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      const auto beforeReadonly = triggered.size();
      pressRenderedButton(entry);
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QCOMPARE(triggered.size(), beforeReadonly);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-selected-field-update-readonly");
    }
  }
  void classicSpecialCharacterWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1;
  }
  void classicSpecialCharacterWorkflow() {
    QFETCH(QString, mode);
    QFETCH(int, activation);
    configure(0, activation, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("text case validation.odt");
    const auto prefix = temporary.path() + "/UI special character " + mode;
    const auto source = prefix + " source 中文.odt";
    const auto target = prefix + " owned 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(session,
                        &lm::DocumentSession::specialCharacterFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("special-character-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("specialCharacterDialog"))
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
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(session->specialCharacterAvailable());
    auto *action = commands->get("writer.insertSpecialCharacter");
    QVERIFY(action && action->uno == ".uno:InsertSymbol" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled);
    auto *button = findItem("tool-writer.insertSpecialCharacter");
    auto *bar = findItem("classicStandardToolbar");
    QVERIFY(button && bar && button->isEnabled());
    revealStandardToolbarButton(button, bar);
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Symbol"));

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
    const auto openSpecialMenu = [&](QQuickItem *&entry) {
      openInsert();
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      entry = nullptr;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate =
            list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-writer.insertSpecialCharacter")
          entry = candidate;
      }
      QVERIFY(entry);
    };
    capture("classic-special-character-control-" + mode);
    const auto triggerCount = triggered.size();
    if (activation == 0) {
      pressRenderedButton(button);
    } else {
      QQuickItem *entry = nullptr;
      openSpecialMenu(entry);
      auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      QVERIFY(!entry->property("displayLabel").toString().isEmpty());
      QCOMPARE(entryAccessible->text(QAccessible::Name),
               entry->property("displayLabel").toString());
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    }
    auto *dialog = window->findChild<QObject *>("specialCharacterDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.insertSpecialCharacter"));
    auto *field = findItem("specialCharacterText");
    auto *font = findItem("specialCharacterFont");
    QVERIFY(field && font);
    QTRY_VERIFY(field->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(field);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Special characters"));
    auto *fontAccessible = QAccessible::queryAccessibleInterface(font);
    QVERIFY(fontAccessible);
    QCOMPARE(fontAccessible->text(QAccessible::Name),
             QString("Special-character font"));
    pressRenderedButton(findItem("specialCharacterQuick-0"));
    pressRenderedButton(findItem("specialCharacterQuick-1"));
    QTRY_COMPARE(field->property("text").toString(), QString("Ω✓"));
    QTRY_VERIFY(field->hasActiveFocus());
    capture("classic-special-character-dialog-" + mode);
    const auto resultCount = finished.size();
    if (activation == 0)
      pressRenderedButton(findItem("specialCharacterAccept"));
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), resultCount + 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    const QString expected = "MiΩ✓XeD 中文 LinkText SUF";
    QTRY_COMPARE(session->surroundingText(), expected);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-special-character-applied-" + mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(), QString("MiXeD 中文 LinkText SUF"));
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(session->surroundingText(), expected);
    auto count = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(session->surroundingText(), expected);
    QVERIFY(!session->dirty());

    // A dialog is tied to the document epoch and native text generation.
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->specialCharacterAvailable() && action->enabled);
    QVERIFY(commands->trigger("writer.insertSpecialCharacter"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(!session->dirty());

    if (activation == 0) {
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
      QTRY_VERIFY(!action->enabled && !button->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible && accessible->state().disabled);
      QQuickItem *entry = nullptr;
      openSpecialMenu(entry);
      QVERIFY(!entry->isEnabled());
      auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-special-character-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicFormulaObjectWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("object-menu-mouse") << QString("menu-mouse") << false;
    QTest::newRow("object-menu-keyboard") << QString("menu-keyboard") << true;
  }
  void classicFormulaObjectWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI formula " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy finished(session,
                        &lm::DocumentSession::formulaObjectFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("formula-object-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (session->ready()) {
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1281);
        QTest::qWait(100);
      }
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
    QTRY_VERIFY(session->formulaObjectAvailable());
    auto *action = commands->get("writer.insertFormulaObject");
    QVERIFY(action && action->uno == ".uno:InsertObjectStarMath" &&
            !action->checkable && !action->requiresValue && action->enabled);

    const auto openInsert = [&] {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem(
                         "classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
    };
    const auto findEntry = [&](const QString &name) {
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
    const auto openFormulaMenu = [&](QQuickItem *&entry) {
      openInsert();
      auto *objectMenu = findEntry("classic-menu-entry-.uno:ObjectMenu");
      QVERIFY(objectMenu && objectMenu->isVisible() &&
              objectMenu->isEnabled());
      if (keyboard) {
        auto *list = findItem("classicMenuEntries");
        QVERIFY(list);
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(objectMenu);
      }
      entry = nullptr;
      QTRY_VERIFY((entry = findItem(
                       "classic-menu-entry-writer.insertFormulaObject")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    openFormulaMenu(entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Formula Object..."));
    capture("classic-formula-object-entry-" + mode);
    const auto triggerCount = triggered.size();
    if (keyboard) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.insertFormulaObject"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-formula-object-inserted-" + mode);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1281);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QSignalSpy selection(session, &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
    QTRY_VERIFY(session->formulaObjectAvailable());

    if (!keyboard) {
      const auto readonly =
          QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
              .dir().filePath("readonly text case.odt");
      const auto readonlyBytes = bytes(readonly);
      QVERIFY(!readonlyBytes.isEmpty());
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QVERIFY(!action->enabled && !session->formulaObjectAvailable());
      openFormulaMenu(entry);
      QVERIFY(entry);
      QVERIFY(!entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-formula-object-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicLineBreakWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("shift-return") << QString("shortcut") << 2;
  }
  void classicLineBreakWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI linebreak "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("linebreak-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openLineBreakMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:BreaksMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("More Breaks"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.lineBreak"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.lineBreak");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Shift+Return"));
    QTRY_VERIFY(action->enabled&&session->lineBreakAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openLineBreakMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Manual Row Break"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-linebreak-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return,Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\n"));QCOMPARE(session->cursorPosition(),11);capture("classic-linebreak-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\n"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_line_break.py")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->lineBreakAvailable());openLineBreakMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-linebreak-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();auto *readonlyMenu=window->findChild<QObject *>("classicReferenceMenu");QVERIFY(readonlyMenu);QTRY_VERIFY(!readonlyMenu->property("visible").toBool());QTest::keyClick(window,Qt::Key_Return,Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openLineBreakMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicNonBreakingSpaceWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-shift-space") << QString("shortcut") << 2;
  }
  void classicNonBreakingSpaceWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI nonbreakingspace "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("nonbreakingspace-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openNonBreakingSpaceMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:FormattingMarkMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Formatting Mark"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.nonBreakingSpace"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.nonBreakingSpace");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+Shift+Space"));
    QTRY_VERIFY(action->enabled&&session->nonBreakingSpaceAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openNonBreakingSpaceMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert No-break Space"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-nonbreakingspace-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space,Qt::ControlModifier|Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\u00a0"));QCOMPARE(session->cursorPosition(),11);capture("classic-nonbreakingspace-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\u00a0"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_special_whitespace.py"),QStringLiteral("non-breaking-space")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->nonBreakingSpaceAvailable());openNonBreakingSpaceMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-nonbreakingspace-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space,Qt::ControlModifier|Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openNonBreakingSpaceMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicNonBreakingHyphenWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-shift-minus") << QString("shortcut") << 2;
  }
  void classicNonBreakingHyphenWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI nonbreakinghyphen "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("nonbreakinghyphen-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openNonBreakingHyphenMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:FormattingMarkMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Formatting Mark"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",1);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.nonBreakingHyphen"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.nonBreakingHyphen");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+Shift+-"));
    QTRY_VERIFY(action->enabled&&session->nonBreakingHyphenAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openNonBreakingHyphenMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Non-breaking Hyphen"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-nonbreakinghyphen-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier|Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));QCOMPARE(session->cursorPosition(),11);capture("classic-nonbreakinghyphen-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_special_whitespace.py"),QStringLiteral("non-breaking-hyphen")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->nonBreakingHyphenAvailable());openNonBreakingHyphenMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-nonbreakinghyphen-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier|Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openNonBreakingHyphenMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicSoftHyphenWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-minus") << QString("shortcut") << 2;
  }
  void classicSoftHyphenWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI softhyphen "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("softhyphen-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openSoftHyphenMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:FormattingMarkMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Formatting Mark"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",2);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.softHyphen"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.softHyphen");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+-"));
    QTRY_VERIFY(action->enabled&&session->softHyphenAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openSoftHyphenMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Soft Hyphen"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-softhyphen-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));QCOMPARE(session->cursorPosition(),11);capture("classic-softhyphen-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_special_whitespace.py"),QStringLiteral("soft-hyphen")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->softHyphenAvailable());openSoftHyphenMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-softhyphen-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openSoftHyphenMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicColumnBreakWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-shift-return") << QString("shortcut") << 2;
  }
  void classicColumnBreakWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI columnbreak "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("columnbreak-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openColumnBreakMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:BreaksMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("More Breaks"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",1);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.columnBreak"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.columnBreak");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+Shift+Return"));
    QTRY_VERIFY(action->enabled&&session->columnBreakAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openColumnBreakMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Column Break"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-columnbreak-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier|Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());capture("classic-columnbreak-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_column_break.py")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->columnBreakAvailable());openColumnBreakMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-columnbreak-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier|Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openColumnBreakMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicPageBreakWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar") << 0;
    QTest::newRow("insert-return") << QString("menu") << 1;
    QTest::newRow("ctrl-return") << QString("shortcut") << 2;
  }
  void classicPageBreakWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(activation==2?1:0,activation,activation==2,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI pagebreak "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved),triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("pagebreak-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.pageBreak");QVERIFY(action && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->cursorPosition()==10 && session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    const auto height=session->documentSize().height();QVERIFY(height>0);QStringList snapshots;
    const auto savePhase=[&](const QString &phase){
      const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);
      if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}
    };
    savePhase("baseline");QTRY_VERIFY(session->pendingTileCount()==0);capture("classic-pagebreak-initial-"+mode);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    auto *button=findItem("tool-writer.pageBreak");QVERIFY(button && button->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Page Break"));QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0){
      auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
      for(int i=0;i<32 && (button->mapToScene(QPointF()).x()<0 || button->mapToScene(QPointF(button->width(),0)).x()>window->width());++i){
        const auto scene=bar->mapToScene(QPointF(bar->width()/2,bar->height()/2));
        const int direction=button->mapToScene(QPointF()).x()<0?120:-120;
        QWheelEvent wheel(scene,window->mapToGlobal(scene.toPoint()),QPoint(),QPoint(direction,0),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QGuiApplication::sendEvent(window,&wheel);QTRY_VERIFY(!bar->property("moving").toBool());
      }
      QVERIFY(button->mapToScene(QPointF()).x()>=0 && button->mapToScene(QPointF(button->width(),0)).x()<=window->width());
      capture("classic-pagebreak-control-"+mode);pressRenderedButton(button);
    } else if(activation==1){
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.pageBreak"));
      capture("classic-pagebreak-control-"+mode);QTest::keyClick(window,Qt::Key_Return);
    } else {capture("classic-pagebreak-control-"+mode);QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5 && session->pendingTileCount()==0,10000);
    auto *view=qobject_cast<lm::ModernDocumentView *>(document);QVERIFY(view);
    QTRY_VERIFY2(view->boundingRect().contains(view->caretItemRectangle().center()), "The new-page typing cursor must actually be visible without manual scrolling");
    capture("classic-pagebreak-applied-"+mode);savePhase("applied");
    // Type immediately into the new page without repairing focus in the test.
    QTest::keyClick(window,'Z');QTRY_COMPARE(session->surroundingText(),QString("Z"));QVERIFY(session->dirty());
    QTRY_VERIFY(session->pendingTileCount()==0);capture("classic-pagebreak-typing-"+mode);
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_VERIFY(session->surroundingText().isEmpty());
    n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE_WITH_TIMEOUT(session->documentSize().height(),height,10000);savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5,10000);savePhase("redo");
    session->close();QTRY_VERIFY(!session->ready() && !action->enabled);session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5 && session->pendingTileCount()==0,10000);QVERIFY(!session->dirty());capture("classic-pagebreak-reopened-"+mode);savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_break.py"),"end",source};args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());emit session->commandState(action->uno,"enabled");QVERIFY(!action->enabled);
    configure(1,2,true,true,"zh");window->resize(390,760);openInsert();QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.pageBreak")) && entry->isVisible());
    QVERIFY(!entry->isEnabled() && QAccessible::queryAccessibleInterface(entry)->state().disabled);checkLabels(window->contentItem());
    n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);capture("classic-pagebreak-readonly-"+mode);
    if(activation==1){
      // Actual QML menu deferral must retain the document identity captured
      // at activation, rather than applying to a different document later.
      QTest::keyClick(window,Qt::Key_Escape);session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);
      configure(0,0,false,false,"en");window->resize(1440,900);openInsert();auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);
    }
  }
  void classicManualBreakDialogWorkflow_data() {
    QTest::addColumn<QString>("commandId");
    QTest::addColumn<QString>("radioName");
    QTest::addColumn<int>("activation");
    QTest::addColumn<QString>("language");
    QTest::newRow("line-mouse") << QString("writer.lineBreak")
        << QString("manualBreakLine") << 0 << QString("en");
    QTest::newRow("column-keyboard") << QString("writer.columnBreak")
        << QString("manualBreakColumn") << 1 << QString("en");
    QTest::newRow("page-default-zh") << QString("writer.pageBreak")
        << QString("manualBreakPage") << 2 << QString("zh");
  }
  void classicManualBreakDialogWorkflow() {
    QFETCH(QString,commandId);QFETCH(QString,radioName);
    QFETCH(int,activation);QFETCH(QString,language);
    const auto mode=QString::fromLatin1(QTest::currentDataTag());
    configure(0,activation,false,false,language);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI manual break "+mode;
    const auto source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),
        saved(session,&lm::DocumentSession::saved),
        triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("manual-break-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("manualBreakDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openManualBreakMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));
      auto *chrome=findItem("classicChrome"),*list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:BreaksMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_VERIFY((list=findItem("classicMenuEntries"))!=nullptr);
      int manual=-1;const auto breakItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<breakItems.size();++i)if(breakItems[i].toMap().value("uno").toString()==".uno:InsertBreak"){manual=i;break;}
      QVERIFY(manual>=0);list->setProperty("currentIndex",manual);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-.uno:InsertBreak"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get(commandId),*lineAction=commands->get("writer.lineBreak"),
        *columnAction=commands->get("writer.columnBreak"),*pageAction=commands->get("writer.pageBreak");
    QVERIFY(action&&lineAction&&columnAction&&pageAction);
    QTRY_VERIFY(lineAction->enabled&&columnAction->enabled&&pageAction->enabled);
    QQuickItem *entry=nullptr;openManualBreakMenu(entry);
    auto *entryA11y=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryA11y&&!entryA11y->state().disabled);
    QCOMPARE(entryA11y->text(QAccessible::Name),QString("Manual Break..."));
    if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}
    else pressRenderedButton(entry);
    auto *dialog=window->findChild<QObject *>("manualBreakDialog");QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(dialog->property("selectedCommandId").toString(),QString("writer.pageBreak"));
    auto *line=findItem("manualBreakLine"),*column=findItem("manualBreakColumn"),*page=findItem("manualBreakPage");
    auto *restart=findItem("manualBreakRestartLocation"),*style=findItem("manualBreakPageStyle");
    auto *number=findItem("manualBreakChangePageNumber"),*help=findItem("manualBreakHelp");
    auto *accept=findItem("manualBreakAccept"),*cancel=findItem("manualBreakCancel");
    QVERIFY(line&&column&&page&&restart&&style&&number&&help&&accept&&cancel);
    for(auto *control:{line,column,page}){auto *iface=QAccessible::queryAccessibleInterface(control);QVERIFY(iface&&!iface->state().disabled&&!iface->text(QAccessible::Name).isEmpty());}
    for(auto *control:{restart,style,number,help}){QVERIFY(!control->isEnabled());auto *iface=QAccessible::queryAccessibleInterface(control);QVERIFY(iface&&iface->state().disabled);}
    if(language=="zh"){
      QCOMPARE(line->property("text").toString(),QStringLiteral("换行符"));
      QCOMPARE(column->property("text").toString(),QStringLiteral("分栏符"));
      QCOMPARE(page->property("text").toString(),QStringLiteral("分页符"));
    }
    auto *radio=findItem(radioName);QVERIFY(radio&&radio->isEnabled());
    if(activation==0)pressRenderedButton(radio);
    else if(activation==1){radio->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    QTRY_COMPARE(dialog->property("selectedCommandId").toString(),commandId);
    QTRY_VERIFY(accept->isEnabled());
    checkLabels(dialog->property("contentItem").value<QQuickItem *>());
    capture("classic-manual-break-dialog-"+mode);
    const auto count=results.size(),triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(accept);
    else if(activation==1)QTest::keyClick(window,Qt::Key_Return);
    else{page->forceActiveFocus();QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(accept->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);
    QTRY_COMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),commandId);
    QTRY_VERIFY(!dialog->property("visible").toBool()&&document->hasActiveFocus());
    QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());capture("classic-manual-break-applied-"+mode);
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));
    if(commandId=="writer.pageBreak") {
      // The existing typed Page Break contract conservatively retains its edit
      // sentinel after Core reports clean; the dedicated page-break workflow
      // verifies the reverted geometry.  Do not turn that safety boundary into
      // a false-clean claim merely because this dialog reuses the command.
      QTRY_VERIFY(session->dirty()&&session->dirtyStateUnknown());
    } else QTRY_VERIFY(!session->dirty());
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());
    const auto saves=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saves+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());
    if(activation==1){
      QTRY_VERIFY(action->enabled);openManualBreakMenu(entry);pressRenderedButton(entry);QTRY_VERIFY(dialog->property("visible").toBool());
      const auto oldTriggers=triggered.size();session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      QTRY_VERIFY(!dialog->property("visible").toBool());QCOMPARE(triggered.size(),oldTriggers);QVERIFY(!session->dirty());
    }
    if(activation==2){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto readOnlyBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);
      openManualBreakMenu(entry);QVERIFY(!entry->isEnabled());auto *iface=QAccessible::queryAccessibleInterface(entry);QVERIFY(iface&&iface->state().disabled);
      pressRenderedButton(entry);QTest::keyClick(window,Qt::Key_Return);QVERIFY(!dialog->property("visible").toBool());QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readOnlyBytes);
      capture("classic-manual-break-readonly");
    }
    QCOMPARE(bytes(source),original);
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
  app.setApplicationName("ClassicInsertFieldsBreaksUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicInsertFieldsBreaksUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicInsertFieldsBreaksUiTests.moc"
