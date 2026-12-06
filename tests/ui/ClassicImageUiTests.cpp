// Classic UI image caption, wrap, anchor, arrange, align, insertion & replacement workflows.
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

class ClassicImageUiTests : public QObject {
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
  void classicImageCaptionWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/image caption UI source.odt";
    const auto png = temporary.path() + "/image caption UI.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(26, 115, 232));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QSignalSpy finished(session,
                        &lm::DocumentSession::imageCaptionFinished);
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
      if (QTest::currentTestFailed()) capture("image-caption-ui-failure");
      QMetaObject::invokeMethod(dialog, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 1, false, false, "en");
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText() ==
                    QStringLiteral("Beta 字体测试。") &&
                session->cursorPosition() == 10 &&
                session->imageInsertionAvailable());
    const auto from = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->imageCaptionAvailable(), 15000);
    auto *action = commands->get("writer.insertTableCaption");
    QVERIFY(action && action->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
      pressRenderedButton(top);
    else {
      pressRenderedButton(findItem("classicCollapsedMenu"));
      QQuickItem *insert = nullptr;
      QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                  insert->isVisible());
      pressRenderedButton(insert);
    }
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible() && entry->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtEnd"));
    QCoreApplication::processEvents();
    entry = findItem("classic-menu-entry-writer.insertTableCaption");
    const auto visibleEntry =
        entry->mapRectToItem(list, entry->boundingRect())
            .intersected(list->boundingRect());
    QTest::mouseClick(window, Qt::LeftButton, {},
                      list->mapToScene(visibleEntry.center()).toPoint());
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(dialog->property("target").toString(), QString("image"));
    auto *text = findItem("tableCaptionText");
    auto *accept = findItem("tableCaptionAccept");
    QVERIFY(text && accept);
    QTRY_VERIFY(text->hasActiveFocus());
    auto *textA11y = QAccessible::queryAccessibleInterface(text);
    auto *acceptA11y = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(textA11y && acceptA11y);
    QCOMPARE(textA11y->text(QAccessible::Name),
             QString("Image caption text"));
    QVERIFY(textA11y->text(QAccessible::Description).contains("below"));
    QCOMPARE(acceptA11y->text(QAccessible::Name),
             QString("Insert image caption"));
    // Runtime translation must update the open dialog and its accessible
    // strings without changing the selected Writer object or document state.
    configure(0, 1, false, false, "zh");
    QTRY_COMPARE(textA11y->text(QAccessible::Name), QString("图片题注文本"));
    QTRY_COMPARE(acceptA11y->text(QAccessible::Name),
                 QString("插入图片题注"));
    configure(0, 1, false, false, "en");
    QTRY_COMPARE(textA11y->text(QAccessible::Name),
                 QString("Image caption text"));
    QTRY_VERIFY(text->hasActiveFocus());
    QGuiApplication::clipboard()->setText("UI image caption 中文");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-image-caption-dialog");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    capture("classic-image-caption-applied");

  }
  void classicImageWrapWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<QString>("id"); QTest::addColumn<int>("activation");
    QTest::newRow("none-mouse") << QString("none") << QString("writer.imageWrapNone") << 0;
    QTest::newRow("before-return") << QString("before") << QString("writer.imageWrapBefore") << 1;
    QTest::newRow("after-space") << QString("after") << QString("writer.imageWrapAfter") << 2;
    QTest::newRow("through-palette") << QString("through") << QString("writer.imageWrapThrough") << 3;
  }
  void classicImageWrapWorkflow() {
    QFETCH(QString,mode); QFETCH(QString,id); QFETCH(int,activation);
    configure(0,0,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt"),prefix=temporary.path()+"/UI wrap "+mode;
    const auto source=prefix+" source 中文.odt",png=prefix+" image 中文.png";
    QVERIFY(QFile::copy(fixture,source));
    QImage image(240,120,QImage::Format_ARGB32); image.fill(QColor(220,32,48));
    for(int y=0;y<120;++y)for(int x=120;x<240;++x)image.setPixelColor(x,y,QColor(32,180,96));
    QVERIFY(image.save(png,"PNG"));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source); QVERIFY(!original.isEmpty());
    QSignalSpy results(session,&lm::DocumentSession::commandResult),saved(session,&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("image-wrap-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true); configure(0,0,false,false,"en"); window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->imageInsertionAvailable(),20000);
    auto *action=commands->get(id); QVERIFY(action && action->arguments.isEmpty() && !action->checkable && !action->enabled);
    QVERIFY(!commands->trigger(id)); QVERIFY(!session->dirty());
    auto *document=findItem("documentView"); QVERIFY(document); document->forceActiveFocus(); QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==10 && session->imageInsertionAvailable());
    auto n=results.size(); QVERIFY(session->insertImage(QUrl::fromLocalFile(png),session->documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic",n)); QTRY_VERIFY(action->enabled);
    const auto hasImagePixels=[&] {
      const auto frame=window->grabWindow(); if(frame.isNull())return false;
      const auto rect=document->mapRectToScene(document->boundingRect()); const auto dpr=window->devicePixelRatio();
      const auto crop=QRect(qRound(rect.x()*dpr),qRound(rect.y()*dpr),qRound(rect.width()*dpr),qRound(rect.height()*dpr)).intersected(frame.rect());
      int red=0,green=0;
      for(int y=crop.top();y<=crop.bottom();++y)for(int x=crop.left();x<=crop.right();++x){const auto c=frame.pixelColor(x,y);red+=c.red()>180 && c.green()<100 && c.blue()<100;green+=c.green()>120 && c.red()<80 && c.blue()<130;}
      return red>1000 && green>1000;
    };
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    session->save(QUrl::fromLocalFile(baseline)); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty()); QTRY_VERIFY(action->enabled); capture("classic-image-wrap-initial-"+mode);
    const auto openMenu=[&] {
      if(auto *top=findItem("classic-menu-4");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu")); QQuickItem *format=nullptr;
        QTRY_VERIFY((format=findItem("classic-menu-entry-.uno:FormatMenu")) && format->isVisible()); pressRenderedButton(format);
      }
      // Format has 33 official entries; Wrap is below the first viewport.
      // Scroll with actual list navigation before clicking rendered geometry.
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int i=0;i<29;++i)QTest::keyClick(window,Qt::Key_Down);
      QTRY_COMPARE(list->property("currentIndex").toInt(),29);
      QQuickItem *wrap=nullptr;QTRY_VERIFY((wrap=findItem("classic-menu-entry-.uno:WrapMenu")) && wrap->isVisible());
      QTRY_VERIFY(wrap->mapToItem(list,QPointF(wrap->width()/2,wrap->height()/2)).y()>0 && wrap->mapToItem(list,QPointF(wrap->width()/2,wrap->height()/2)).y()<list->height());
      pressRenderedButton(wrap);
    };
    openMenu(); QQuickItem *entry=nullptr; QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible() && entry->isEnabled());
    const auto labels=QStringList{"None","Parallel","Optimal","Before","After","Through"};
    const auto ids=QStringList{"writer.imageWrapNone","writer.imageWrapParallel","writer.imageWrapOptimal","writer.imageWrapBefore","writer.imageWrapAfter","writer.imageWrapThrough"};
    for(int i=0;i<ids.size();++i){auto *item=findItem("classic-menu-entry-"+ids[i]);QVERIFY(item && item->isEnabled());auto *a=QAccessible::queryAccessibleInterface(item);QVERIFY(a);QCOMPARE(a->text(QAccessible::Name),labels[i]);QVERIFY(!a->state().disabled && !a->state().checkable && !a->state().checked);}
    for(const auto &uno:QStringList{".uno:WrapThroughTransparencyToggle",".uno:WrapContour",".uno:ContourDialog",".uno:WrapAnchorOnly",".uno:TextWrap"}){auto *item=findItem("classic-menu-entry-"+uno);QVERIFY(item && !item->isEnabled());}
    checkLabels(window->contentItem()); capture("classic-image-wrap-menu-"+mode); n=results.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1){auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();for(int i=0;i<3;++i)QTest::keyClick(window,Qt::Key_Down);QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);QTest::keyClick(window,Qt::Key_Return);}
    else if(activation==2){entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);
      QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() &&
                  menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-"+id) && findItem("palette-"+id)->isVisible() && findItem("palette-"+id)->isEnabled());
      // "Through" also matches the disabled "Strikethrough" result. Exact
      // labels rank first so Return activates the intended enabled command.
      auto *palette=window->findChild<QObject *>("commandPalette");QVERIFY(palette);
      auto *list=palette->property("commandList").value<QQuickItem *>();QVERIFY(list);
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"palette-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,n),10000); QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    auto *notice=findItem("documentErrorNotice");QVERIFY(notice);QTRY_VERIFY(!notice->isVisible());QVERIFY(session->error().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels() && session->pendingTileCount()==0,10000); capture("classic-image-wrap-applied-"+mode);
    n=saved.size();session->save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready() && !action->enabled);session->open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels() && session->pendingTileCount()==0,10000);capture("classic-image-wrap-reopened-"+mode);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_wrap.py"),mode,fixture,png,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()){
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,png,baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/ui-wrap-"+mode+".json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=prefix+" readonly image.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(copy.waitForFinished(10000));QVERIFY(copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    emit session->commandState(action->uno,"enabled");QVERIFY(!action->enabled && !commands->trigger(id));
    configure(1,2,true,true,"zh");window->resize(390,760);openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible());
    QVERIFY(!entry->isEnabled());QVERIFY(QAccessible::queryAccessibleInterface(entry)->state().disabled);checkLabels(window->contentItem());
    n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);capture("classic-image-wrap-readonly-"+mode);
  }
  void classicImageAnchorWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<QString>("id");
    QTest::addColumn<QString>("uno"); QTest::addColumn<int>("activation");
    QTest::newRow("paragraph-mouse") << QString("paragraph")
        << QString("writer.imageAnchorParagraph")
        << QString(".uno:SetAnchorToPara") << 0;
    QTest::newRow("character-return") << QString("character")
        << QString("writer.imageAnchorCharacter")
        << QString(".uno:SetAnchorAtChar") << 1;
    QTest::newRow("as-character-space") << QString("as-character")
        << QString("writer.imageAnchorAsCharacter")
        << QString(".uno:SetAnchorToChar") << 2;
  }
  void classicImageAnchorWorkflow() {
    QFETCH(QString,mode); QFETCH(QString,id); QFETCH(QString,uno);
    QFETCH(int,activation);
    configure(0,0,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI anchor "+mode;
    const auto source=prefix+" source 中文.odt",png=prefix+" image 中文.png";
    QVERIFY(QFile::copy(fixture,source));
    QImage image(240,120,QImage::Format_ARGB32); image.fill(QColor(62,92,212));
    for(int y=20;y<100;++y)for(int x=120;x<220;++x)
      image.setPixelColor(x,y,QColor(242,174,38));
    QVERIFY(image.save(png,"PNG"));
    QSignalSpy results(session,&lm::DocumentSession::commandResult);
    QSignalSpy anchors(session,&lm::DocumentSession::imageAnchorFinished);
    QSignalSpy saved(session,&lm::DocumentSession::saved);
    QSignalSpy triggered(commands,&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==name)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("image-anchor-ui-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->imageInsertionAvailable(),20000);
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText()==QStringLiteral("Beta 字体测试。")&&
                             session->cursorPosition()==10&&
                             session->imageInsertionAvailable(),10000);
    auto n=results.size();QVERIFY(session->insertImage(QUrl::fromLocalFile(png),session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic",n),10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->imageAnchorAvailable(uno),10000);
    if(mode=="character"){
      const auto from=anchors.size();
      QVERIFY(session->imageAnchor(".uno:SetAnchorToPara",session->documentEpoch(),session->graphicSelectionGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(anchors.size(),from+1,10000);QVERIFY(anchors.last()[4].toBool());
    }
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt";
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    auto *action=commands->get(id);QVERIFY(action&&action->uno==uno&&action->enabled);
    QVERIFY(!action->checkable&&!action->checked&&!action->stateObserved);
    const auto openAnchor=[&]{
      if(auto *top=findItem("classic-menu-4");top&&top->isVisible())pressRenderedButton(top);
      else{
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *format=nullptr;
        QTRY_VERIFY((format=findItem("classic-menu-entry-.uno:FormatMenu"))&&format->isVisible());pressRenderedButton(format);
      }
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int i=0;i<28;++i)QTest::keyClick(window,Qt::Key_Down);
      QTRY_COMPARE(list->property("currentIndex").toInt(),28);
      QQuickItem *anchor=nullptr;QTRY_VERIFY((anchor=findItem("classic-menu-entry-.uno:AnchorMenu"))&&anchor->isVisible());
      QTRY_VERIFY(anchor->mapToItem(list,QPointF(anchor->width()/2,anchor->height()/2)).y()>0&&
                  anchor->mapToItem(list,QPointF(anchor->width()/2,anchor->height()/2)).y()<list->height());
      pressRenderedButton(anchor);
    };
    openAnchor();QQuickItem *entry=nullptr;
    capture("classic-image-anchor-menu-"+mode,true);
    QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id))&&entry->isVisible());
    QVERIFY2(entry->isEnabled(),qPrintable(QString("entry disabled: action=%1 available=%2 generation=%3 error=%4")
        .arg(action->enabled).arg(session->imageAnchorAvailable(uno))
        .arg(session->graphicSelectionGeneration())
        .arg(session->imageAnchorError())));
    const auto ids=QStringList{"writer.imageAnchorParagraph","writer.imageAnchorCharacter","writer.imageAnchorAsCharacter"};
    const auto labels=QStringList{"To Paragraph","To Character","As Character"};
    for(int i=0;i<ids.size();++i){
      auto *item=findItem("classic-menu-entry-"+ids[i]);QVERIFY(item&&item->isEnabled());
      auto *accessible=QAccessible::queryAccessibleInterface(item);QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name),labels[i]);
      QVERIFY(!accessible->state().disabled&&!accessible->state().checkable&&!accessible->state().checked);
    }
    auto *frame=findItem("classic-menu-entry-.uno:SetAnchorToFrame");
    QVERIFY(frame&&!frame->isEnabled());
    auto *frameAccessible=QAccessible::queryAccessibleInterface(frame);
    QVERIFY(frameAccessible&&frameAccessible->state().disabled);
    QCOMPARE(frameAccessible->text(QAccessible::Name),
             QString("To Frame — not implemented"));
    checkLabels(window->contentItem());
    const auto from=anchors.size(),triggerFrom=triggered.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Down);
      QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    }else{
      entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    }
    QTRY_COMPARE_WITH_TIMEOUT(anchors.size(),from+1,10000);QVERIFY(anchors.last()[4].toBool());
    QTRY_COMPARE(triggered.size(),triggerFrom+1);QCOMPARE(triggered.last()[0].toString(),id);
    QTRY_VERIFY(document->hasActiveFocus());QVERIFY(session->dirty()&&!session->dirtyStateUnknown());
    capture("classic-image-anchor-applied-"+mode);
    session->save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    if(mode=="paragraph"){
      const auto readonly=prefix+" readonly.odt";
      QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
      QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);
      session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
      openAnchor();
      for(const auto &commandId:ids){auto *item=findItem("classic-menu-entry-"+commandId);QVERIFY(item&&!item->isEnabled());QVERIFY(QAccessible::queryAccessibleInterface(item)->state().disabled);}
      entry=findItem("classic-menu-entry-"+id);const auto rejected=anchors.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
      QCOMPARE(anchors.size(),rejected);QVERIFY(!session->dirty());capture("classic-image-anchor-readonly");
    }
  }
  void classicImageArrangeWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto prefix = temporary.path() + "/UI image arrange";
    const auto source = prefix + " source 中文.odt";
    const auto switchDoc = prefix + " switch 中文.odt";
    const auto readonly = prefix + " readonly 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("image arrange.odt"), source));
    QVERIFY(QFile::copy(dir.filePath("image arrange.odt"), switchDoc));
    QVERIFY(QFile::copy(dir.filePath("readonly image arrange.odt"), readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto originalSource = bytes(source);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!originalSource.isEmpty() && !readonlyBytes.isEmpty());

    QSignalSpy arranged(session,
                        &lm::DocumentSession::imageArrangeFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == uno)
          return true;
      return false;
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-image-arrange-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    auto *document = qobject_cast<lm::ModernDocumentView *>(
        findItem("documentView"));
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(document && chrome && popup && cascade);

    const QStringList arrangeIds{
        QStringLiteral("writer.imageArrangeBringToFront"),
        QStringLiteral("writer.imageArrangeForwardOne"),
        QStringLiteral("writer.imageArrangeBackOne"),
        QStringLiteral("writer.imageArrangeSendToBack")};
    const QStringList arrangeLabelsEn{
        QStringLiteral("Bring to Front"), QStringLiteral("Forward One"),
        QStringLiteral("Back One"), QStringLiteral("Send to Back")};
    const QStringList arrangeLabelsZh{
        QStringLiteral("置于顶层"), QStringLiteral("上移一层"),
        QStringLiteral("下移一层"), QStringLiteral("置于底层")};

    const auto clickTwips = [&](QPoint pt) {
      const QPoint scenePt =
          document
              ->mapToScene(document->documentRectToItem(QRectF(pt, QSizeF(1, 1)))
                               .topLeft())
              .toPoint();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, scenePt);
    };
    const auto selectImageA = [&] {
      const auto prevGen = session->graphicSelectionGeneration();
      clickTwips(QPoint(2200, 3100));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->graphicSelectionGeneration() != prevGen &&
              session->imageArrangeAvailable(".uno:BringToFront"),
          10000);
    };
    const auto selectImageB = [&] {
      const auto prevGen = session->graphicSelectionGeneration();
      clickTwips(QPoint(4500, 3100));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->graphicSelectionGeneration() != prevGen &&
              session->imageArrangeAvailable(".uno:SendToBack"),
          10000);
    };
    const auto overlapOrder = [&](bool expectRedOnTop) {
      const auto frame = window->grabWindow();
      if (frame.isNull())
        return false;
      const auto rect = document->mapRectToScene(document->boundingRect());
      const auto dpr = window->devicePixelRatio();
      const auto crop =
          QRect(qRound(rect.x() * dpr), qRound(rect.y() * dpr),
                qRound(rect.width() * dpr), qRound(rect.height() * dpr))
              .intersected(frame.rect());
      int red = 0;
      int blue = 0;
      for (int y = crop.top(); y <= crop.bottom(); ++y) {
        for (int x = crop.left(); x <= crop.right(); ++x) {
          const auto c = frame.pixelColor(x, y);
          if (c.red() > 170 && c.green() < 90 && c.blue() < 90)
            ++red;
          else if (c.blue() > 170 && c.red() < 90 && c.green() < 130)
            ++blue;
        }
      }
      if (red < 200 || blue < 200)
        return false;
      return expectRedOnTop ? (red > blue * 3 / 2) : (blue > red * 3 / 2);
    };
    const auto closeMenus = [&] {
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());
      QTRY_VERIFY(!cascade->property("visible").toBool());
    };
    const auto openFormatArrange = [&] {
      if (auto *top = findItem("classic-menu-4"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *format = nullptr;
        QTRY_VERIFY((format = findItem("classic-menu-entry-.uno:FormatMenu")) &&
                    format->isVisible());
        pressRenderedButton(format);
      }
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int arrangeIdx = -1;
      for (int i = 0; i < formatItems.size(); ++i) {
        if (formatItems[i].toMap().value("uno").toString() ==
            QStringLiteral(".uno:ArrangeMenu")) {
          arrangeIdx = i;
          break;
        }
      }
      QVERIFY(arrangeIdx >= 0);
      list->setProperty("currentIndex", arrangeIdx);
      QCoreApplication::processEvents();
      QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                Q_ARG(int, arrangeIdx), Q_ARG(int, 0));
      QCoreApplication::processEvents();
      QQuickItem *arrangeEntry = nullptr;
      QTRY_VERIFY(
          (arrangeEntry = findItem("classic-menu-entry-.uno:ArrangeMenu")) &&
          arrangeEntry->isVisible() && arrangeEntry->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(arrangeEntry);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name),
               uiLanguage->simplifiedChinese() ? QStringLiteral("排序")
                                               : QStringLiteral("Arrange"));
      pressRenderedButton(arrangeEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   uiLanguage->simplifiedChinese() ? QStringLiteral("排序")
                                                   : QStringLiteral("Arrange"));
    };
    const auto openImageContextArrange = [&](bool keyboardTrigger = false) {
      if (keyboardTrigger) {
        document->forceActiveFocus();
        QTRY_VERIFY(document->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
      } else {
        const auto center =
            document
                ->mapToScene(document
                                 ->documentRectToItem(
                                     session->graphicSelectionBounds())
                                 .center())
                .toPoint();
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center);
      }
      QTRY_VERIFY(popup->property("opened").toBool());
      QQuickItem *arrangeSub = nullptr;
      QTRY_VERIFY(
          (arrangeSub =
               findItem("classic-menu-entry-.uno:ArrangeFrameMenu")) &&
          arrangeSub->isVisible() && arrangeSub->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(arrangeSub);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name),
               uiLanguage->simplifiedChinese() ? QStringLiteral("排序")
                                               : QStringLiteral("Arrange"));
      pressRenderedButton(arrangeSub);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   uiLanguage->simplifiedChinese() ? QStringLiteral("排序")
                                                   : QStringLiteral("Arrange"));
    };

    // 1. Open source: before graphic selection all 4 commands disabled, no Frame toolbar.
    document->setZoom(1.0);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 10000);
    for (const auto &id : arrangeIds) {
      auto *act = commands->get(id);
      QVERIFY(act && !act->enabled && !act->checkable);
    }
    QVERIFY(!findItem("classicFrameToolbar"));
    QTRY_VERIFY_WITH_TIMEOUT(overlapOrder(false), 10000); // Blue ImageB on top.

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    // 2. Select ImageA (z=0) -> Frame toolbar active, save baseline, click BringToFront on Frame toolbar.
    selectImageA();
    QQuickItem *frameToolbar = nullptr;
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    for (int i = 0; i < arrangeIds.size(); ++i) {
      QQuickItem *btn = nullptr;
      QTRY_VERIFY((btn = findItem("tool-" + arrangeIds[i], frameToolbar)) &&
                  btn->isVisible() && btn->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(btn);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), arrangeLabelsEn[i]);
    }
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    capture("classic-image-arrange-initial");

    auto arrFrom = arranged.size();
    auto *bringBtn =
        findItem("tool-writer.imageArrangeBringToFront", frameToolbar);
    QVERIFY(bringBtn && bringBtn->isEnabled());
    pressRenderedButton(bringBtn);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool() && !arranged.last()[5].toBool());
    QVERIFY(arranged.last()[6].toString().isEmpty());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(
        overlapOrder(true) && session->pendingTileCount() == 0, 10000);
    capture("classic-image-arrange-applied");

    // Save -> Undo -> Redo -> Reopen -> ODF oracle verification.
    session->save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    int n = results.size();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    QTRY_VERIFY_WITH_TIMEOUT(overlapOrder(false), 10000);
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool());
    n = results.size();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    QTRY_VERIFY_WITH_TIMEOUT(overlapOrder(true), 10000);
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool());
    session->close();
    QTRY_VERIFY(!session->ready() &&
                !commands->get("writer.imageArrangeBringToFront")->enabled);
    session->open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(
        overlapOrder(true) && session->pendingTileCount() == 0, 10000);
    capture("classic-image-arrange-reopened");
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_arrange.py"),
         QStringLiteral("--two-images"), QStringLiteral("bring-to-front"),
         baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());

    // 3. Format > Arrange (Return), imageContext > Arrange (Space), Command Palette.
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(overlapOrder(false), 10000);
    selectImageA();
    openFormatArrange();
    for (int i = 0; i < arrangeIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + arrangeIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), arrangeLabelsEn[i]);
    }
    for (const auto &disabledUno : QStringList{".uno:SetObjectToForeground",
                                               ".uno:SetObjectToBackground"}) {
      auto *item = findItem("classic-menu-entry-" + disabledUno);
      QVERIFY(item && !item->isEnabled());
    }
    checkLabels(window->contentItem());
    capture("classic-image-arrange-format-menu-en");

    arrFrom = arranged.size();
    QQuickItem *fwdEntry =
        findItem("classic-menu-entry-writer.imageArrangeForwardOne");
    QVERIFY(fwdEntry);
    fwdEntry->forceActiveFocus();
    QTRY_VERIFY(fwdEntry->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool() && document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(overlapOrder(true), 10000);

    // Right-click imageContext > Arrange -> Back One via Space.
    openImageContextArrange();
    for (int i = 0; i < arrangeIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + arrangeIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), arrangeLabelsEn[i]);
    }
    capture("classic-image-arrange-context-menu-en");
    arrFrom = arranged.size();
    QQuickItem *backEntry =
        findItem("classic-menu-entry-writer.imageArrangeBackOne");
    QVERIFY(backEntry);
    backEntry->forceActiveFocus();
    QTRY_VERIFY(backEntry->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool() && document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(overlapOrder(false), 10000);

    // Command Palette: select ImageB (z=1) -> Send to Back -> Red on top.
    selectImageB();
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    auto *search = findItem("paletteSearch");
    QVERIFY(search);
    QTRY_VERIFY(search->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QStringLiteral("Send to Back"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QQuickItem *palItem = nullptr;
    QTRY_VERIFY((palItem = findItem("palette-writer.imageArrangeSendToBack")) &&
                palItem->isVisible() && palItem->isEnabled());
    auto *palette = window->findChild<QObject *>("commandPalette");
    QVERIFY(palette);
    auto *palList = palette->property("commandList").value<QQuickItem *>();
    QVERIFY(palList);
    QTRY_COMPARE(
        palList->property("currentItem").value<QQuickItem *>()->objectName(),
        QStringLiteral("palette-writer.imageArrangeSendToBack"));
    arrFrom = arranged.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool() && document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(overlapOrder(true), 10000);

    // 4. afterMenuClose epoch guard: switching document drops pending Format > Arrange trigger.
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    selectImageA();
    openFormatArrange();
    QQuickItem *bringMenuEntry =
        findItem("classic-menu-entry-writer.imageArrangeBringToFront");
    QVERIFY(bringMenuEntry);
    const auto epochBefore = session->documentEpoch();
    const auto triggersBefore = triggered.size();
    const auto arrGuardBefore = arranged.size();
    QVERIFY(QMetaObject::invokeMethod(
        chrome, "activate", Q_ARG(QVariant, bringMenuEntry->property("modelData"))));
    session->open(QUrl::fromLocalFile(switchDoc), true);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentEpoch() != epochBefore, 20000);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggersBefore);
    QCOMPARE(arranged.size(), arrGuardBefore);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(source), originalSource);

    // 5. zh_CN at 1440x900, 800x760 toolbar, and narrow 390x760 imageContext > 排序.
    configure(0, 0, false, false, "zh");
    selectImageA();
    openFormatArrange();
    for (int i = 0; i < arrangeIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + arrangeIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), arrangeLabelsZh[i]);
    }
    checkLabels(window->contentItem());
    capture("classic-image-arrange-menu-zh");
    closeMenus();

    openImageContextArrange();
    for (int i = 0; i < arrangeIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + arrangeIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), arrangeLabelsZh[i]);
    }
    checkLabels(window->contentItem());
    capture("classic-image-arrange-context-zh");
    closeMenus();

    window->resize(800, 760);
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    QTRY_VERIFY(frameToolbar->parentItem() &&
                !frameToolbar->parentItem()->property("overflowed").toBool());
    auto *sendBtn =
        findItem("tool-writer.imageArrangeSendToBack", frameToolbar);
    QVERIFY(sendBtn);
    QTRY_VERIFY(
        sendBtn->mapToItem(frameToolbar, QPointF(sendBtn->width(), 0)).x() <=
        frameToolbar->width());
    checkLabels(window->contentItem());
    capture("classic-image-arrange-toolbar-800-zh");

    configure(1, 2, true, true, "zh");
    window->resize(390, 760);
    QTRY_VERIFY(!window->grabWindow().isNull());
    openImageContextArrange(true);
    QVERIFY(!cascade->property("visible").toBool());
    for (int i = 0; i < arrangeIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + arrangeIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), arrangeLabelsZh[i]);
      const auto tl = item->mapToScene(QPointF(0, 0));
      const auto br = item->mapToScene(QPointF(item->width(), item->height()));
      QVERIFY(tl.x() >= 0 && tl.y() >= 0 && br.x() <= window->width() &&
              br.y() <= window->height());
    }
    checkLabels(window->contentItem());
    capture("classic-image-arrange-narrow-zh");
    closeMenus();

    // 6. LoadReadonly disabled state & byte invariance.
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    clickTwips(QPoint(2200, 3100));
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    for (const auto &id : arrangeIds) {
      QVERIFY(!commands->get(id)->enabled);
      auto *btn = findItem("tool-" + id, frameToolbar);
      QVERIFY(btn && !btn->isEnabled());
    }
    openFormatArrange();
    const auto roTriggered = triggered.size();
    const auto roArranged = arranged.size();
    for (int i = 0; i < arrangeIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + arrangeIds[i])) &&
                  item->isVisible() && !item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc && acc->state().disabled);
    }
    capture("classic-image-arrange-readonly");
    QQuickItem *roEntry =
        findItem("classic-menu-entry-writer.imageArrangeBringToFront");
    pressRenderedButton(roEntry);
    roEntry->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(40);
    QCOMPARE(triggered.size(), roTriggered);
    QCOMPARE(arranged.size(), roArranged);
    closeMenus();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QVERIFY(warnings.isEmpty());
  }
  void classicImageAlignWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto prefix = temporary.path() + "/UI image align";
    const auto source = prefix + " source 中文.odt";
    const auto switchDoc = prefix + " switch 中文.odt";
    const auto asCharSource = prefix + " aschar 中文.odt";
    const auto readonly = prefix + " readonly 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("image align.odt"), source));
    QVERIFY(QFile::copy(dir.filePath("image align.odt"), switchDoc));
    QVERIFY(QFile::copy(dir.filePath("image align aschar.odt"), asCharSource));
    QVERIFY(QFile::copy(dir.filePath("readonly image align.odt"), readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto originalSource = bytes(source);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!originalSource.isEmpty() && !readonlyBytes.isEmpty());

    QSignalSpy aligned(session, &lm::DocumentSession::imageAlignFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == uno)
          return true;
      return false;
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-image-align-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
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

    const QStringList alignIds{
        QStringLiteral("writer.imageAlignLeft"),
        QStringLiteral("writer.imageAlignCenter"),
        QStringLiteral("writer.imageAlignRight"),
        QStringLiteral("writer.imageAlignTop"),
        QStringLiteral("writer.imageAlignMiddle"),
        QStringLiteral("writer.imageAlignBottom")};
    const QStringList alignLabelsEn{
        QStringLiteral("Left"), QStringLiteral("Centered"),
        QStringLiteral("Right"), QStringLiteral("Top"),
        QStringLiteral("Middle"), QStringLiteral("Bottom")};
    const QStringList alignLabelsZh{
        QStringLiteral("左"), QStringLiteral("居中"),
        QStringLiteral("右"), QStringLiteral("上"),
        QStringLiteral("竖直居中"), QStringLiteral("下")};

    const auto clickTwips = [&](QPoint pt) {
      const QPoint scenePt =
          document
              ->mapToScene(document->documentRectToItem(QRectF(pt, QSizeF(1, 1)))
                               .topLeft())
              .toPoint();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, scenePt);
    };
    const auto selectParaImage = [&](QPoint pt = QPoint(3400, 3680)) {
      const auto prevGen = session->graphicSelectionGeneration();
      clickTwips(pt);
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->graphicSelectionGeneration() != prevGen &&
              session->imageAlignAvailable(".uno:ObjectAlignLeft"),
          10000);
    };
    const auto closeMenus = [&] {
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());
      QTRY_VERIFY(!cascade->property("visible").toBool());
    };
    const auto openImageContextAlign = [&](bool keyboardTrigger = false) {
      if (keyboardTrigger) {
        document->forceActiveFocus();
        QTRY_VERIFY(document->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
      } else {
        const auto center =
            document
                ->mapToScene(document
                                 ->documentRectToItem(
                                     session->graphicSelectionBounds())
                                 .center())
                .toPoint();
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center);
      }
      QTRY_VERIFY(popup->property("opened").toBool());
      QQuickItem *alignSub = nullptr;
      QTRY_VERIFY(
          (alignSub = findItem("classic-menu-entry-.uno:ObjectAlign")) &&
          alignSub->isVisible() && alignSub->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(alignSub);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name),
               uiLanguage->simplifiedChinese() ? QStringLiteral("对象对齐")
                                               : QStringLiteral("Align Objects"));
      pressRenderedButton(alignSub);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   uiLanguage->simplifiedChinese() ? QStringLiteral("对象对齐")
                                                   : QStringLiteral("Align Objects"));
    };

    // 1. Open source: before graphic selection all 6 commands disabled, no Frame toolbar.
    document->setZoom(1.0);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 &&
                                 document->visibleTileCount() > 0 &&
                                 session->pendingTileCount() == 0,
                             20000);
    document->refresh();
    for (int i = 0; i < alignIds.size(); ++i) {
      auto *act = commands->get(alignIds[i]);
      QVERIFY(act && !act->enabled && act->checkable == (i < 3) && !act->checked);
    }
    QVERIFY(!findItem("classicFrameToolbar"));
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    // 2. Select ImageA -> Frame toolbar .uno:ObjectAlign popup -> Centered -> checked state -> Undo/Redo/Reopen + ODF oracle.
    selectParaImage();
    const auto initialBounds = session->graphicSelectionBounds();
    QQuickItem *frameToolbar = nullptr;
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    auto *alignBtn =
        findItem("classic-reference-.uno:ObjectAlign", frameToolbar);
    auto *alignDrop =
        findItem("classic-dropdown-.uno:ObjectAlign", frameToolbar);
    QVERIFY(alignBtn && alignBtn->isVisible() && alignBtn->isEnabled());
    QVERIFY(alignDrop && alignDrop->isVisible() && alignDrop->isEnabled());

    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    pressRenderedButton(alignBtn);
    QTRY_VERIFY(popup->property("visible").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(),
             QStringLiteral("Align Objects"));
    for (int i = 0; i < alignIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + alignIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), alignLabelsEn[i]);
      QCOMPARE(acc->state().checkable, i < 3);
      QVERIFY(!acc->state().checked);
    }
    checkLabels(window->contentItem());
    capture("classic-image-align-toolbar-popup");

    auto alignFrom = aligned.size();
    QQuickItem *centerEntry =
        findItem("classic-menu-entry-writer.imageAlignCenter");
    QVERIFY(centerEntry);
    pressRenderedButton(centerEntry);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && !aligned.last()[5].toBool());
    QVERIFY(aligned.last()[6].toString().isEmpty());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(document->hasActiveFocus());
    QTRY_VERIFY(commands->get(QStringLiteral("writer.imageAlignCenter"))->checked);
    QVERIFY(session->graphicSelectionBounds().left() > initialBounds.left());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 10000);
    capture("classic-image-align-applied");

    // Re-open via dropdown chevron to verify checked indicator in popup.
    pressRenderedButton(alignDrop);
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *centerChecked = nullptr;
    QTRY_VERIFY((centerChecked =
                     findItem("classic-menu-entry-writer.imageAlignCenter")) &&
                centerChecked->isVisible());
    auto *centerAcc = QAccessible::queryAccessibleInterface(centerChecked);
    QVERIFY(centerAcc && centerAcc->state().checkable &&
            centerAcc->state().checked);
    closeMenus();

    session->save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    int n = results.size();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    QTRY_VERIFY(!commands->get(QStringLiteral("writer.imageAlignCenter"))->checked);
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool());
    n = results.size();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    QTRY_VERIFY(commands->get(QStringLiteral("writer.imageAlignCenter"))->checked);
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool());
    session->close();
    QTRY_VERIFY(!session->ready() &&
                !commands->get("writer.imageAlignCenter")->enabled &&
                !commands->get("writer.imageAlignCenter")->checked);
    session->open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 &&
                                 document->visibleTileCount() > 0 &&
                                 session->pendingTileCount() == 0,
                             20000);
    document->refresh();
    capture("classic-image-align-reopened");
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool());

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_align.py"),
                  QStringLiteral("--aligned"), QStringLiteral("center"),
                  baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());

    // 3. imageContext > Align Objects (Right) + Command Palette (Middle).
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    selectParaImage();
    const auto preRightBounds = session->graphicSelectionBounds();
    openImageContextAlign();
    for (int i = 0; i < alignIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + alignIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), alignLabelsEn[i]);
    }
    capture("classic-image-align-context-en");
    alignFrom = aligned.size();
    QQuickItem *rightEntry =
        findItem("classic-menu-entry-writer.imageAlignRight");
    QVERIFY(rightEntry);
    rightEntry->forceActiveFocus();
    QTRY_VERIFY(rightEntry->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && document->hasActiveFocus());
    QTRY_VERIFY(commands->get(QStringLiteral("writer.imageAlignRight"))->checked);
    QVERIFY(session->graphicSelectionBounds().left() > preRightBounds.left());

    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    auto *search = findItem("paletteSearch");
    QVERIFY(search);
    QTRY_VERIFY(search->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QStringLiteral("Middle"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QQuickItem *palItem = nullptr;
    QTRY_VERIFY((palItem = findItem("palette-writer.imageAlignMiddle")) &&
                palItem->isVisible() && palItem->isEnabled());
    auto *palette = window->findChild<QObject *>("commandPalette");
    QVERIFY(palette);
    auto *palList = palette->property("commandList").value<QQuickItem *>();
    QVERIFY(palList);
    QTRY_COMPARE(
        palList->property("currentItem").value<QQuickItem *>()->objectName(),
        QStringLiteral("palette-writer.imageAlignMiddle"));
    alignFrom = aligned.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && document->hasActiveFocus());
    QVERIFY(commands->get(QStringLiteral("writer.imageAlignRight"))->checked);

    // 4. afterMenuClose epoch guard: switching document drops pending Align trigger.
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    selectParaImage();
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    alignBtn = findItem("classic-reference-.uno:ObjectAlign", frameToolbar);
    QVERIFY(alignBtn);
    pressRenderedButton(alignBtn);
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *leftMenuEntry =
        findItem("classic-menu-entry-writer.imageAlignLeft");
    QVERIFY(leftMenuEntry);
    const auto epochBefore = session->documentEpoch();
    const auto triggersBefore = triggered.size();
    const auto alignGuardBefore = aligned.size();
    QVERIFY(QMetaObject::invokeMethod(
        chrome, "activate", Q_ARG(QVariant, leftMenuEntry->property("modelData"))));
    session->open(QUrl::fromLocalFile(switchDoc), true);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentEpoch() != epochBefore, 20000);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggersBefore);
    QCOMPARE(aligned.size(), alignGuardBefore);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(source), originalSource);

    // 5. zh_CN at 1440x900, 800x760 toolbar, and narrow 390x760 classicFrameOverflow + Shift+F10.
    configure(0, 0, false, false, "zh");
    selectParaImage();
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    alignBtn = findItem("classic-reference-.uno:ObjectAlign", frameToolbar);
    QVERIFY(alignBtn);
    auto *alignBtnAcc = QAccessible::queryAccessibleInterface(alignBtn);
    QVERIFY(alignBtnAcc);
    QTRY_COMPARE(alignBtnAcc->text(QAccessible::Name), QStringLiteral("对象对齐"));

    openImageContextAlign();
    for (int i = 0; i < alignIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + alignIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), alignLabelsZh[i]);
    }
    checkLabels(window->contentItem());
    capture("classic-image-align-context-zh");
    closeMenus();

    window->resize(800, 760);
    QTRY_VERIFY(frameToolbar->parentItem() &&
                !frameToolbar->parentItem()->property("overflowed").toBool());
    auto *sendBtn =
        findItem("tool-writer.imageArrangeSendToBack", frameToolbar);
    QVERIFY(sendBtn);
    QTRY_VERIFY(
        sendBtn->mapToItem(frameToolbar, QPointF(sendBtn->width(), 0)).x() <=
        frameToolbar->width());
    checkLabels(window->contentItem());
    capture("classic-image-align-toolbar-800-zh");

    configure(1, 2, true, true, "zh");
    window->resize(390, 760);
    document->setZoom(1.0);
    QTRY_VERIFY(frameToolbar->parentItem() &&
                frameToolbar->parentItem()->property("overflowed").toBool());
    QQuickItem *frameOverflow = nullptr;
    QTRY_VERIFY((frameOverflow = findItem("classicFrameOverflow")) &&
                frameOverflow->isVisible() && frameOverflow->isEnabled());
    pressRenderedButton(frameOverflow);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(chrome->property("currentMenuIsToolbarOverflow").toBool());
    QVERIFY(popup->property("toolbarOverflowPresentation").toBool());
    QQuickItem *overflowAlign = nullptr;
    QTRY_VERIFY(
        (overflowAlign = findItem("classic-menu-entry-.uno:ObjectAlign")) &&
        overflowAlign->isVisible() && overflowAlign->isEnabled());
    pressRenderedButton(overflowAlign);
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QStringLiteral("对象对齐"));
    QTRY_VERIFY(!chrome->property("currentMenuIsToolbarOverflow").toBool());
    QVERIFY(!popup->property("toolbarOverflowPresentation").toBool());
    QVERIFY(!popup->property("toolbarPresentation").toBool());
    QVERIFY(popup->property("menuHeaderVisible").toBool());
    auto *overflowHeader = findItem("classicMenuHeader");
    auto *overflowMenuList = findItem("classicMenuEntries");
    QVERIFY(overflowHeader && overflowMenuList);
    QTRY_VERIFY(overflowHeader->isVisible());
    QTRY_VERIFY(overflowMenuList->height() >=
                overflowMenuList->property("contentHeight").toReal() - 1.0);
    const auto headerTl = overflowHeader->mapToScene(QPointF(0, 0));
    const auto headerBr = overflowHeader->mapToScene(
        QPointF(overflowHeader->width(), overflowHeader->height()));
    QVERIFY(headerTl.x() >= 0 && headerTl.y() >= 0 &&
            headerBr.x() <= window->width() &&
            headerBr.y() <= window->height());
    for (int i = 0; i < alignIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + alignIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), alignLabelsZh[i]);
      const auto listTop = item->mapToItem(overflowMenuList, QPointF(0, 0)).y();
      const auto listBottom =
          item->mapToItem(overflowMenuList, QPointF(0, item->height())).y();
      QVERIFY2(listTop >= -1.0 &&
                   listBottom <= overflowMenuList->height() + 1.0,
               qPrintable(QStringLiteral("Overflow submenu entry %1 clipped: "
                                         "top=%2 bottom=%3 listHeight=%4")
                              .arg(alignIds[i])
                              .arg(listTop)
                              .arg(listBottom)
                              .arg(overflowMenuList->height())));
      const auto tl = item->mapToScene(QPointF(0, 0));
      const auto br = item->mapToScene(QPointF(item->width(), item->height()));
      QVERIFY(tl.x() >= 0 && tl.y() >= 0 && br.x() <= window->width() &&
              br.y() <= window->height());
    }
    checkLabels(window->contentItem());
    capture("classic-image-align-narrow-overflow-zh");
    QQuickItem *backBtn = nullptr;
    for (auto *child : overflowHeader->childItems()) {
      if (child->isVisible() &&
          child->property("text").toString() == QStringLiteral("‹")) {
        backBtn = child;
        break;
      }
    }
    QVERIFY(backBtn);
    pressRenderedButton(backBtn);
    QTRY_VERIFY(chrome->property("currentMenuIsToolbarOverflow").toBool());
    QVERIFY(popup->property("toolbarOverflowPresentation").toBool());
    QVERIFY(!overflowHeader->isVisible());
    QTRY_VERIFY(findItem("classic-menu-entry-.uno:ObjectAlign") &&
                findItem("classic-menu-entry-.uno:ObjectAlign")->isVisible());
    closeMenus();

    openImageContextAlign(true);
    QVERIFY(!cascade->property("visible").toBool());
    for (int i = 0; i < alignIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + alignIds[i])) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->text(QAccessible::Name), alignLabelsZh[i]);
      const auto tl = item->mapToScene(QPointF(0, 0));
      const auto br = item->mapToScene(QPointF(item->width(), item->height()));
      QVERIFY(tl.x() >= 0 && tl.y() >= 0 && br.x() <= window->width() &&
              br.y() <= window->height());
    }
    checkLabels(window->contentItem());
    capture("classic-image-align-narrow-zh");
    closeMenus();

    // 6. As Character mixed state: horizontal 3 disabled, vertical 3 enabled.
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    document->setZoom(1.0);
    session->open(QUrl::fromLocalFile(asCharSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    clickTwips(QPoint(2800, 2500));
    QTRY_VERIFY_WITH_TIMEOUT(
        session->graphicSelectionAsChar() &&
            session->imageAlignAvailable(".uno:AlignUp"),
        10000);
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    alignBtn = findItem("classic-reference-.uno:ObjectAlign", frameToolbar);
    QVERIFY(alignBtn && alignBtn->isEnabled());
    pressRenderedButton(alignBtn);
    QTRY_VERIFY(popup->property("visible").toBool());
    for (int i = 0; i < alignIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + alignIds[i])) &&
                  item->isVisible());
      QCOMPARE(item->isEnabled(), i >= 3);
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc);
      QCOMPARE(acc->state().disabled, i < 3);
    }
    capture("classic-image-align-aschar");
    alignFrom = aligned.size();
    QQuickItem *middleEntry =
        findItem("classic-menu-entry-writer.imageAlignMiddle");
    QVERIFY(middleEntry && middleEntry->isEnabled());
    pressRenderedButton(middleEntry);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && session->dirty());

    // 7. LoadReadonly disabled state & byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    clickTwips(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    QTRY_VERIFY((frameToolbar = findItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    alignBtn = findItem("classic-reference-.uno:ObjectAlign", frameToolbar);
    alignDrop = findItem("classic-dropdown-.uno:ObjectAlign", frameToolbar);
    QVERIFY(alignBtn && !alignBtn->isEnabled());
    QVERIFY(alignDrop && !alignDrop->isEnabled());
    for (const auto &id : alignIds)
      QVERIFY(!commands->get(id)->enabled);
    openImageContextAlign();
    const auto roTriggered = triggered.size();
    const auto roAligned = aligned.size();
    for (int i = 0; i < alignIds.size(); ++i) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + alignIds[i])) &&
                  item->isVisible() && !item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc && acc->state().disabled);
    }
    capture("classic-image-align-readonly");
    QQuickItem *roEntry =
        findItem("classic-menu-entry-writer.imageAlignLeft");
    pressRenderedButton(roEntry);
    roEntry->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(40);
    QCOMPARE(triggered.size(), roTriggered);
    QCOMPARE(aligned.size(), roAligned);
    closeMenus();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QVERIFY(warnings.isEmpty());
  }
  void classicEmbeddedImageWorkflow_data() {
    QTest::addColumn<QByteArray>("encoding");
    QTest::newRow("png") << QByteArrayLiteral("PNG");
    QTest::newRow("jpeg") << QByteArrayLiteral("JPEG");
  }
  void classicEmbeddedImageWorkflow() {
    QFETCH(QByteArray, encoding);
    const bool jpeg = encoding == "JPEG";
    const QString suffix = jpeg ? ".jpg" : ".png";
    const QString filePrefix = temporary.path() + (jpeg ? "/JPEG " : "/");
    const auto imageCapture = [&](const QString &name, bool preservePointer = false) {
      capture(jpeg ? name + "-jpeg" : name, preservePointer);
    };
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=filePrefix+"Image UI source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path) {QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto imagePath=filePrefix+"UI 图像 sample"+suffix;
    QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));
    for(int y=0;y<120;++y)for(int x=120;x<240;++x)image.setPixelColor(x,y,QColor(32,180,96));
    QVERIFY(image.save(imagePath,encoding.constData()));
    QFile invalid(filePrefix+"UI invalid"+suffix);QVERIFY(invalid.open(QIODevice::WriteOnly));invalid.write("Controlled invalid image");invalid.close();
    QSignalSpy rejected(session,&lm::DocumentSession::imageInsertionRejected);
    QSignalSpy results(session,&lm::DocumentSession::commandResult);
    QSignalSpy saved(session,&lm::DocumentSession::saved);
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->imageInsertionAvailable(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QPointer<QObject> picker;
    const auto currentPicker=[&] {return window->property("imageInsertionDialog").value<QObject *>();};
    const auto selectedFile=[&] {
      auto *current=currentPicker();
      return current ? current->property("selectedFile").toUrl() : QUrl();
    };
    const auto cleanup=qScopeGuard([&] {
      if(QTest::currentTestFailed())imageCapture("image-insertion-failure");
      if(auto *dialog=currentPicker())QMetaObject::invokeMethod(dialog,"close");
      session->close(true);QCoreApplication::processEvents();
    });
    auto *action=commands->get("writer.insertImage");QVERIFY(action && action->enabled);
    auto *tool=findItem("tool-writer.insertImage");QVERIFY(tool && tool->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(tool);QVERIFY(accessible);
    QVERIFY(!accessible->text(QAccessible::Name).isEmpty());QVERIFY(accessible->text(QAccessible::Description).contains("PNG or JPEG"));
    pressRenderedButton(tool);QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QQuickItem *fileList=nullptr;
    const auto renderedList=[&]() -> QQuickItem * {
      for(auto *item:window->findChildren<QQuickItem *>("fileDialogListView"))
        if(item->isVisible() && item->window()==window) {waitForFilePickerModel(item);return item;}
      return nullptr;
    };
    const auto rowNamed=[&](QQuickItem *list,const QString &name)->QQuickItem * {
      const auto visit=[&](auto &&self,QQuickItem *item)->QQuickItem * {
        if(item->isVisible() && item->objectName().startsWith("fileDialogDelegate") && item->property("fileName").toString()==name)return item;
        for(auto *child:item->childItems())if(auto *found=self(self,child))return found;
        return nullptr;
      };return visit(visit,list);
    };
    QTRY_VERIFY((fileList=renderedList()));
    QCOMPARE(fileList->window(),window);QCOMPARE(picker->property("fileMode").toInt(),0);
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{"Images (*.png *.jpg *.jpeg)"});
    imageCapture("classic-image-picker",true);
    QQuickItem *folder=nullptr;QTRY_VERIFY((folder=rowNamed(fileList,"profile")));QVERIFY(folder->property("fileIsDir").toBool());
    pressRenderedButton(folder);QTRY_VERIFY(folder->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE(picker->property("currentFolder").toUrl().toLocalFile(),temporary.path()+"/profile");
    QTRY_VERIFY((fileList=renderedList()));QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);QCOMPARE(saved.size(),0);
    // Existing official Insert menu and palette must route to the same chooser.
    auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto menus=scriptVariant(chrome->property("menus")).toList();int insertIndex=-1;
    for(int i=0;i<menus.size();++i)if(menus[i].toMap()["uno"]==QString(".uno:InsertMenu"))insertIndex=i;
    QVERIFY(insertIndex>=0);auto *insertMenu=findItem(QString("classic-menu-%1").arg(insertIndex));QVERIFY(insertMenu);
    pressRenderedButton(insertMenu);QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.insertImage")) && entry->isVisible());QVERIFY(entry->isEnabled());
    imageCapture("classic-image-official-menu");pressRenderedButton(entry);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());QTRY_VERIFY((fileList=renderedList()));
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
    auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Insert Image");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    const auto oldEpoch=session->documentEpoch();session->open(QUrl::fromLocalFile(source),true);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());QTRY_VERIFY_WITH_TIMEOUT(session->ready() && action->enabled,20000);QVERIFY(session->documentEpoch()!=oldEpoch);
    const auto chooseName=[&](const QString &name) {
      QVERIFY(commands->trigger("writer.insertImage"));QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());QTRY_VERIFY((fileList=renderedList()));
      const auto expected=QUrl::fromLocalFile(temporary.path()+"/"+name);
      QQuickItem *row=nullptr;QTRY_VERIFY((row=rowNamed(fileList,name)));
      // Qt's public AbstractButton::click() exercises the rendered delegate's
      // clicked -> highlightFile path without carrying QTest's synthetic
      // double-click state across earlier picker rows. A doubleClicked signal
      // would choose the file and destroy the dialog before the explicit
      // accept-button keyboard/mouse paths below can be verified.
      if(selectedFile()!=expected) {
        row->ensurePolished();
        QVERIFY(row->isVisible() && row->width()>0 && row->height()>0);
        QVERIFY(QMetaObject::invokeMethod(row,"click"));
      }
      QTRY_COMPARE(selectedFile(),expected);
    };
    auto n=rejected.size();chooseName(QFileInfo(invalid.fileName()).fileName());if(QTest::currentTestFailed())return;
    auto *accept=standardRoleButton(window->contentItem(),0);QVERIFY(accept);pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);QTRY_VERIFY(!session->dirty());QVERIFY(session->ready());QCOMPARE(bytes(source),original);
    auto *notice=findItem("documentErrorNotice");QVERIFY(notice);QTRY_VERIFY(notice->isVisible());QCOMPARE(notice->property("severity").toString(),QString("error"));imageCapture("classic-image-invalid-notice");
    const auto hasImagePixels=[&] {
      const auto frame=window->grabWindow();if(frame.isNull())return false;
      const auto r=document->mapRectToScene(document->boundingRect());const auto scale=window->devicePixelRatio();
      const auto crop=QRect(qRound(r.x()*scale),qRound(r.y()*scale),qRound(r.width()*scale),qRound(r.height()*scale)).intersected(frame.rect());
      int red=0,green=0;for(int y=crop.top();y<=crop.bottom();++y)for(int x=crop.left();x<=crop.right();++x) {const auto c=frame.pixelColor(x,y);red+=c.red()>180 && c.green()<100 && c.blue()<100;green+=c.green()>120 && c.red()<80 && c.blue()<130;}
      return red>1000 && green>1000;
    };
    int from=results.size();chooseName(QFileInfo(imagePath).fileName());if(QTest::currentTestFailed())return;
    // OpenFile has no filename editor: select the actual rendered image row,
    // then Tab to its standard accept button and Return.
    QTRY_COMPARE(selectedFile(),QUrl::fromLocalFile(imagePath));
    accept=standardRoleButton(window->contentItem(),0);QVERIFY(accept);
    for(int i=0;i<8 && !accept->hasActiveFocus();++i)QTest::keyClick(window,Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    const auto insertedReceipt=[&] {for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r["commandName"]==QString(".uno:InsertGraphic") && r["success"]==true)return true;}return false;};
    QTRY_VERIFY_WITH_TIMEOUT(insertedReceipt(),10000);QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->graphicSelectionSizeAvailable(),10000);
    auto *sizeStatus=findItem("statusObjectSize");QVERIFY(sizeStatus);
    QTRY_VERIFY(sizeStatus->isVisible());
    auto *sizeDivider=findItem("statusDividerObjectSize");QVERIFY(sizeDivider);
    QTRY_VERIFY(sizeDivider->isVisible());
    // Native visibility can arrive before the status row's layout pass.
    QTRY_COMPARE(qRound(sizeDivider->width()),1);
    auto *sizeText=findItem("statusObjectSizeText");QVERIFY(sizeText);
    const auto selectedBounds=session->graphicSelectionBounds();
    const auto selectedUnit=session->horizontalRulerUnit();
    QVERIFY(selectedUnit==QStringLiteral("cm") ||
            selectedUnit==QStringLiteral("\""));
    const auto metric=[&](qreal twips) {
      const auto value=selectedUnit==QStringLiteral("cm")
          ? twips*2.54/1440.0 : twips/1440.0;
      return QLocale().toString(value,'f',2);
    };
    const auto expectedSizeText=metric(selectedBounds.width())+
        QStringLiteral(" x ")+metric(selectedBounds.height());
    QTRY_COMPARE(sizeText->property("text").toString(),expectedSizeText);
    const auto sizeAccessible=QAccessible::queryAccessibleInterface(sizeStatus);
    QVERIFY(sizeAccessible);
    QVERIFY(sizeAccessible->text(QAccessible::Name).startsWith("Object size: "));
    QVERIFY(sizeAccessible->text(QAccessible::Name).endsWith(" in") ||
            sizeAccessible->text(QAccessible::Name).endsWith(" cm"));
    QVERIFY(sizeStatus->width()>=96 && sizeStatus->width()<=160);
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_VERIFY(sizeAccessible->text(QAccessible::Name)
                    .startsWith(QString::fromUtf8("对象尺寸：")));
    QVERIFY(sizeAccessible->text(QAccessible::Name)
                .endsWith(selectedUnit==QStringLiteral("cm")
                              ? QString::fromUtf8("厘米")
                              : QString::fromUtf8("英寸")));
    QTRY_COMPARE(sizeText->property("text").toString(),expectedSizeText);
    imageCapture("classic-image-size-status-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_VERIFY(sizeAccessible->text(QAccessible::Name)
                    .startsWith(QStringLiteral("Object size: ")));
    QTRY_VERIFY(!action->enabled && !tool->isEnabled());QVERIFY(!commands->trigger("writer.insertImage"));QCOMPARE(saved.size(),0);
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);imageCapture("classic-image-inserted");QTRY_VERIFY(document->hasActiveFocus());
    const auto inserted=filePrefix+"image UI inserted.odt",undo=filePrefix+"image UI undo.odt",redo=filePrefix+"image UI redo.odt",reopened=filePrefix+"image UI reopened.odt";
    n=saved.size();session->save(QUrl::fromLocalFile(inserted));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY_WITH_TIMEOUT(!hasImagePixels(),10000);
    n=saved.size();session->save(QUrl::fromLocalFile(undo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);
    n=saved.size();session->save(QUrl::fromLocalFile(redo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready());const auto retired=filePrefix+"UI retired"+suffix;QVERIFY(QFile::rename(imagePath,retired));QVERIFY(!QFile::exists(imagePath));
    session->open(QUrl::fromLocalFile(redo));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);imageCapture("classic-image-offline-reopened");
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    // Continue ordinary typing after the image workflow, using actual keys.
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());QTest::keyClick(window,Qt::Key_Escape);QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(!session->graphicSelectionSizeAvailable());
    QTRY_VERIFY(!sizeStatus->isVisible());
    QTRY_VERIFY(session->imageInsertionAvailable());QGuiApplication::clipboard()->setText(" Continue 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());const auto continued=filePrefix+"image UI continued.odt";
    n=saved.size();session->save(QUrl::fromLocalFile(continued));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(continued));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);imageCapture("classic-image-continued-typing");
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_insertion.py"),fixture,retired,inserted,undo,redo,reopened,continued});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if (auto evidence = qEnvironmentVariable("LM_IMAGE_EVIDENCE"); !evidence.isEmpty()) {
      if (jpeg) evidence += "/jpeg";
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,retired,inserted,undo,redo,reopened,continued})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/ui-odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=filePrefix+"readonly Image UI.odt";QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),readonly));const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !action->enabled && !tool->isEnabled());emit session->commandState(".uno:InsertGraphic","enabled");QVERIFY(!action->enabled && !commands->trigger("writer.insertImage"));
    QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);imageCapture("classic-image-readonly");
  }
  void classicReplaceImageEntry() {
    configure(0, 1, false, false, "en", 0);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/Replace Image UI source.odt";
    const auto png = temporary.path() + "/Replace Image UI original.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(160, 96, QImage::Format_ARGB32);
    image.fill(QColor(196, 46, 68));
    QVERIFY(image.save(png, "PNG"));
    session->open(QUrl::fromLocalFile(source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-replace-image-failure", true);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
    });
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->imageInsertionAvailable(),
                             20000);
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    auto from = results.size();
    session->command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    from = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", from));
    auto *action = commands->get("writer.replaceImage");
    QTRY_VERIFY_WITH_TIMEOUT(action && action->enabled &&
                                 session->imageReplacementAvailable(),
                             10000);
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    const auto menus = scriptVariant(chrome->property("menus")).toList();
    int formatIndex = -1;
    for (int i = 0; i < menus.size(); ++i)
      if (menus[i].toMap()["uno"] == QString(".uno:FormatMenu"))
        formatIndex = i;
    QVERIFY(formatIndex >= 0);
    auto *formatButton = findItem(QString("classic-menu-%1").arg(formatIndex));
    auto *formatPopup = window->findChild<QObject *>("classicReferenceMenu");
    auto *imagePopup = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(formatButton && formatPopup && imagePopup);
    const auto popupList = [&](QObject *popup) {
      auto *content = popup->property("contentItem").value<QQuickItem *>();
      return content ? findItem("classicMenuEntries", content) : nullptr;
    };
    const auto replacementEntry = [&]() -> QQuickItem * {
      auto *list = popupList(imagePopup);
      return list ? findItem("classic-menu-entry-writer.replaceImage", list)
                  : nullptr;
    };
    const auto openImageMenu = [&] {
      pressRenderedButton(formatButton);
      QTRY_VERIFY(formatPopup->property("opened").toBool());
      // The pointer can initially overlap a Format row in a tall popup.
      // Keep keyboard input on the rendered root and leave any hover target.
      QTest::mouseMove(window, QPoint(window->width() - 24, window->height() - 48));
      auto *list = popupList(formatPopup);
      QVERIFY(list);
      const auto formatItems = scriptVariant(list->property("model")).toList();
      int imageMenuIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (formatItems[i].toMap()["uno"] == QString(".uno:FormatImageMenu"))
          imageMenuIndex = i;
      QVERIFY(imageMenuIndex >= 0);
      list->setProperty("currentIndex", imageMenuIndex);
      list->forceActiveFocus();
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
      QTRY_VERIFY(imagePopup->property("opened").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Image"));
    };
    QQuickItem *entry = nullptr;
    openImageMenu();
    QTRY_VERIFY((entry = replacementEntry()) && entry->isVisible());
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Replace Image"));
    auto *menuList = popupList(imagePopup);
    QVERIFY(menuList);
    const auto imageItems = scriptVariant(menuList->property("model")).toList();
    int replaceIndex = -1;
    for (int i = 0; i < imageItems.size(); ++i)
      if (imageItems[i].toMap()["registryId"] ==
          QString("writer.replaceImage"))
        replaceIndex = i;
    QVERIFY(replaceIndex >= 0);
    menuList->setProperty("currentIndex", replaceIndex);
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QPointer<QObject> picker;
    QTRY_VERIFY((picker = window->property("imageInsertionDialog")
                              .value<QObject *>()) &&
                picker->property("visible").toBool());
    QCOMPARE(picker->objectName(), QString("imageReplacementDialog"));
    QCOMPARE(picker->property("title").toString(), QString("Replace Image"));
    QCOMPARE(picker->property("requestEpoch").toULongLong(),
             session->documentEpoch());
    QCOMPARE(picker->property("requestGraphicGeneration").toULongLong(),
             session->graphicSelectionGeneration());
    configure(0, 1, false, false, "zh", 0);
    QTRY_COMPARE(picker->property("title").toString(), QString("替换图像"));
    configure(0, 1, false, false, "en", 0);
    QTRY_COMPARE(picker->property("title").toString(),
                 QString("Replace Image"));
    capture("classic-replace-image-picker-keyboard", true);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    openImageMenu();
    QTRY_VERIFY((entry = replacementEntry()) && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = window->property("imageInsertionDialog")
                              .value<QObject *>()) &&
                picker->property("visible").toBool());
    capture("classic-replace-image-picker-mouse", true);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    auto *document = window->findChild<QQuickItem *>("documentView");
    QVERIFY(document);
    QTRY_VERIFY(document->hasActiveFocus());

    from = results.size();
    session->command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    QTRY_VERIFY(!action->enabled && !session->imageReplacementAvailable());
    openImageMenu();
    QTRY_VERIFY((entry = replacementEntry()) && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    pressRenderedButton(entry);
    QTest::keyClick(window, Qt::Key_Return);
    QVERIFY(!window->property("imageInsertionDialog").value<QObject *>());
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
  app.setApplicationName("ClassicImageUiTests");
  app.setApplicationDisplayName("LibreOffice Modern");
  ClassicImageUiTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "ClassicImageUiTests.moc"
