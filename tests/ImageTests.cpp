#define LOK_USE_UNSTABLE_API
#include "document/DocumentSession.h"
#include "commands/CommandRegistry.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif
class ImageTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
private slots:
  void initTestCase() { QVERIFY(work.isValid()); }
  void imageWrapNativeGuard() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=work.path()+"/wrap source 中文.odt",png=work.path()+"/wrap owned.png";
    QVERIFY(QFile::copy(fixture,source));
    QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));QVERIFY(image.save(png,"PNG"));
    const auto bytes=[](const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/wrap-native-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),callbacks(&native,&lm::LibreOfficeEngine::callback),context(&native,&lm::LibreOfficeEngine::textContext),graphics(&native,&lm::LibreOfficeEngine::graphicContext),rejected(&native,&lm::LibreOfficeEngine::imageWrapRejected),unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),saved(&native,&lm::LibreOfficeEngine::saved),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<callbacks.size();++i)if(callbacks[i][1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT && QJsonDocument::fromJson(callbacks[i][2].toByteArray()).object().value("commandName")==name)return true;return false;};
    const auto state=[&](const QString &uno){for(int i=callbacks.size()-1;i>=0;--i){auto c=callbacks[i];if(c[1].toInt()==LOK_CALLBACK_STATE_CHANGED && c[2].toByteArray().startsWith(uno.toUtf8()+"="))return QString::fromUtf8(c[2].toByteArray().mid(uno.size()+1));}return QString();};
    native.open(source,77);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    auto n=callbacks.size();native.command(".uno:GoToEndOfDoc",{});QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));
    QTRY_VERIFY(!context.isEmpty() && QJsonDocument::fromJson(context.last()[1].toByteArray()).object().value("content")==QStringLiteral("Beta 字体测试。") && context.last()[2].toInt()==10);
    native.imageWrap(".uno:WrapOff","999",1,77,900);QTRY_COMPARE(rejected.size(),1);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(900));
    n=callbacks.size();native.insertImage(png,"Beta 字体测试。",10,77,901);QTRY_VERIFY(receipt(".uno:InsertGraphic",n));
    QTRY_VERIFY(!graphics.isEmpty() && !graphics.last()[2].toString().isEmpty());
    const auto id=graphics.last()[2].toString();const auto token=graphics.last()[1].toULongLong();
    QTRY_COMPARE(state(".uno:WrapOff"),QString("enabled"));
    QRect bounds;
    for(int i=callbacks.size()-1;i>=0;--i)if(callbacks[i][1].toInt()==LOK_CALLBACK_GRAPHIC_SELECTION){const auto b=callbacks[i][2].toByteArray();const auto fields=b.left(b.indexOf('{')).split(',');if(fields.size()>=4)bounds=QRect(fields[0].trimmed().toInt(),fields[1].trimmed().toInt(),fields[2].trimmed().toInt(),fields[3].trimmed().toInt());break;}
    QVERIFY(bounds.isValid());
    const auto baseline=work.path()+"/wrap baseline.odt",applied=work.path()+"/wrap applied.odt",readonly=work.path()+"/wrap readonly.odt",readonlyAfter=work.path()+"/wrap readonly after.odt";
    native.save(baseline,910);QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[2].toBool());
    auto r=rejected.size();n=callbacks.size();
    for(const auto &request:QList<QPair<QString,quint64>>{{".uno:WrapOff",0},{".uno:WrapOff",token+100},{".uno:WrapThroughTransparency",token}})native.imageWrap(request.first,id,request.second,77,920+request.second);
    native.imageWrap(".uno:WrapOff","not-current",token,77,924);native.imageWrap(".uno:WrapOff",id,token,76,925);
    QTRY_COMPARE(rejected.size(),r+5);QVERIFY(!receipt(".uno:WrapOff",n));
    // Generic UNO dispatch must not bypass the typed snapshot API.
    r=rejected.size();native.command(".uno:WrapOff",{},930);QTRY_COMPARE(rejected.size(),r+1);QVERIFY(!receipt(".uno:WrapOff",n));
    // Refresh by real user mouse selection, not a hidden select-for-command.
    const auto click=[&](QPoint point){native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN,point.x(),point.y(),1,1,0);native.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP,point.x(),point.y(),1,1,0);};
    click(QPoint(1600,1600));QTRY_VERIFY(!graphics.isEmpty() && graphics.last()[2].toString().isEmpty());click(bounds.center());QTRY_VERIFY(!graphics.last()[2].toString().isEmpty());
    for(const auto &uno:QStringList{".uno:WrapOff",".uno:WrapOn",".uno:WrapIdeal",".uno:WrapLeft",".uno:WrapRight",".uno:WrapThrough"}) {
      QTRY_COMPARE(state(uno),QString("enabled"));const auto current=graphics.last();n=callbacks.size();r=rejected.size();
      native.imageWrap(uno,current[2].toString(),current[1].toULongLong(),77,940);QTRY_VERIFY(receipt(uno,n));QCOMPARE(rejected.size(),r);
    }
    native.save(applied,950);QTRY_COMPARE(saved.size(),2);QVERIFY(saved.last()[2].toBool());
    // Bypass GUI availability: queue a selection change then the old token.
    const auto stale=graphics.last();r=rejected.size();n=callbacks.size();
    click(QPoint(1600,1600));native.imageWrap(".uno:WrapOff",stale[2].toString(),stale[1].toULongLong(),77,960);
    QTRY_COMPARE(rejected.size(),r+1);QVERIFY(!receipt(".uno:WrapOff",n));QCOMPARE(unchanged.last()[1].toULongLong(),quint64(960));
    QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});QVERIFY(copy.waitForFinished(10000));QVERIFY(copy.exitCode()==0);
    const auto readonlyBytes=bytes(readonly);native.open(readonly,78);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),2,20000);QVERIFY(opened.last()[5].toBool());
    click(bounds.center());QTRY_VERIFY(!graphics.isEmpty() && graphics.last()[0].toULongLong()==78 && !graphics.last()[2].toString().isEmpty());
    // Independently queried ReadOnly must reject every mutating slot before
    // postUnoCommand, without relying on callback availability or clipboard type.
    r=rejected.size();n=callbacks.size();const auto ro=graphics.last();
    for(const auto &uno:QStringList{".uno:WrapOff",".uno:WrapOn",".uno:WrapIdeal",".uno:WrapLeft",".uno:WrapRight",".uno:WrapThrough"})native.imageWrap(uno,ro[2].toString(),ro[1].toULongLong(),78,970);
    QTRY_COMPARE(rejected.size(),r+6);QVERIFY(rejected.last()[2].toString().contains("writable"));
    for(const auto &uno:QStringList{".uno:WrapOff",".uno:WrapOn",".uno:WrapIdeal",".uno:WrapLeft",".uno:WrapRight",".uno:WrapThrough"})QVERIFY(!receipt(uno,n));
    native.save(readonlyAfter,980);QTRY_COMPARE(saved.size(),3);QVERIFY(saved.last()[2].toBool());QCOMPARE(bytes(readonly),readonlyBytes);QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &p:{source,png,baseline,applied,readonly,readonlyAfter})QVERIFY(QFile::copy(p,evidence+"/"+QFileInfo(p).fileName()));
      QJsonArray audit;for(const auto &c:callbacks)if(c[1].toInt()==LOK_CALLBACK_STATE_CHANGED||c[1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT||c[1].toInt()==LOK_CALLBACK_GRAPHIC_SELECTION)audit.append(QJsonObject{{"type",c[1].toInt()},{"payload",QString::fromUtf8(c[2].toByteArray())}});
      QFile f(evidence+"/wrap-native-audit.json");QVERIFY(f.open(QIODevice::WriteOnly));f.write(QJsonDocument(QJsonObject{{"callbacks",audit},{"rejections",rejected.size()},{"sourceUntouched",true},{"readonlyUntouched",true}}).toJson());
    }
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void imageWrapImmediateSave() {
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source=work.path()+"/immediate source 中文.odt",png=work.path()+"/immediate 图像.png";
    QVERIFY(QFile::copy(fixture,source));QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));QVERIFY(image.save(png,"PNG"));
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/immediate profile";
    lm::DocumentSession owned(config);lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
    auto n=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));QTRY_VERIFY(owned.imageInsertionAvailable() && owned.cursorPosition()==10);
    n=results.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertGraphic",n));QTRY_VERIFY(registry.get("writer.imageWrapBefore")->enabled);
    const auto baseline=work.path()+"/immediate baseline.odt",applied=work.path()+"/immediate applied.odt",undone=work.path()+"/immediate undo.odt",redone=work.path()+"/immediate redo.odt",reopened=work.path()+"/immediate reopened.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QTRY_VERIFY(registry.get("writer.imageWrapBefore")->enabled);
    n=results.size();QVERIFY(registry.trigger("writer.imageWrapBefore"));QVERIFY(owned.dirty());
    // Save is queued before any acknowledgement is processed. The helper must
    // save the applied wrap, and cannot turn an unconfirmed edit into clean data.
    owned.save(QUrl::fromLocalFile(applied));QVERIFY(owned.savePending() && owned.dirty());
    QTRY_VERIFY(receipt(".uno:WrapLeft",n));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000);QVERIFY(saved.last()[0].toBool());QTRY_VERIFY(!owned.dirty() && !owned.dirtyStateUnknown());
    n=results.size();QTRY_VERIFY(registry.get("edit.undo")->enabled);QVERIFY(registry.trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE(saved.size(),3);QVERIFY(saved.last()[0].toBool());
    n=results.size();QTRY_VERIFY(registry.get("edit.redo")->enabled);QVERIFY(registry.trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE(saved.size(),4);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE(saved.size(),5);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_wrap.py"),"before",fixture,png,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()){
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,png,baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/wrap-immediate-odf.json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
  }
  void imageWrapWorkflow_data() {
    QTest::addColumn<QString>("mode");QTest::addColumn<QString>("uno");QTest::addColumn<QString>("id");
    QTest::newRow("none")<<"none"<<".uno:WrapOff"<<"writer.imageWrapNone";
    QTest::newRow("parallel")<<"parallel"<<".uno:WrapOn"<<"writer.imageWrapParallel";
    QTest::newRow("optimal")<<"optimal"<<".uno:WrapIdeal"<<"writer.imageWrapOptimal";
    QTest::newRow("before")<<"before"<<".uno:WrapLeft"<<"writer.imageWrapBefore";
    QTest::newRow("after")<<"after"<<".uno:WrapRight"<<"writer.imageWrapAfter";
    QTest::newRow("through")<<"through"<<".uno:WrapThrough"<<"writer.imageWrapThrough";
  }
  void imageWrapWorkflow() {
    QFETCH(QString,mode);QFETCH(QString,uno);QFETCH(QString,id);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt"),prefix=work.path()+"/"+mode;
    const auto source=prefix+" source 中文.odt",png=prefix+" 图像.png";
    QVERIFY(QFile::copy(fixture,source));QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));
    for(int y=0;y<120;++y)for(int x=120;x<240;++x)image.setPixelColor(x,y,QColor(32,180,96));QVERIFY(image.save(png,"PNG"));
    const auto bytes=[](const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();};
    const auto original=bytes(source);auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);lm::CommandRegistry registry(&owned);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved),rejected(&owned,&lm::DocumentSession::imageWrapRejected),triggered(&registry,&lm::CommandRegistry::triggered);
    auto *action=registry.get(id);QVERIFY(action && !action->enabled && !action->checkable);
    QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==name)return true;return false;};
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);
    auto n=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));QTRY_VERIFY(owned.imageInsertionAvailable() && owned.surroundingText()==QStringLiteral("Beta 字体测试。") && owned.cursorPosition()==10);
    n=results.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertGraphic",n));
    QTRY_VERIFY(owned.imageWrapAvailable(uno) && action->enabled && action->stateObserved);QVERIFY(!action->checked);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    const auto save=[&](const QString &path){owned.save(QUrl::fromLocalFile(path));};
    save(baseline);QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QTRY_VERIFY(action->enabled);
    QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()-1));QVERIFY(!owned.dirty());
    owned.command(uno,"{}");QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("arguments"));QCOMPARE(owned.errorSeverity(),QString("error"));
    n=results.size();QVERIFY(registry.trigger(id));QCOMPARE(triggered.last()[0].toString(),id);
    // Frontend permits one request only; no optimistic checked value.
    QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()));QVERIFY(!action->enabled && !action->checked);
    QTRY_VERIFY(receipt(uno,n));QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QVERIFY(!owned.error().isEmpty());QCOMPARE(owned.errorSeverity(),QString("warning"));
    save(applied);QTRY_COMPARE(saved.size(),2);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    n=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(".uno:Undo",n));save(undone);QTRY_COMPARE(saved.size(),3);QVERIFY(saved.last()[0].toBool());
    n=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(".uno:Redo",n));save(redone);QTRY_COMPARE(saved.size(),4);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.close();QTRY_VERIFY(!owned.ready());QVERIFY(!action->enabled);
    owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);save(reopened);QTRY_COMPARE(saved.size(),5);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_wrap.py"),mode,source,png,baseline,applied,undone,redone,reopened});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});QVERIFY(copy.waitForFinished(10000));QVERIFY(copy.exitCode()==0);const auto roBytes=bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly() && !action->enabled);n=results.size();QVERIFY(!owned.imageWrap(uno,owned.documentEpoch()));QVERIFY(!registry.trigger(id));QVERIFY(!owned.dirty());QCOMPARE(results.size(),n);QCOMPARE(bytes(readonly),roBytes);QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &p:{source,png,baseline,applied,undone,redone,reopened,readonly})QVERIFY(QFile::copy(p,evidence+"/"+QFileInfo(p).fileName()));
      QFile f(evidence+"/wrap-"+mode+"-odf.json");QVERIFY(f.open(QIODevice::WriteOnly));f.write(oracle.readAllStandardOutput());
    }
#ifdef Q_OS_UNIX
    if(mode=="none") {
      owned.open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.imageInsertionAvailable(),20000);n=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));QTRY_VERIFY(owned.imageInsertionAvailable() && owned.surroundingText()==QStringLiteral("Beta 字体测试。") && owned.cursorPosition()==10);
      n=results.size();QVERIFY(owned.insertImage(QUrl::fromLocalFile(png),owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertGraphic",n));QTRY_VERIFY(owned.imageWrapAvailable(uno));const auto pid=owned.engineProcessId();QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
      QVERIFY(owned.imageWrap(uno,owned.documentEpoch()));QVERIFY(owned.dirty());QVERIFY(::kill(pid,SIGKILL)==0);resume.dismiss();QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),10000);QVERIFY(owned.dirty() && !action->enabled);QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protection.size(),1);
      owned.open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(!owned.dirty() && !owned.imageWrapAvailable(uno));QCOMPARE(bytes(source),original);
    }
#endif
  }
};
QTEST_MAIN(ImageTests)
#include "ImageTests.moc"
