#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/TableActions.h"
#include "engine/writer/formatting/TableDistributeRowsActions.h"
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
// Keep rejecting the historical wire value even when the SDK omits its name.
static constexpr int historicalJsDialogCallback = 46;
#ifndef LM_STOCK_LOK26
static_assert(historicalJsDialogCallback == LOK_CALLBACK_JSDIALOG);
#endif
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
#include <algorithm>
#include <climits>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class WriterTableStructureTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
private slots:
  void initTestCase() {
    QVERIFY(work.isValid());
    QVERIFY(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).isFile());
  }
  void tableNativePreDispatchRejection() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source=dir.filePath("mixed script formatting.odt");
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/table-boundary-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),rejected(&native,&lm::LibreOfficeEngine::tableInsertionRejected),unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),saved(&native,&lm::LibreOfficeEngine::saved),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    native.open(source,91);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    // Bypass the frontend limits intentionally: the helper must never enter
    // its zero-argument native dialog or allocate an unbounded table.
    for(const auto size:QList<QSize>{{0,2},{33,1},{32,32}}) {
      const auto n=rejected.size();const auto intent=quint64(500+n);
      native.insertTable(size.height(),size.width(),"",0,91,intent);
      QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);QTRY_COMPARE(unchanged.size(),n+1);
      QCOMPARE(unchanged.last()[0].toULongLong(),quint64(91));QCOMPARE(unchanged.last()[1].toULongLong(),intent);
    }
    auto n=rejected.size();native.insertTable(2,2,"",0,90,600);QCOMPARE(rejected.size(),n+1);QCOMPARE(unchanged.last()[0].toULongLong(),quint64(90));
    // The worker's composition gate is independent of the GUI cursor cache.
    native.composition(LOK_EXT_TEXTINPUT,{});n=rejected.size();native.insertTable(2,2,"",0,91,601);
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);native.composition(LOK_EXT_TEXTINPUT_END,{});
    const auto after=work.path()+"/table rejected-before-dispatch.odt";
    native.save(after,700);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[2].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),source,after});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(after,evidence+"/table-native-rejected.odt"));QFile result(evidence+"/native-boundary-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());}
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void tableNativeCellContextRejection() {
    const auto source=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/table-cell-context-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),callbacks(&native,&lm::LibreOfficeEngine::callback),context(&native,&lm::LibreOfficeEngine::textContext),replacement(&native,&lm::LibreOfficeEngine::replacementResult),rejected(&native,&lm::LibreOfficeEngine::tableInsertionRejected),structureRejected(&native,&lm::LibreOfficeEngine::tableStructureRejected),unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),pasteResults(&native,&lm::LibreOfficeEngine::pasteResult),saved(&native,&lm::LibreOfficeEngine::saved),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    const auto paragraph=[&]{return context.isEmpty()?QJsonObject():QJsonDocument::fromJson(context.last()[1].toByteArray()).object();};
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<callbacks.size();++i)if(callbacks[i][1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT && QJsonDocument::fromJson(callbacks[i][2].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto key=[&](int code){native.key(LOK_KEYEVENT_KEYINPUT,0,code);native.key(LOK_KEYEVENT_KEYUP,0,code);};
    native.open(source,77);QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    auto from=callbacks.size();native.command(".uno:GoToEndOfDoc",{});QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("Beta 字体测试。"));
    from=callbacks.size();native.insertTable(2,2,"Beta 字体测试。",10,77,900);QTRY_VERIFY(receipt(".uno:InsertTable",from));
    const auto blank=work.path()+"/cell-context blank.odt",filled=work.path()+"/cell-context filled.odt";
    native.save(blank,901);QTRY_COMPARE(saved.size(),1);QVERIFY(saved.last()[2].toBool());
    from=callbacks.size();native.command(".uno:Undo",{});QTRY_VERIFY(receipt(".uno:Undo",from));from=callbacks.size();native.command(".uno:Redo",{});QTRY_VERIFY(receipt(".uno:Redo",from));
    native.paste(QStringLiteral("A1 中文").toUtf8(),"text/plain;charset=utf-8",77,910);QTRY_COMPARE(pasteResults.size(),1);QVERIFY(pasteResults.last()[2].toBool() && pasteResults.last()[3].toString().isEmpty());QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("A1 中文"));
    key(1282);native.paste("B1 value","text/plain;charset=utf-8",77,911);QTRY_COMPARE(pasteResults.size(),2);QVERIFY(pasteResults.last()[2].toBool());QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("B1 value"));
    const auto stalePaste=unchanged.size();native.paste("STALE","text/plain;charset=utf-8",76,912);QCOMPARE(unchanged.size(),stalePaste+1);QCOMPARE(unchanged.last()[0].toULongLong(),quint64(76));QCOMPARE(unchanged.last()[1].toULongLong(),quint64(912));QCOMPARE(pasteResults.size(),2);QCOMPARE(paragraph()["content"].toString(),QStringLiteral("B1 value"));
    key(1282|0x1000);key(1029);QTRY_VERIFY(!context.isEmpty() && !paragraph().contains("content") && context.last()[2].toInt()==-1);
    // Bypass the GUI intentionally. Native cache can still claim B1/offset5
    // while the cursor is in A1. Both worker mutations must reject it.
    native.replaceTextContext("B1 value",5,-1,1,"BAD",990);QTRY_COMPARE(replacement.size(),1);QVERIFY(replacement.last()[1].toString().contains("unavailable"));
    native.insertTable(2,2,"B1 value",5,77,991);QTRY_COMPARE(rejected.size(),1);QVERIFY(rejected.last()[1].toString().contains("available"));
    QTRY_VERIFY(unchanged.size()>=2);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(991));
    // Even a known enabled native row command must not use this stale cell.
    QTRY_VERIFY(([&]{for(const auto &c:callbacks)if(c[1].toInt()==LOK_CALLBACK_STATE_CHANGED && c[2].toByteArray()==".uno:InsertRowsAfter=enabled")return true;return false;})());
    native.tableStructure(".uno:InsertRowsAfter","B1 value",5,77,993);QTRY_COMPARE(structureRejected.size(),1);
    QVERIFY(structureRejected.last()[2].toString().contains("available"));QTRY_VERIFY(unchanged.size()>=3);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(993));
    // An explicit native selection, unlike a caret-only event, refreshes the
    // real cell paragraph. It must still contain the unmodified A1 text.
    key(1028);key(1029|0x1000);QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("A1 中文"));
    key(1028);key(1282);key(1029|0x1000);QTRY_COMPARE(paragraph()["content"].toString(),QStringLiteral("B1 value"));key(1028);
    native.save(filled,992);QTRY_COMPARE(saved.size(),2);QVERIFY(saved.last()[2].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),source,blank,filled});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{blank,filled})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile check(evidence+"/cell-context-odf-check.json");QVERIFY(check.open(QIODevice::WriteOnly));check.write(oracle.readAllStandardOutput());
      QJsonArray events;for(const auto &event:callbacks){const int type=event[1].toInt();if(type==LOK_CALLBACK_A11Y_FOCUS_CHANGED || type==LOK_CALLBACK_A11Y_CARET_CHANGED || type==LOK_CALLBACK_A11Y_TEXT_SELECTION_CHANGED || type==LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED)events.append(QJsonObject{{"type",type},{"payload",QJsonDocument::fromJson(event[2].toByteArray()).object()}});}
      QFile trace(evidence+"/cell-context-callbacks.json");QVERIFY(trace.open(QIODevice::WriteOnly));trace.write(QJsonDocument(events).toJson());
    }
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void tableInsertionApiWorkflow() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt"),source=work.path()+"/table source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/table-api-profile";
    lm::DocumentSession owned(config);
    QSignalSpy rejected(&owned,&lm::DocumentSession::tableInsertionRejected),results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved);
    const auto bytes=[](const QString &path){QFile f(path);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    QVERIFY(!owned.insertTable(2,2,owned.documentEpoch()));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("unavailable"));
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    const auto epoch=owned.documentEpoch();
    for(const auto size:QList<QSize>{{0,2},{2,0},{-1,2},{2,-1},{33,1},{1,33},{32,32},{257,1},{65536,1},{INT_MAX,INT_MAX}}) {
      QVERIFY(!owned.insertTable(size.height(),size.width(),epoch));QVERIFY(!owned.dirty());QCOMPARE(bytes(source),original);
    }
    QVERIFY(!owned.insertTable(2,2,epoch-1));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("document changed"));
    owned.command(".uno:SelectAll");QTRY_VERIFY(owned.textSelectionValid() && owned.anchorPosition()!=owned.cursorPosition());
    QVERIFY(!owned.tableInsertionAvailable() && !owned.insertTable(2,2,epoch));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("without a selection"));
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    int from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    QTRY_VERIFY(owned.tableInsertionAvailable() && owned.surroundingText()==QStringLiteral("Beta 字体测试。") && owned.cursorPosition()==owned.surroundingText().size());
    from=results.size();QVERIFY(owned.insertTable(2,2,owned.documentEpoch()));QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable",from),10000);
    QJsonObject inserted;for(int i=from;i<results.size();++i){auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r["commandName"]==QString(".uno:InsertTable"))inserted=r;}
    // This pinned native handler returns Void false even when it inserts.
    QCOMPARE(inserted["result"].toObject()["type"].toString(),QString("void"));QCOMPARE(inserted["success"],QJsonValue(false));
    QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    const auto insertedPath=work.path()+"/table inserted.odt",undoPath=work.path()+"/table undo.odt",redoPath=work.path()+"/table redo.odt",filledPath=work.path()+"/table filled.odt",reopenPath=work.path()+"/table reopened.odt",minimumPath=work.path()+"/table minimum.odt",maximumPath=work.path()+"/table maximum.odt";
    const auto saveTo=[&](const QString &path){owned.save(QUrl::fromLocalFile(path));};
    auto n=saved.size();saveTo(insertedPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());QCOMPARE(bytes(source),original);
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(".uno:Undo",from));n=saved.size();saveTo(undoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(".uno:Redo",from));n=saved.size();saveTo(redoPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.paste("A1 中文");QTRY_VERIFY(owned.surroundingText()==QStringLiteral("A1 中文"));
    from=results.size();owned.command(".uno:JumpToNextCell");QTRY_VERIFY(receipt(".uno:JumpToNextCell",from));owned.paste("B1 value");QTRY_VERIFY(owned.surroundingText()==QStringLiteral("B1 value"));
    n=saved.size();saveTo(filledPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());owned.open(QUrl::fromLocalFile(filledPath));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();saveTo(reopenPath);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    for(const auto &pair:QList<QPair<QSize,QString>>{{QSize(1,1),minimumPath},{QSize(8,32),maximumPath}}) {
      owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
      from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));QTRY_VERIFY(owned.cursorPosition()==owned.surroundingText().size() && owned.surroundingText()==QStringLiteral("Beta 字体测试。"));
      from=results.size();QVERIFY(owned.insertTable(pair.first.height(),pair.first.width(),owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
      n=saved.size();saveTo(pair.second);QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    }
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),fixture,insertedPath,undoPath,redoPath,filledPath,reopenPath,minimumPath,maximumPath});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,insertedPath,undoPath,redoPath,filledPath,reopenPath,minimumPath,maximumPath})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=dir.filePath("readonly mixed script.odt");const auto readonlyBytes=bytes(readonly);QVERIFY(!readonlyBytes.isEmpty());
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly() && !owned.tableInsertionAvailable());
    from=results.size();QVERIFY(!owned.insertTable(2,2,owned.documentEpoch()));QVERIFY(!owned.dirty());QVERIFY(owned.error().contains("read-only"));QCOMPARE(results.size(),from);QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void tableInsertionOptionsWorkflow() {
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto receipt=[](const QSignalSpy &results,const QString &name,int from){
      for(int i=from;i<results.size();++i)
        if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;
      return false;
    };
    struct Option { const char *mode; bool heading; bool dontSplit; };
    const QList<Option> options{{"heading-split",true,false},
                                {"heading-dontsplit",true,true},
                                {"no-heading-split",false,false},
                                {"no-heading-dontsplit",false,true}};
    QStringList oracle{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                       "--options",fixture};
    for(const auto &option:options) {
      const QString mode=QString::fromLatin1(option.mode);
      const auto source=work.path()+"/options "+mode+" source.odt";
      QVERIFY(QFile::copy(fixture,source));
      auto config=lm::RuntimeConfig::discover();
      config.profile=work.path()+"/options "+mode+" profile";
      lm::DocumentSession owned(config);
      QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved);
      owned.open(QUrl::fromLocalFile(source));
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
      auto from=results.size();owned.command(".uno:GoToEndOfDoc");
      QTRY_VERIFY(receipt(results,".uno:GoToEndOfDoc",from));
      QTRY_VERIFY(owned.tableInsertionAvailable());
      const auto epoch=owned.documentEpoch();
      QVERIFY(!owned.insertTableWithOptions(4,2,option.heading,option.dontSplit,epoch-1));
      QVERIFY(!owned.dirty());
      from=results.size();
      QVERIFY(owned.insertTableWithOptions(4,2,option.heading,option.dontSplit,epoch));
      QTRY_VERIFY_WITH_TIMEOUT(receipt(results,".uno:InsertTable",from),10000);
      QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
      const auto applied=work.path()+"/options "+mode+" applied.odt";
      auto saveCount=saved.size();owned.save(QUrl::fromLocalFile(applied));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
      oracle << mode+"="+applied;
      if(mode=="heading-dontsplit") {
        const auto undone=work.path()+"/options undo.odt";
        const auto redone=work.path()+"/options redo.odt";
        const auto reopened=work.path()+"/options reopened.odt";
        from=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(results,".uno:Undo",from));
        saveCount=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
        from=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(results,".uno:Redo",from));
        saveCount=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
        owned.close();QTRY_VERIFY(!owned.ready());owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
        saveCount=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveCount+1,10000);QVERIFY(saved.last()[0].toBool());
        oracle << "undo="+undone << mode+"="+redone << mode+"="+reopened;
      }
    }
    QProcess check;check.start(QStringLiteral(LM_PYTHON_EXECUTABLE),oracle);
    QVERIFY(check.waitForFinished(10000));QVERIFY2(check.exitCode()==0,check.readAllStandardError().constData());
    const auto readonly=dir.filePath("readonly mixed script.odt");
    QFile readonlyFile(readonly);QVERIFY(readonlyFile.open(QIODevice::ReadOnly));const auto original=readonlyFile.readAll();
    auto config=lm::RuntimeConfig::discover();config.profile=work.path()+"/options readonly profile";
    lm::DocumentSession readOnly(config);readOnly.open(QUrl::fromLocalFile(readonly),true);
    QTRY_VERIFY_WITH_TIMEOUT(readOnly.ready(),20000);QVERIFY(readOnly.readOnly());
    QVERIFY(!readOnly.insertTableWithOptions(4,2,true,true,readOnly.documentEpoch()));
    QVERIFY(!readOnly.dirty());QFile unchanged(readonly);QVERIFY(unchanged.open(QIODevice::ReadOnly));QCOMPARE(unchanged.readAll(),original);
  }
  void tableStructureWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<QString>("uno");
    QTest::addColumn<bool>("nonInitialCell");
    QTest::newRow("rows-before") << QString("rows-before") << QString(".uno:InsertRowsBefore") << false;
    QTest::newRow("rows-before-b2") << QString("rows-before-b2") << QString(".uno:InsertRowsBefore") << true;
    QTest::newRow("rows-after") << QString("rows-after") << QString(".uno:InsertRowsAfter") << false;
    QTest::newRow("rows-after-b2") << QString("rows-after-b2") << QString(".uno:InsertRowsAfter") << true;
    QTest::newRow("columns-before") << QString("columns-before") << QString(".uno:InsertColumnsBefore") << false;
    QTest::newRow("columns-before-b2") << QString("columns-before-b2") << QString(".uno:InsertColumnsBefore") << true;
    QTest::newRow("columns-after") << QString("columns-after") << QString(".uno:InsertColumnsAfter") << false;
    QTest::newRow("columns-after-b2") << QString("columns-after-b2") << QString(".uno:InsertColumnsAfter") << true;
  }
  void tableStructureWorkflow() {
    QFETCH(QString,mode); QFETCH(QString,uno); QFETCH(bool,nonInitialCell);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/structure "+mode;
    const auto source=prefix+" source 中文.odt";QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved),rejected(&owned,&lm::DocumentSession::tableStructureRejected),states(&owned,&lm::DocumentSession::commandState);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto key=[&](int code){owned.key(LOK_KEYEVENT_KEYINPUT,0,code);owned.key(LOK_KEYEVENT_KEYUP,0,code);};
    QVERIFY(!owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    QTRY_VERIFY(([&]{for(const auto &s:states)if(s[0]==uno && s[1]==QString("disabled"))return true;return false;})());
    QVERIFY(!owned.tableStructureAvailable(uno) && !owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());
    auto n=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));
    QTRY_VERIFY(owned.surroundingText()==QStringLiteral("Beta 字体测试。") && owned.tableInsertionAvailable());
    n=results.size();QVERIFY(owned.insertTable(2,2,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",n));
    owned.paste("A1 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));
    key(1282);owned.paste("B1 value");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B1 value"));
    key(1282|0x1000);key(1028);key(1029|0x1000);
    QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));key(1028);
    if(nonInitialCell) {
      // Real native navigation into the second row; multiline A2 is not a
      // synthetic selection snapshot and must survive structural edits.
      key(1282);key(1282);owned.paste("A2 first\nA2 second");
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A2 second"));
      key(1282);owned.paste("B2 value");
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B2 value"));
      key(1028);key(1029|0x1000);
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B2 value"));key(1028);
    }
    QTRY_VERIFY(owned.tableStructureAvailable(uno));
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QTRY_VERIFY(owned.tableStructureAvailable(uno));
    auto from=results.size();QVERIFY(!owned.tableStructure(uno,owned.documentEpoch()-1));QVERIFY(!owned.dirty());
    QVERIFY(!owned.tableStructure(".uno:MergeCells",owned.documentEpoch()));QVERIFY(!owned.dirty());
    owned.command(uno,R"({"Count":{"type":"long","value":5}})");QVERIFY(!owned.dirty());QCOMPARE(results.size(),from);
    owned.open(QUrl::fromLocalFile(baseline));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    // Reopening is not proof of a fresh collapsed native paragraph. Exercise
    // explicit navigation/selection like a user; never synthesize the cache.
    // Saved documents initially focus their body paragraph. The official
    // JumpToNextTable command enters a table; GoToStartOfTable only works
    // once already inside it (and otherwise leaves the body cursor unchanged).
    n=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    key(1028);key(1029|0x1000);QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));key(1028);
    if(nonInitialCell) {
      key(1282);key(1282);key(1282);key(1028);key(1029|0x1000);
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B2 value"));key(1028);
    }
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno),10000);
    from=results.size();QVERIFY(owned.tableStructure(uno,owned.documentEpoch()));
    QVERIFY(!owned.tableStructureAvailable(uno) && !owned.tableStructure(uno,owned.documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(uno,from),10000);QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    n=saved.size();owned.save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(".uno:Undo",from));
    n=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(".uno:Redo",from));
    n=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());QVERIFY(!owned.tableStructureAvailable(uno));
    owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--structure",mode,fixture,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/structure-"+mode+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    const auto readonly=QFileInfo(fixture).dir().filePath("readonly mixed script.odt");
    const auto readonlyBytes=bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly());
    // Even a stale enabled callback cannot override the actual readonly gate.
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,uno),Q_ARG(QString,QString("enabled")));
    QVERIFY(!owned.tableStructureAvailable(uno) && !owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void tableDeleteWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<QString>("uno");
    QTest::addColumn<bool>("nonInitialCell");
    QTest::newRow("delete-rows") << QString("delete-rows") << QString(".uno:DeleteRows") << false;
    QTest::newRow("delete-rows-b2") << QString("delete-rows-b2") << QString(".uno:DeleteRows") << true;
    QTest::newRow("delete-columns") << QString("delete-columns") << QString(".uno:DeleteColumns") << false;
    QTest::newRow("delete-columns-b2") << QString("delete-columns-b2") << QString(".uno:DeleteColumns") << true;
    QTest::newRow("delete-table") << QString("delete-table") << QString(".uno:DeleteTable") << false;
    QTest::newRow("delete-last-row") << QString("delete-last-row") << QString(".uno:DeleteRows") << false;
    QTest::newRow("delete-last-column") << QString("delete-last-column") << QString(".uno:DeleteColumns") << false;
  }
  void tableDeleteWorkflow() {
    QFETCH(QString,mode); QFETCH(QString,uno); QFETCH(bool,nonInitialCell);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/delete "+mode;
    const auto source=prefix+" source 中文.odt";QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved),rejected(&owned,&lm::DocumentSession::tableStructureRejected),states(&owned,&lm::DocumentSession::commandState);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto key=[&](int code){owned.key(LOK_KEYEVENT_KEYINPUT,0,code);owned.key(LOK_KEYEVENT_KEYUP,0,code);};
    QVERIFY(!owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    QTRY_VERIFY(([&]{for(const auto &s:states)if(s[0]==uno && s[1]==QString("disabled"))return true;return false;})());
    QVERIFY(!owned.tableStructureAvailable(uno) && !owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());
    auto n=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",n));
    QTRY_VERIFY(owned.surroundingText()==QStringLiteral("Beta 字体测试。") && owned.tableInsertionAvailable());
    n=results.size();QVERIFY(owned.insertTable(mode=="delete-last-row" ? 1 : 2,mode=="delete-last-column" ? 1 : 2,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",n));
    owned.paste("A1 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));
    key(1282);owned.paste("B1 value");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B1 value"));
    key(1282|0x1000);key(1028);key(1029|0x1000);
    QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));key(1028);
    if(nonInitialCell) {
      // Real native navigation into the second row; multiline A2 is not a
      // synthetic selection snapshot and must survive structural edits.
      key(1282);key(1282);owned.paste("A2 first\nA2 second");
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A2 second"));
      key(1282);owned.paste("B2 value");
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B2 value"));
      key(1028);key(1029|0x1000);
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B2 value"));key(1028);
    }
    QTRY_VERIFY(owned.tableStructureAvailable(uno));
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QTRY_VERIFY(owned.tableStructureAvailable(uno));
    auto from=results.size();QVERIFY(!owned.tableStructure(uno,owned.documentEpoch()-1));QVERIFY(!owned.dirty());
    QVERIFY(!owned.tableStructure(".uno:MergeCells",owned.documentEpoch()));QVERIFY(!owned.dirty());
    owned.command(uno,R"({"Count":{"type":"long","value":5}})");QVERIFY(!owned.dirty());QCOMPARE(results.size(),from);
    owned.open(QUrl::fromLocalFile(baseline));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    // Reopening is not proof of a fresh collapsed native paragraph. Exercise
    // explicit navigation/selection like a user; never synthesize the cache.
    // Saved documents initially focus their body paragraph. The official
    // JumpToNextTable command enters a table; GoToStartOfTable only works
    // once already inside it (and otherwise leaves the body cursor unchanged).
    n=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    key(1028);key(1029|0x1000);QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));key(1028);
    if(nonInitialCell) {
      key(1282);key(1282);key(1282);key(1028);key(1029|0x1000);
      QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B2 value"));key(1028);
    }
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno),10000);
    from=results.size();QVERIFY(owned.tableStructure(uno,owned.documentEpoch()));
    QVERIFY(!owned.tableStructureAvailable(uno) && !owned.tableStructure(uno,owned.documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(uno,from),10000);QTRY_VERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QJsonObject nativeResult;for(int i=from;i<results.size();++i){const auto result=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(result["commandName"]==uno)nativeResult=result;}
    // Native wasModified is the pre-dispatch snapshot: baseline is clean,
    // but this action has changed the document (ModifiedStatus + ODF below).
    QCOMPARE(nativeResult["wasModified"],QJsonValue(false));
    if(nativeResult["success"]==QJsonValue(false))
      QCOMPARE(owned.error(),QStringLiteral("Table action completion was not confirmed. Check the result before saving; unsaved changes remain protected."));
    else QVERIFY(owned.error().isEmpty());
    n=saved.size();owned.save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY(receipt(".uno:Undo",from));
    n=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY(receipt(".uno:Redo",from));
    n=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());QVERIFY(!owned.tableStructureAvailable(uno));
    owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--delete",mode,fixture,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/delete-"+mode+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    const auto readonly=prefix+" readonly table.odt";
    QProcess readonlyCopy;readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes=bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);QVERIFY(owned.readOnly());
    from=results.size();owned.command(".uno:JumpToNextTable",R"({"Unknown":{"type":"long","value":1}})");QCOMPARE(results.size(),from);QVERIFY(!owned.dirty());
    owned.command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",from));QVERIFY(!owned.dirty());
    QTRY_VERIFY(([&]{for(const auto &s:states)if(s[0]==uno && s[1]==QString("disabled"))return true;return false;})());
    // Even a stale enabled callback cannot override the actual readonly gate.
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,uno),Q_ARG(QString,QString("enabled")));
    QVERIFY(!owned.tableStructureAvailable(uno) && !owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(!owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void selectTableWorkflow() {
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/select table",source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved),
        selected(&owned,&lm::DocumentSession::tableSelectionFinished),states(&owned,&lm::DocumentSession::commandState);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto state=[&](const QString &uno){QString value;for(const auto &item:states)if(item[0].toString()==uno)value=item[1].toString();return value;};
    const auto key=[&](int code){owned.key(LOK_KEYEVENT_KEYINPUT,0,code);owned.key(LOK_KEYEVENT_KEYUP,0,code);};
    const auto enterTable=[&] {
      auto from=results.size();owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableSelectionAvailable(),10000);
    };
    QVERIFY(!owned.selectTable(owned.documentEpoch()));QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    auto from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    QTRY_VERIFY(owned.tableInsertionAvailable());
    from=results.size();QVERIFY(owned.insertTable(2,2,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));
    owned.paste("A1 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));
    key(1282);owned.paste("B1 value");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B1 value"));
    const auto baseline=prefix+" baseline.odt",controlSave=prefix+" control.odt",
        selectedSave=prefix+" selected.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    owned.close();QTRY_VERIFY(!owned.ready());
    // LibreOffice may normalize generated equal-width table columns the first
    // time a saved document is reopened and saved again. Compare the selected
    // document with an independent no-selection document that has undergone
    // the same load/save cycle, so an exact content.xml mismatch remains a
    // selection-side data-integrity failure rather than a format-normalization
    // false positive.
    auto controlConfig=config;controlConfig.profile=prefix+" control profile";
    lm::DocumentSession control(controlConfig);QSignalSpy controlSaved(&control,&lm::DocumentSession::saved);
    control.open(QUrl::fromLocalFile(baseline));QTRY_VERIFY_WITH_TIMEOUT(control.ready(),20000);
    control.save(QUrl::fromLocalFile(controlSave));QTRY_COMPARE_WITH_TIMEOUT(controlSaved.size(),1,10000);
    QVERIFY(controlSaved.last()[0].toBool() && !control.dirty());control.close();QTRY_VERIFY(!control.ready());
    owned.open(QUrl::fromLocalFile(baseline));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    QTRY_COMPARE(state(".uno:Undo"),QStringLiteral("disabled"));
    QTRY_COMPARE(state(".uno:Redo"),QStringLiteral("disabled"));
    QVERIFY(!owned.selectTable(owned.documentEpoch()-1));QVERIFY(!owned.dirty());
    auto selectionResult=selected.size();QVERIFY(owned.selectTable(owned.documentEpoch()));
    QVERIFY(owned.tableSelectionPending() && !owned.tableSelectionAvailable());
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),selectionResult+1,10000);
    QVERIFY(selected.last()[2].toBool() && selected.last()[3].toString().isEmpty());
    QVERIFY(!owned.tableSelectionPending() && !owned.tableSelectionAvailable() && !owned.dirty());
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty(),10000);QVERIFY(!receipt(".uno:Undo",from));
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty(),10000);QVERIFY(!receipt(".uno:Redo",from));
    auto saveFrom=saved.size();owned.save(QUrl::fromLocalFile(selectedSave));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveFrom+1,10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      QVERIFY(QFile::copy(baseline,evidence+"/select-baseline.odt"));
      QVERIFY(QFile::copy(controlSave,evidence+"/select-control.odt"));
      QVERIFY(QFile::copy(selectedSave,evidence+"/select-applied.odt"));
    }
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_selection_preservation.py"),controlSave,selectedSave});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";
    QProcess readonlyCopy;readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes=bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(),20000);enterTable();
    selectionResult=selected.size();QVERIFY(owned.selectTable(owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),selectionResult+1,10000);
    QVERIFY(selected.last()[2].toBool() && !owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void selectCellRowColumnWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("uno");
    QTest::addColumn<QString>("normalText");
    QTest::addColumn<QString>("readonlyText");
    QTest::newRow("cell") << QString("cell") << QString(".uno:EntireCell")
        << QString("B1 value\n") << QString("A1 中文\n");
    QTest::newRow("row") << QString("row") << QString(".uno:EntireRow")
        << QString("A1 中文\tB1 value\n") << QString("A1 中文\tB1 value\n");
    QTest::newRow("column") << QString("column") << QString(".uno:EntireColumn")
        << QString("B1 value\nB2 lower\n") << QString("A1 中文\nA2 lower\n");
  }
  void selectCellRowColumnWorkflow() {
    QFETCH(QString,mode);QFETCH(QString,uno);QFETCH(QString,normalText);QFETCH(QString,readonlyText);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/select "+mode,source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved),
        selected(&owned,&lm::DocumentSession::tableSelectionFinished),selection(&owned,&lm::DocumentSession::selectionReady),
        states(&owned,&lm::DocumentSession::commandState);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto state=[&](const QString &name){QString value;for(const auto &item:states)if(item[0].toString()==name)value=item[1].toString();return value;};
    const auto key=[&](int code){owned.key(LOK_KEYEVENT_KEYINPUT,0,code);owned.key(LOK_KEYEVENT_KEYUP,0,code);};
    const auto enterTable=[&] {
      const auto from=results.size();owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableSelectionAvailable(),10000);
    };
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    auto from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    QTRY_VERIFY(owned.tableInsertionAvailable());
    from=results.size();QVERIFY(owned.insertTable(2,2,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));
    owned.paste("A1 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));
    key(1282);owned.paste("B1 value");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B1 value"));
    key(1282);owned.paste("A2 lower");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A2 lower"));
    key(1282);owned.paste("B2 lower");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B2 lower"));
    const auto baseline=prefix+" baseline.odt",control=prefix+" control.odt",applied=prefix+" applied.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    // Unsupported identities and parameterized raw commands fail closed while
    // preserving the still-current cell context.
    QVERIFY(!owned.selectTableSelection(".uno:SelectRows",owned.documentEpoch()));
    owned.command(uno,"{}");QVERIFY(!owned.dirty() && owned.tableSelectionAvailable());
    owned.save(QUrl::fromLocalFile(control));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000);QVERIFY(saved.last()[0].toBool());
    key(1282);QTRY_COMPARE(owned.surroundingText(),QStringLiteral("B1 value"));
    QVERIFY(!owned.selectTableSelection(uno,owned.documentEpoch()-1));
    const auto selectedFrom=selected.size();QVERIFY(owned.selectTableSelection(uno,owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),selectedFrom+1,10000);
    QVERIFY(selected.last()[2].toBool() && selected.last()[3].toString().isEmpty());
    QVERIFY(!owned.tableSelectionAvailable() && !owned.dirty());
    const auto selectionFrom=selection.size();owned.requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selection.size(),selectionFrom+1,10000);QCOMPARE(selection.last()[0].toString(),normalText);
    QTRY_COMPARE(state(".uno:Undo"),QStringLiteral("disabled"));
    QTRY_COMPARE(state(".uno:Redo"),QStringLiteral("disabled"));
    const auto saveFrom=saved.size();owned.save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saveFrom+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_selection_preservation.py"),control,applied});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes=bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(),20000);enterTable();
    const auto readonlyFrom=selected.size();QVERIFY(owned.selectTableSelection(uno,owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),readonlyFrom+1,10000);QVERIFY(selected.last()[2].toBool());
    const auto readonlySelection=selection.size();owned.requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selection.size(),readonlySelection+1,10000);QCOMPARE(selection.last()[0].toString(),readonlyText);
    QVERIFY(!owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void splitTableCellWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("horizontal");
    QTest::addColumn<bool>("proportional");
    QTest::newRow("horizontal") << QString("horizontal") << true << false;
    QTest::newRow("vertical") << QString("vertical") << false << false;
    QTest::newRow("horizontal-proportional")
        << QString("horizontal-proportional") << true << true;
  }
  void splitTableCellWorkflow() {
    QFETCH(QString,mode);QFETCH(bool,horizontal);QFETCH(bool,proportional);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/split "+mode,source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),saved(&owned,&lm::DocumentSession::saved),
        split(&owned,&lm::DocumentSession::splitTableCellFinished),states(&owned,&lm::DocumentSession::commandState);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto enterTable=[&] {
      const auto stateFrom=states.size();
      owned.key(LOK_KEYEVENT_KEYINPUT,0,1029|0x2000);
      owned.key(LOK_KEYEVENT_KEYUP,0,1029|0x2000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration()==0,10000);
      QTRY_VERIFY_WITH_TIMEOUT(([&]{for(int i=stateFrom;i<states.size();++i)if(states[i][0].toString()==".uno:SplitCell" && states[i][1].toString()=="disabled")return true;return false;})(),10000);
      const auto from=results.size();owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration()>0,10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableInsertionAvailable(),10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.splitTableCellAvailable(),10000);
      QVERIFY(owned.tableContextGeneration()>0);
    };
    QVERIFY(!owned.splitTableCell(2,horizontal,proportional,owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY2_WITH_TIMEOUT(owned.ready(), qPrintable(owned.error()), 20000);
    QTRY_VERIFY2_WITH_TIMEOUT(
        owned.tableInsertionAvailable(),
        qPrintable(QString("readOnly=%1 recovery=%2 splitPending=%3 error=%4")
                       .arg(owned.readOnly()).arg(owned.recoveryRequired())
                       .arg(owned.splitTableCellPending()).arg(owned.error())),
        20000);
    auto from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    from=results.size();QVERIFY(owned.insertTable(1,1,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));
    owned.paste("A1 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("A1 中文"));
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    const auto epoch=owned.documentEpoch(),generation=owned.tableContextGeneration();
    QVERIFY(!owned.splitTableCell(1,horizontal,proportional,epoch,generation));
    QVERIFY(!owned.splitTableCell(21,horizontal,proportional,epoch,generation));
    QVERIFY(!owned.splitTableCell(2,false,true,epoch,generation));
    QVERIFY(!owned.splitTableCell(2,horizontal,proportional,epoch-1,generation));
    QVERIFY(!owned.splitTableCell(2,horizontal,proportional,epoch,generation+1));
    QVERIFY(!owned.dirty());
    from=results.size();owned.command(".uno:SplitCell",R"({"Amount":{"type":"long","value":2},"Horizontal":{"type":"boolean","value":true},"Proportional":{"type":"boolean","value":false}})");
    QCOMPARE(results.size(),from);QVERIFY(!owned.dirty());
    const auto requestEpoch=owned.documentEpoch(),requestGeneration=owned.tableContextGeneration();
    const auto splitFrom=split.size();
    QVERIFY(owned.splitTableCell(2,horizontal,proportional,requestEpoch,requestGeneration));
    QVERIFY(owned.splitTableCellPending() && !owned.splitTableCellAvailable() && owned.dirty());
    QTRY_COMPARE_WITH_TIMEOUT(split.size(),splitFrom+1,10000);
    QCOMPARE(split.last()[0].toULongLong(),requestEpoch);
    QCOMPARE(split.last()[1].toULongLong(),requestGeneration);
    QCOMPARE(split.last()[2].toInt(),2);
    QCOMPARE(split.last()[3].toBool(),horizontal);
    QCOMPARE(split.last()[4].toBool(),proportional);
    QVERIFY(split.last()[5].toBool());QVERIFY(split.last()[6].toString().isEmpty());
    QVERIFY(!owned.splitTableCellPending() && owned.dirty() && !owned.dirtyStateUnknown());
    auto n=saved.size();owned.save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.open(QUrl::fromLocalFile(redone),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--split",mode,"2",fixture,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/split-"+mode+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes=bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(),20000);
    from=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!owned.splitTableCellAvailable());
    QVERIFY(!owned.splitTableCell(2,horizontal,proportional,owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void splitTableWorkflow_data() {
    QTest::addColumn<QString>("name");
    QTest::addColumn<int>("mode");
    QTest::newRow("border-copy") << "border-copy" << 1;
    QTest::newRow("content-copy") << "content-copy" << 2;
    QTest::newRow("box-attr-copy") << "box-attr-copy" << 3;
    QTest::newRow("box-attr-all-copy") << "box-attr-all-copy" << 4;
  }
  void splitTableWorkflow() {
    QFETCH(QString, name);
    QFETCH(int, mode);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = fixtureDir.filePath("table split validation.odt");
    const auto readonlyFixture =
        fixtureDir.filePath("readonly table split.odt");
    const auto prefix = work.path() + "/split-table-" + name;
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undone.odt";
    const auto redone = prefix + " redone.odt";
    const auto reopened = prefix + " reopened.odt";
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, baseline));

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        split(&owned, &lm::DocumentSession::splitTableFinished),
        states(&owned, &lm::DocumentSession::commandState);
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == uno)
          return true;
      return false;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto moveToRow2 = [&]() {
      const auto from = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0, 10000);
      QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(), QStringLiteral("H1"),
                                10000);
      QVERIFY(!owned.splitTableAvailable());
      const int cmdFrom = results.size();
      owned.command(".uno:SplitTable");
      QTest::qWait(40);
      QCOMPARE(results.size(), cmdFrom);
      QVERIFY(!owned.dirty());
      key(1024);
      QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(), QStringLiteral("R1C1"),
                                10000);
      key(1024);
      QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(),
                                QStringLiteral("R2C1 中文"), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.splitTableAvailable(), 10000);
    };

    // Closed session rejects cleanly without dirtying.
    QVERIFY(!owned.splitTable(mode, owned.documentEpoch(),
                              owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());

    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY2_WITH_TIMEOUT(owned.ready(), qPrintable(owned.error()), 20000);
    // Outside table: disabled and rejected.
    QVERIFY(!owned.splitTableAvailable());
    QVERIFY(!owned.splitTable(mode, owned.documentEpoch(),
                              owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());

    moveToRow2();
    const auto epoch = owned.documentEpoch();
    const auto generation = owned.tableContextGeneration();
    for (int invalid : {-1, 0, 5})
      QVERIFY(!owned.splitTable(invalid, epoch, generation));
    QVERIFY(!owned.splitTable(mode, epoch - 1, generation));
    QVERIFY(!owned.splitTable(mode, epoch, generation + 1));
    QVERIFY(!owned.splitTable(mode, epoch, 0));
    const int rawFrom = results.size();
    owned.command(".uno:SplitTable",
                  R"({"Type":{"type":"unsigned short","value":1}})");
    QCOMPARE(results.size(), rawFrom);
    QVERIFY(!owned.dirty());

    // Execute typed Split Table, Undo, Redo, Save, and Reopen.
    const auto splitFrom = split.size();
    QVERIFY(owned.splitTable(mode, epoch, generation));
    QVERIFY(owned.splitTablePending() && !owned.splitTableAvailable() &&
            owned.dirty());
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), splitFrom + 1, 15000);
    QCOMPARE(split.last()[0].toULongLong(), epoch);
    QCOMPARE(split.last()[1].toULongLong(), generation);
    QCOMPARE(split.last()[2].toInt(), mode);
    QVERIFY2(split.last()[3].toBool(),
             qPrintable(split.last()[4].toString()));
    QVERIFY(split.last()[4].toString().isEmpty());
    QVERIFY(!owned.splitTablePending() && owned.dirty() &&
            !owned.dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() != 0 &&
                                 owned.tableContextGeneration() != generation,
                             10000);

    auto from = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    QTRY_VERIFY(!owned.dirty());
    from = results.size();
    owned.command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    QTRY_VERIFY(owned.dirty());

    auto n = saved.size();
    owned.save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

    from = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    QTRY_VERIFY(owned.dirty());
    n = saved.size();
    owned.save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
    QVERIFY(saved.last()[0].toBool());

    from = results.size();
    owned.command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    n = saved.size();
    owned.save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
    QVERIFY(saved.last()[0].toBool());

    owned.open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    n = saved.size();
    owned.save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_split_table.py"),
         QStringLiteral("--mode"), QString::number(mode), fixture, baseline,
         applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    QCOMPARE(bytes(source), original);

    if (mode == 1 || mode == 2) {
      // Also verify byte-exact content.xml round-trip on a native InsertTable.
      const auto nativeBlank = prefix + " native-blank.odt";
      const auto nativeBefore = prefix + " native-before.odt";
      const auto nativeApplied = prefix + " native-applied.odt";
      const auto nativeUndone = prefix + " native-undone.odt";
      const auto nativeRedone = prefix + " native-redone.odt";
      const auto nativeReopened = prefix + " native-reopened.odt";
      QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                          nativeBlank));
      owned.open(QUrl::fromLocalFile(nativeBlank), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),
                               20000);
      from = results.size();
      owned.command(".uno:GoToEndOfDoc");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:GoToEndOfDoc", from), 10000);
      QTRY_VERIFY(owned.tableInsertionAvailable());
      from = results.size();
      QVERIFY(owned.insertTable(4, 2, owned.documentEpoch()));
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable", from), 10000);
      owned.paste("H1");
      key(1282);
      owned.paste("H2");
      key(1282);
      owned.paste("R1");
      key(1282);
      owned.paste("R1B");
      key(1282);
      owned.paste("R2");
      key(1282);
      owned.paste("R2B");
      key(1282);
      owned.paste("R3");
      key(1282);
      owned.paste("R3B");
      QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(), QStringLiteral("R3B"),
                                10000);
      n = saved.size();
      owned.save(QUrl::fromLocalFile(nativeBefore));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !owned.dirty());

      owned.open(QUrl::fromLocalFile(nativeBefore), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
      from = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
      key(1024);
      key(1024);
      QTRY_VERIFY_WITH_TIMEOUT(owned.splitTableAvailable(), 10000);
      n = saved.size();
      owned.save(QUrl::fromLocalFile(nativeBefore));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !owned.dirty());
      const auto nepoch = owned.documentEpoch();
      const auto ngen = owned.tableContextGeneration();
      const auto nsplitFrom = split.size();
      QVERIFY(owned.splitTable(mode, nepoch, ngen));
      QTRY_COMPARE_WITH_TIMEOUT(split.size(), nsplitFrom + 1, 15000);
      QVERIFY2(split.last()[3].toBool(),
               qPrintable(split.last()[4].toString()));
      n = saved.size();
      owned.save(QUrl::fromLocalFile(nativeApplied));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
      from = results.size();
      owned.command(".uno:Undo");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
      n = saved.size();
      owned.save(QUrl::fromLocalFile(nativeUndone));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
      from = results.size();
      owned.command(".uno:Redo");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
      n = saved.size();
      owned.save(QUrl::fromLocalFile(nativeRedone));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
      owned.open(QUrl::fromLocalFile(nativeRedone), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
      n = saved.size();
      owned.save(QUrl::fromLocalFile(nativeReopened));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);

      QProcess nativeOracle;
      nativeOracle.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_split_table.py"),
           QStringLiteral("--native-byte-exact"), QString::number(mode),
           nativeBefore, nativeApplied, nativeUndone, nativeRedone,
           nativeReopened});
      QVERIFY(nativeOracle.waitForFinished(10000));
      QVERIFY2(nativeOracle.exitCode() == 0,
               nativeOracle.readAllStandardError().constData());
    }


    // LoadReadonly rejects even with stale commandState("enabled") at row 2.
    const auto readonlyCopy = prefix + " readonly.odt";
    QVERIFY(QFile::copy(readonlyFixture, readonlyCopy));
    const auto readonlyBytes = bytes(readonlyCopy);
    owned.open(QUrl::fromLocalFile(readonlyCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    QSignalSpy found(&owned, &lm::DocumentSession::findFinished);
    QVERIFY(owned.findLiteral(QStringLiteral("R2C1 中文"), false, true,
                              owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    const QRectF cellRect = found.last()[4].toRectF();
    const QPoint cellPt(qRound(cellRect.center().x()),
                        qRound(cellRect.center().y()));
    owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, cellPt, 1, 1, 0);
    owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, cellPt, 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0 &&
                                 owned.surroundingText() ==
                                     QStringLiteral("R2C1 中文"),
                             10000);
    QMetaObject::invokeMethod(&owned, "commandState", Qt::DirectConnection,
                              Q_ARG(QString, QString(".uno:SplitTable")),
                              Q_ARG(QString, QString("enabled")));
    QVERIFY(!owned.splitTableAvailable());
    QVERIFY(!owned.splitTable(mode, owned.documentEpoch(),
                              owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonlyCopy), readonlyBytes);
  }
  void tableDistributeRowsContract() {
    QProcess selfTest;
    selfTest.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_distribute_rows.py"),
                    QStringLiteral("--self-test")});
    QVERIFY(selfTest.waitForFinished(10000));
    QVERIFY2(selfTest.exitCode() == 0,
             selfTest.readAllStandardError().constData());
    QVERIFY(lm::isTableDistributeRowsCommand(QStringLiteral(".uno:DistributeRows")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QStringLiteral(".uno:DistributeColumns")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QStringLiteral(".uno:MergeTable")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QStringLiteral(".uno:distributerows")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QString()));
    QVERIFY(lm::isTableDistributeColumnsCommand(QStringLiteral(".uno:DistributeColumns")));
    QVERIFY(lm::isTableMergeCommand(QStringLiteral(".uno:MergeTable")));
  }
  void tableDistributeRowsWorkflow() {
    const QDir fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const QString naturalFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows.odt"));
    const QString explicitFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows explicit.odt"));
    const QString oneRowFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows one-row.odt"));
    const QString readonlyFixture =
        fixtureDir.filePath(QStringLiteral("readonly table distribute rows.odt"));
    const QString protectedFixture =
        fixtureDir.filePath(QStringLiteral("protected table distribute rows.odt"));
    for (const QString &path : {naturalFixture, explicitFixture, oneRowFixture,
                                readonlyFixture, protectedFixture})
      QVERIFY2(QFileInfo(path).isFile(), qPrintable(path));

    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto runOracle = [](const QStringList &args) {
      QProcess oracle;
      oracle.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          QStringList{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_distribute_rows.py")} +
              args);
      QVERIFY(oracle.waitForFinished(15000));
      QVERIFY2(oracle.exitCode() == 0,
               (oracle.readAllStandardOutput() + "\n" +
                oracle.readAllStandardError())
                   .constData());
    };

    const QString prefix = work.path() + QStringLiteral("/distribute rows");
    const QString source = prefix + QStringLiteral(" source 中文.odt");
    QVERIFY(QFile::copy(naturalFixture, source));
    const QByteArray originalSource = bytes(source);

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + QStringLiteral(" profile");
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy saved(&owned, &lm::DocumentSession::saved);
    QSignalSpy distDone(&owned, &lm::DocumentSession::tableDistributeRowsFinished);
    QSignalSpy tableSelected(&owned, &lm::DocumentSession::tableSelectionFinished);
    QSignalSpy structureRejected(&owned, &lm::DocumentSession::tableStructureRejected);

    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == name)
          return true;
      return false;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto enterTable = [&]() {
      const int from = results.size();
      owned.command(QStringLiteral(".uno:JumpToNextTable"));
      QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:JumpToNextTable"), from),
                               10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0 &&
                                   owned.tableSelectionAvailable(),
                               10000);
    };
    const auto selectTyped = [&](const QString &uno) {
      const int selFrom = tableSelected.size();
      QVERIFY(owned.selectTableSelection(uno, owned.documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(tableSelected.size(), selFrom + 1, 10000);
      QVERIFY2(tableSelected.last()[1].toBool(),
               qPrintable(tableSelected.last()[2].toString()));
    };
    const auto saveFile = [&](const QString &path) {
      const int n = saved.size();
      owned.save(QUrl::fromLocalFile(path));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
      QVERIFY(saved.last()[0].toBool());
    };

    // 0. Action-only CommandRegistry contract & PARKED absence.
    auto *distCmd = commands.get(QStringLiteral("writer.tableDistributeRows"));
    QVERIFY(distCmd);
    QCOMPARE(distCmd->uno, QStringLiteral(".uno:DistributeRows"));
    QCOMPARE(distCmd->category, QStringLiteral("Table"));
    QVERIFY(distCmd->shortcut.isEmpty() && distCmd->arguments.isEmpty());
    QVERIFY(!distCmd->checkable && !distCmd->checked &&
            !distCmd->stateObserved && distCmd->value.isEmpty() &&
            !distCmd->enabled);
    QVERIFY(!commands.get(QStringLiteral("writer.tableDistributeColumns")));
    QVERIFY(!commands.get(QStringLiteral("writer.tableMergeTable")));
    QVERIFY(!owned.tableDistributeRowsAvailable());
    QVERIFY(!owned.distributeTableRows(owned.documentEpoch(), 1));
    QVERIFY(!owned.dirty());

    const auto verifyActionOnly = [&](bool expectedEnabled) {
      QCOMPARE(distCmd->enabled, expectedEnabled);
      QVERIFY(!distCmd->checkable && !distCmd->checked &&
              !distCmd->stateObserved && distCmd->value.isEmpty());
    };

    // 1. Natural asymmetric 3x2 table: outside-table, collapsed, EntireCell,
    //    EntireRow rejections + SelectTable + EntireColumn + repeated call.
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!owned.tableDistributeRowsAvailable());
    verifyActionOnly(false);
    QVERIFY(!owned.distributeTableRows(owned.documentEpoch(), 1));
    QVERIFY(!owned.dirty());

    // Synthetic commandState must never set stateObserved/checked or override availability.
    for (const QString &spoof : {QStringLiteral("enabled"),
                                 QStringLiteral("true"),
                                 QStringLiteral("disabled")}) {
      QMetaObject::invokeMethod(&owned, "commandState", Qt::DirectConnection,
                                Q_ARG(QString, QStringLiteral(".uno:DistributeRows")),
                                Q_ARG(QString, spoof));
      verifyActionOnly(false);
    }

    const QString baseline = prefix + QStringLiteral(" baseline.odt");
    const QString applied = prefix + QStringLiteral(" applied.odt");
    const QString undone = prefix + QStringLiteral(" undone.odt");
    const QString redone = prefix + QStringLiteral(" redone.odt");
    const QString reopened = prefix + QStringLiteral(" reopened.odt");
    saveFile(baseline);
    QVERIFY(!owned.dirty());

    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    // Collapsed cell in A1 -> disabled.
    QVERIFY(!owned.tableDistributeRowsAvailable());
    verifyActionOnly(false);
    QVERIFY(!owned.distributeTableRows(owned.documentEpoch(),
                                       owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());

    // EntireCell -> disabled (zero false-enabled).
    selectTyped(QStringLiteral(".uno:EntireCell"));
    QVERIFY(!owned.tableDistributeRowsAvailable());
    verifyActionOnly(false);
    QVERIFY(!owned.distributeTableRows(owned.documentEpoch(),
                                       owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());

    // Collapse and verify EntireRow -> disabled (zero false-enabled).
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:EntireRow"));
    QVERIFY(!owned.tableDistributeRowsAvailable());
    verifyActionOnly(false);
    QVERIFY(!owned.distributeTableRows(owned.documentEpoch(),
                                       owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());

    // Reopen clean baseline -> SelectTable -> trigger via CommandRegistry.
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();

    // (1a) Pointer S11 / non-left / Shift+DoubleClick / S13 single-cell drag
    //      regressions plus positive Shift+LeftClick multi-row verification.
    {
      QSignalSpy found(&owned, &lm::DocumentSession::findFinished);
      const auto locate = [&](const QString &needle) {
        const int before = found.size();
        const bool started =
            owned.findLiteral(needle, false, true, owned.documentEpoch());
        if (!started)
          return QRectF();
        QTest::qWait(0);
        QElapsedTimer timer;
        timer.start();
        while (found.size() < before + 1 && timer.elapsed() < 10000)
          QTest::qWait(20);
        if (found.size() < before + 1 || !found.last()[2].toBool())
          return QRectF();
        return found.last()[4].toRectF();
      };

      const QRectF a1Rect = locate(QStringLiteral("R1C1 line 1"));
      QVERIFY(!a1Rect.isEmpty());
      const QPoint ptA1(qRound(a1Rect.center().x()),
                        qRound(a1Rect.center().y()));

      const QRectF r2Rect = locate(QStringLiteral("R2C1 中文"));
      QVERIFY(!r2Rect.isEmpty());
      const QPoint ptR2C1(qRound(r2Rect.center().x()),
                          qRound(r2Rect.center().y()));

      const QRectF r3Rect = locate(QStringLiteral("R3C1"));
      QVERIFY(!r3Rect.isEmpty() && r3Rect.width() > 40.0);
      const QPoint ptR3C1(qRound(r3Rect.center().x()),
                          qRound(r3Rect.center().y()));

      const auto resetToA1 = [&] {
        // Cross into R2C1 first when not already there so clicking ptA1 always
        // crosses a cell boundary and emits fresh A11Y_FOCUSED_CELL_CHANGED
        // (even after non-left clicks that keep Writer's caret inside A1 or
        // Shift+DoubleClick keeping surroundingText at "R1C1 line 1").
        if (owned.surroundingText() != QStringLiteral("R2C1 中文")) {
          owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, ptR2C1, 1, 1, 0);
          owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, ptR2C1, 1, 1, 0);
          QTRY_VERIFY_WITH_TIMEOUT(
              owned.tableContextGeneration() > 0 &&
                  owned.surroundingText() == QStringLiteral("R2C1 中文"),
              10000);
        }
        const quint64 genBefore = owned.tableContextGeneration();
        owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, ptA1, 1, 1, 0);
        owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, ptA1, 1, 1, 0);
        QTRY_VERIFY_WITH_TIMEOUT(
            owned.tableContextGeneration() != genBefore &&
                owned.tableContextGeneration() > 0 &&
                owned.surroundingText() == QStringLiteral("R1C1 line 1") &&
                !owned.tableDistributeRowsAvailable(),
            10000);
      };

      // Place collapsed caret in Row 0 (A1).
      resetToA1();
      const quint64 genAtA1 = owned.tableContextGeneration();

      // S11 attack: direct double-click (count=2, buttons=1, modifiers=0) in Row 2.
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, ptR3C1, 2, 1, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, ptR3C1, 2, 1, 0);
      QTRY_VERIFY_WITH_TIMEOUT(
          owned.tableContextGeneration() != genAtA1 &&
              owned.surroundingText() == QStringLiteral("R3C1"),
          10000);
      QTest::qWait(100);
      QVERIFY2(!owned.tableDistributeRowsAvailable(),
               "Double-click across rows must not false-enable Distribute Rows Evenly");
      verifyActionOnly(false);
      QVERIFY(!owned.distributeTableRows(owned.documentEpoch(),
                                         owned.tableContextGeneration()));
      QVERIFY(!owned.dirty());

      // Non-left pointer press (buttons=2, count=1, modifiers=0) from A1 into R3C1.
      resetToA1();
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, ptR3C1, 1, 2, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, ptR3C1, 1, 2, 0);
      QTest::qWait(150);
      QVERIFY2(!owned.tableDistributeRowsAvailable(),
               "Non-left press across rows must not false-enable Distribute Rows Evenly");
      verifyActionOnly(false);
      QVERIFY(!owned.dirty());

      // Shift+DoubleClick (count=2, buttons=1, modifiers=0x1000) from A1 into R3C1.
      resetToA1();
      const quint64 genBeforeShiftDbl = owned.tableContextGeneration();
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, ptR3C1, 2, 1, 0x1000);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, ptR3C1, 2, 1, 0x1000);
      QTRY_VERIFY_WITH_TIMEOUT(
          owned.tableContextGeneration() != genBeforeShiftDbl, 10000);
      QTest::qWait(100);
      QVERIFY2(!owned.tableDistributeRowsAvailable(),
               "Shift+DoubleClick across rows must not false-enable Distribute Rows Evenly");
      verifyActionOnly(false);
      QVERIFY(!owned.dirty());

      // S13 regression: single-cell drag strictly inside R3C1 starting from A1.
      resetToA1();
      const quint64 genBeforeDrag = owned.tableContextGeneration();
      const QPoint r3DragStart(qRound(r3Rect.left()) + 10,
                               qRound(r3Rect.center().y()));
      const QPoint r3DragEnd(qRound(r3Rect.right()) - 10,
                             qRound(r3Rect.center().y()));
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, r3DragStart, 1, 1, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEMOVE, r3DragEnd, 1, 1, 0);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, r3DragEnd, 1, 1, 0);
      QTRY_VERIFY_WITH_TIMEOUT(
          owned.tableContextGeneration() != genBeforeDrag &&
              owned.surroundingText() == QStringLiteral("R3C1"),
          10000);
      QTest::qWait(100);
      QVERIFY2(!owned.tableDistributeRowsAvailable(),
               "Single-cell drag in Row 2 from Row 0 must not false-enable Distribute Rows Evenly");
      verifyActionOnly(false);
      QVERIFY(!owned.dirty());

      // Positive Shift+LeftClick regression: A1 -> Shift+LeftClick R3C1 enables.
      resetToA1();
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, ptR3C1, 1, 1, 0x1000);
      owned.mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, ptR3C1, 1, 1, 0x1000);
      QTRY_VERIFY_WITH_TIMEOUT(
          owned.tableDistributeRowsAvailable() && distCmd->enabled, 10000);
      verifyActionOnly(true);

      // Return collapsed caret cleanly to A1 before SelectTable below.
      resetToA1();
    }

    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable() &&
                                 distCmd->enabled,
                             10000);
    verifyActionOnly(true);
    // Spoofing disabled/true while enabled must keep action-only invariant.
    QMetaObject::invokeMethod(&owned, "commandState", Qt::DirectConnection,
                              Q_ARG(QString, QStringLiteral(".uno:DistributeRows")),
                              Q_ARG(QString, QStringLiteral("true")));
    verifyActionOnly(true);

    const quint64 reqEpoch = owned.documentEpoch();
    const quint64 reqGen = owned.tableContextGeneration();
    const int distFrom = distDone.size();
    QVERIFY(commands.trigger(QStringLiteral("writer.tableDistributeRows")));
    QCOMPARE(structureRejected.size(), 0);
    QVERIFY(owned.tableDistributeRowsPending() &&
            !owned.tableDistributeRowsAvailable() && owned.dirty());
    verifyActionOnly(false);
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), distFrom + 1, 15000);
    QCOMPARE(distDone.last()[0].toULongLong(), reqEpoch);
    QCOMPARE(distDone.last()[1].toULongLong(), reqGen);
    QVERIFY(distDone.last()[2].toBool());  // applied
    QVERIFY(!distDone.last()[3].toBool()); // !unchanged
    QVERIFY(distDone.last()[4].toString().isEmpty());
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(commands.get(QStringLiteral("edit.undo"))->enabled &&
                                 !commands.get(QStringLiteral("edit.redo"))->enabled,
                             10000);

    saveFile(applied);
    QVERIFY(!owned.dirty());
    int from = results.size();
    owned.command(QStringLiteral(".uno:Undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Undo"), from), 10000);
    saveFile(undone);
    from = results.size();
    owned.command(QStringLiteral(".uno:Redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Redo"), from), 10000);
    saveFile(redone);
    owned.open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFile(reopened);
    runOracle({QStringLiteral("--lifecycle"), QStringLiteral("--rows"),
               QStringLiteral("0,1,2"), QStringLiteral("--min-twips"),
               QStringLiteral("900"), source, baseline, applied, undone, redone,
               reopened});
    QCOMPARE(bytes(source), originalSource);

    // 1b. EntireColumn selection on natural 3x2 table -> applied + byte-exact Undo/Redo/Reopen.
    const QString colApplied = prefix + QStringLiteral(" col-applied.odt");
    const QString colUndone = prefix + QStringLiteral(" col-undone.odt");
    const QString colRedone = prefix + QStringLiteral(" col-redone.odt");
    const QString colReopened = prefix + QStringLiteral(" col-reopened.odt");
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:EntireColumn"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    {
      const int d0 = distDone.size();
      QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                        owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), d0 + 1, 15000);
      QVERIFY(distDone.last()[2].toBool() && !distDone.last()[3].toBool());
    }
    saveFile(colApplied);
    from = results.size();
    owned.command(QStringLiteral(".uno:Undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Undo"), from), 10000);
    saveFile(colUndone);
    from = results.size();
    owned.command(QStringLiteral(".uno:Redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Redo"), from), 10000);
    saveFile(colRedone);
    owned.open(QUrl::fromLocalFile(colRedone), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFile(colReopened);
    runOracle({QStringLiteral("--lifecycle"), QStringLiteral("--rows"),
               QStringLiteral("0,1,2"), QStringLiteral("--min-twips"),
               QStringLiteral("900"), source, baseline, colApplied, colUndone,
               colRedone, colReopened});

    // 2. Repeated invocation (ADV-DR-EQUAL-TWICE + 2x Undo == baseline).
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    for (int step = 0; step < 2; ++step) {
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
      const int d0 = distDone.size();
      QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                        owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), d0 + 1, 15000);
      QVERIFY2(distDone.last()[2].toBool() && !distDone.last()[3].toBool(),
               qPrintable(distDone.last()[4].toString()));
    }
    for (int step = 0; step < 2; ++step) {
      from = results.size();
      owned.command(QStringLiteral(".uno:Undo"));
      QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Undo"), from), 10000);
    }
    const QString doubleUndone = prefix + QStringLiteral(" double-undone.odt");
    saveFile(doubleUndone);
    runOracle({QStringLiteral("--unchanged"), baseline, doubleUndone});

    // 3. Explicit style:min-row-height (2.4cm / 0.6cm / 0.6cm):
    //    (3a) Whole table (SelectTable) + (3b) Partial 2-row Shift+Down.
    const QString expCopy = prefix + QStringLiteral(" explicit.odt");
    const QString expBase = prefix + QStringLiteral(" explicit-base.odt");
    const QString expApp = prefix + QStringLiteral(" explicit-app.odt");
    const QString expUndo = prefix + QStringLiteral(" explicit-undo.odt");
    const QString expRedo = prefix + QStringLiteral(" explicit-redo.odt");
    const QString expReop = prefix + QStringLiteral(" explicit-reop.odt");
    QVERIFY(QFile::copy(explicitFixture, expCopy));
    owned.open(QUrl::fromLocalFile(expCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFile(expBase);

    owned.open(QUrl::fromLocalFile(expBase), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    {
      const int d0 = distDone.size();
      QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                        owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), d0 + 1, 15000);
      QVERIFY(distDone.last()[2].toBool() && !distDone.last()[3].toBool());
    }
    saveFile(expApp);
    from = results.size();
    owned.command(QStringLiteral(".uno:Undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Undo"), from), 10000);
    saveFile(expUndo);
    from = results.size();
    owned.command(QStringLiteral(".uno:Redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Redo"), from), 10000);
    saveFile(expRedo);
    owned.open(QUrl::fromLocalFile(expRedo), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFile(expReop);
    runOracle({QStringLiteral("--lifecycle"), QStringLiteral("--rows"),
               QStringLiteral("0,1,2"), QStringLiteral("--min-twips"),
               QStringLiteral("1300"), expCopy, expBase, expApp, expUndo,
               expRedo, expReop});

    // (3b) Partial 2-row selection via Shift+Down across Rows 1-2 (Row 3 untouched).
    const QString partApp = prefix + QStringLiteral(" partial-app.odt");
    const QString partUndo = prefix + QStringLiteral(" partial-undo.odt");
    const QString partRedo = prefix + QStringLiteral(" partial-redo.odt");
    const QString partReop = prefix + QStringLiteral(" partial-reop.odt");
    owned.open(QUrl::fromLocalFile(expBase), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    // 1st Shift+Down stays inside A1 (R1C1 line 1 -> line 2): MUST stay disabled!
    key(1024 | 0x1000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.textContextValid(), 10000);
    QVERIFY(!owned.tableDistributeRowsAvailable());
    // Remaining 3 Shift+Downs cross into Row 2 (R2C1 中文): MUST enable!
    key(1024 | 0x1000);
    key(1024 | 0x1000);
    key(1024 | 0x1000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    // Shift+Up back into Row 1 must disable again, then Shift+Down re-enables!
    key(1025 | 0x1000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.tableDistributeRowsAvailable(), 10000);
    key(1024 | 0x1000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    {
      const int d0 = distDone.size();
      QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                        owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), d0 + 1, 15000);
      QVERIFY(distDone.last()[2].toBool() && !distDone.last()[3].toBool());
    }
    saveFile(partApp);
    from = results.size();
    owned.command(QStringLiteral(".uno:Undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Undo"), from), 10000);
    saveFile(partUndo);
    from = results.size();
    owned.command(QStringLiteral(".uno:Redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Redo"), from), 10000);
    saveFile(partRedo);
    owned.open(QUrl::fromLocalFile(partRedo), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFile(partReop);
    runOracle({QStringLiteral("--lifecycle"), QStringLiteral("--rows"),
               QStringLiteral("0,1"), QStringLiteral("--min-twips"),
               QStringLiteral("1300"), expCopy, expBase, partApp, partUndo,
               partRedo, partReop});

    // 4. Rejections & Live Challenge 1 Proof:
    // (4a) 1-row table (1x3).
    const QString oneRowCopy = prefix + QStringLiteral(" one-row.odt");
    QVERIFY(QFile::copy(oneRowFixture, oneRowCopy));
    owned.open(QUrl::fromLocalFile(oneRowCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QVERIFY(!owned.tableDistributeRowsAvailable());
    verifyActionOnly(false);
    QVERIFY(!owned.distributeTableRows(owned.documentEpoch(),
                                       owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());

    // (4b) LoadReadonly=true table.
    const QString roCopy = prefix + QStringLiteral(" readonly.odt");
    QVERIFY(QFile::copy(readonlyFixture, roCopy));
    const QByteArray roOriginal = bytes(roCopy);
    owned.open(QUrl::fromLocalFile(roCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    from = results.size();
    owned.command(QStringLiteral(".uno:JumpToNextTable"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:JumpToNextTable"), from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0 &&
                                 owned.tableSelectionAvailable(),
                             10000);
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QMetaObject::invokeMethod(&owned, "commandState", Qt::DirectConnection,
                              Q_ARG(QString, QStringLiteral(".uno:SplitCell")),
                              Q_ARG(QString, QStringLiteral("enabled")));
    QMetaObject::invokeMethod(&owned, "commandState", Qt::DirectConnection,
                              Q_ARG(QString, QStringLiteral(".uno:DistributeRows")),
                              Q_ARG(QString, QStringLiteral("enabled")));
    QVERIFY(!owned.tableDistributeRowsAvailable());
    verifyActionOnly(false);
    QVERIFY(!commands.trigger(QStringLiteral("writer.tableDistributeRows")));
    QVERIFY(!owned.distributeTableRows(owned.documentEpoch(),
                                       owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(roCopy), roOriginal);

    // (4c) Protected cell (R2C1 table:protected="true") on BOTH clean doc AND
    //      already-dirty doc (LIVE Challenge 1 proof: unchanged=true,
    //      !recoveryRequired(), dirty() preserved, ODF unchanged!).
    const QString protCopy = prefix + QStringLiteral(" protected.odt");
    const QString protBase = prefix + QStringLiteral(" protected-base.odt");
    const QString protAfterClean = prefix + QStringLiteral(" protected-clean.odt");
    const QString protAfterDirtyUndone =
        prefix + QStringLiteral(" protected-dirty-undone.odt");
    QVERIFY(QFile::copy(protectedFixture, protCopy));
    owned.open(QUrl::fromLocalFile(protCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFile(protBase);

    // Clean protected doc: enter unprotected A1 until Core publishes
    // .uno:SplitCell=enabled (real user cadence), then immediately SelectTable
    // + DistributeRows to hit the live DR-P6 Core rejection path, and also
    // verify Core's subsequent HasReadonlySel() tick disables SplitCell.
    owned.open(QUrl::fromLocalFile(protBase), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    QTRY_VERIFY_WITH_TIMEOUT(owned.splitTableCellAvailable(), 10000);
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    {
      const int d0 = distDone.size();
      QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                        owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), d0 + 1, 15000);
      QVERIFY(!distDone.last()[2].toBool()); // !applied
      QVERIFY(distDone.last()[3].toBool());  // unchanged
      QVERIFY(!distDone.last()[4].toString().isEmpty());
      QVERIFY(!owned.recoveryRequired() && owned.ready() && !owned.dirty());
    }
    saveFile(protAfterClean);
    runOracle({QStringLiteral("--unchanged"), protBase, protAfterClean});

    // Already-dirty protected doc (wasModified == true on Core rejection!):
    owned.open(QUrl::fromLocalFile(protBase), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.textContextValid(), 10000);
    owned.paste(QStringLiteral("X"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() &&
                                 owned.surroundingText().contains(QLatin1Char('X')),
                             10000);
    enterTable();
    QTRY_VERIFY_WITH_TIMEOUT(owned.splitTableCellAvailable(), 10000);
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    {
      const int d0 = distDone.size();
      QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                        owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), d0 + 1, 15000);
      QVERIFY(!distDone.last()[2].toBool()); // !applied
      QVERIFY(distDone.last()[3].toBool());  // unchanged (Challenge 1!)
      QVERIFY(!distDone.last()[4].toString().isEmpty());
      QVERIFY2(!owned.recoveryRequired() && owned.ready(),
               "Already-dirty protected-cell rejection must NOT quarantine!");
      QVERIFY2(owned.dirty(),
               "Prior confirmed dirty state must be preserved on clean no-op!");
    }
    // Undo the single outside edit "X" -> document matches protBase byte-identically!
    from = results.size();
    owned.command(QStringLiteral(".uno:Undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:Undo"), from), 10000);
    saveFile(protAfterDirtyUndone);
    runOracle({QStringLiteral("--unchanged"), protBase, protAfterDirtyUndone});

    // 5. Raw-UNO Defense-in-Depth for ALL 3 M2 UNOs on DocumentSession::command()
    //    AND standalone lm::LibreOfficeEngine::command().
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);

    const QString nulDist = QString::fromLatin1(".uno:DistributeRows\0x", 21);
    const QByteArray nulArgs("{\"a\":\"b\0c\"}", 11);
    const QList<QByteArray> malformedArgs = {
        nulArgs,
        QByteArrayLiteral("{not json"),
        QByteArrayLiteral("[1,2]"),
        QByteArrayLiteral("{\"a\":.5}"),
        QByteArrayLiteral("{\"a\":1.}"),
        QByteArrayLiteral("{\"a\":\"\\ud800\"}"),
        QByteArray("{\"a\":\"\t\"}", 9),
    };
    const QStringList sessionAttacks = {
        QStringLiteral(".uno:DistributeRows"),
        QStringLiteral(".uno:distributerows"),
        QStringLiteral(".uno:DistributeROWS"),
        QStringLiteral(".UNO:DistributeRows"),
        QStringLiteral(".uno:DistributeRows?"),
        QStringLiteral(".uno:DistributeRows?a=1"),
        QStringLiteral(".uno:DistributeRows#frag"),
        QStringLiteral(".uno:DistributeRows."),
        QStringLiteral(".uno:DistributeRows.foo"),
        QStringLiteral(".uno:DistributeRows;a=1"),
        QStringLiteral(".uno:DistributeRows:foo"),
        QStringLiteral(".uno:DistributeRows=1"),
        QStringLiteral(".uno:DistributeRows "),
        QStringLiteral(" .uno:DistributeRows"),
        nulDist,
        QStringLiteral(".uno:DistributeColumns"),
        QStringLiteral(".uno:distributecolumns"),
        QStringLiteral(".uno:DistributeCOLUMNS"),
        QStringLiteral(".UNO:DistributeColumns"),
        QStringLiteral(".uno:DistributeColumns?a=1"),
        QStringLiteral(".uno:DistributeColumns."),
        QStringLiteral(".uno:MergeTable"),
        QStringLiteral(".uno:mergetable"),
        QStringLiteral(".uno:MergeTABLE"),
        QStringLiteral(".UNO:MergeTable"),
        QStringLiteral(".uno:MergeTable?a=1"),
        QStringLiteral(".uno:MergeTable."),
    };
    from = results.size();
    for (const QString &attack : sessionAttacks) {
      owned.command(attack);
      QCOMPARE(results.size(), from);
      QVERIFY2(!owned.dirty(), qPrintable(attack));
    }
    for (const QByteArray &badArgs : malformedArgs) {
      for (const QString &u : {QStringLiteral(".uno:DistributeRows"),
                               QStringLiteral(".uno:DistributeColumns"),
                               QStringLiteral(".uno:MergeTable")}) {
        owned.command(u, badArgs);
        QCOMPARE(results.size(), from);
        QVERIFY2(!owned.dirty(), badArgs.constData());
      }
    }
    QTest::qWait(50);
    QCOMPARE(results.size(), from);
    QVERIFY(!owned.dirty() && owned.ready() && !owned.recoveryRequired());
    const QString afterAttacks = prefix + QStringLiteral(" after-attacks.odt");
    saveFile(afterAttacks);
    runOracle({QStringLiteral("--unchanged"), baseline, afterAttacks});

    // Direct worker-side raw-UNO guard with SelectTable active:
    {
      auto rawConfig = lm::RuntimeConfig::discover();
      rawConfig.profile = prefix + QStringLiteral(" raw-guard profile");
      lm::LibreOfficeEngine native(
          rawConfig, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy rawOpened(&native, &lm::LibreOfficeEngine::opened);
      QSignalSpy rawCallbacks(&native, &lm::LibreOfficeEngine::callback);
      QSignalSpy rawUnchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
      QSignalSpy rawFailed(&native, &lm::LibreOfficeEngine::failed);
      QSignalSpy rawShutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      auto closeNative = qScopeGuard([&] {
        native.shutdown();
        rawShutdown.wait(10000);
      });
      native.open(baseline, 1);
      QTRY_VERIFY_WITH_TIMEOUT(!rawOpened.isEmpty(), 20000);
      const auto rawReceipt = [&](const QString &name, int since) {
        for (int i = since; i < rawCallbacks.size(); ++i)
          if (rawCallbacks[i][1].toInt() == LOK_CALLBACK_UNO_COMMAND_RESULT &&
              QJsonDocument::fromJson(rawCallbacks[i][2].toByteArray())
                      .object()["commandName"] == name)
            return true;
        return false;
      };
      int cbFrom = rawCallbacks.size();
      native.command(QStringLiteral(".uno:JumpToNextTable"), {}, 0);
      QTRY_VERIFY_WITH_TIMEOUT(
          rawReceipt(QStringLiteral(".uno:JumpToNextTable"), cbFrom), 10000);
      // SelectTable via raw UNO is itself blocked, so use SelectAll inside table
      // (which selects the whole table in Writer) to prove Core would mutate if unguarded.
      cbFrom = rawCallbacks.size();
      native.command(QStringLiteral(".uno:SelectAll"), {}, 0);
      QTRY_VERIFY_WITH_TIMEOUT(
          rawReceipt(QStringLiteral(".uno:SelectAll"), cbFrom), 10000);

      const auto assertRawBlocked = [&](const QString &uno,
                                        const QByteArray &args,
                                        const char *reason, quint64 rawIntent) {
        const int beforeUnchanged = rawUnchanged.size();
        const int beforeCbs = rawCallbacks.size();
        native.command(uno, args, rawIntent);
        QTRY_COMPARE_WITH_TIMEOUT(rawUnchanged.size(), beforeUnchanged + 1, 5000);
        QCOMPARE(rawUnchanged.last()[0].toULongLong(), quint64(1));
        QCOMPARE(rawUnchanged.last()[1].toULongLong(), rawIntent);
        QCOMPARE(rawUnchanged.last()[2].toString(), QString::fromLatin1(reason));
        QCOMPARE(rawFailed.size(), 0);
        QTest::qWait(20);
        for (int i = beforeCbs; i < rawCallbacks.size(); ++i) {
          const int type = rawCallbacks[i][1].toInt();
          const QByteArray payload = rawCallbacks[i][2].toByteArray();
          QVERIFY2(type != LOK_CALLBACK_UNO_COMMAND_RESULT, payload.constData());
          QVERIFY2(type != LOK_CALLBACK_WINDOW, payload.constData());
          QVERIFY2(type != historicalJsDialogCallback, payload.constData());
          if (type == LOK_CALLBACK_STATE_CHANGED)
            QVERIFY2(payload != ".uno:ModifiedStatus=true", payload.constData());
        }
      };
      constexpr auto kMalformed = "Malformed UNO command rejected";
      constexpr auto kRowsReason =
          "Distribute Rows Evenly requires the typed table-context API";
      constexpr auto kColsReason =
          "Distribute Columns Evenly is disabled (PARKED native Undo defect)";
      constexpr auto kMergeReason =
          "Merge Table is disabled (PARKED native modal and Undo blocker)";
      quint64 rawIntent = 300;
      for (const auto &[uno, reason] :
           std::initializer_list<std::pair<QString, const char *>>{
               {QStringLiteral(".uno:DistributeRows"), kRowsReason},
               {QStringLiteral(".uno:distributerows"), kRowsReason},
               {QStringLiteral(".uno:DistributeROWS"), kRowsReason},
               {QStringLiteral(".UNO:DistributeRows"), kMalformed},
               {QStringLiteral(".uno:DistributeRows?"), kMalformed},
               {QStringLiteral(".uno:DistributeRows?a=1"), kMalformed},
               {QStringLiteral(".uno:DistributeRows#frag"), kMalformed},
               {QStringLiteral(".uno:DistributeRows."), kMalformed},
               {QStringLiteral(".uno:DistributeRows.foo"), kMalformed},
               {QStringLiteral(".uno:DistributeRows;a=1"), kMalformed},
               {QStringLiteral(".uno:DistributeRows:foo"), kMalformed},
               {QStringLiteral(".uno:DistributeRows=1"), kMalformed},
               {QStringLiteral(".uno:DistributeRows "), kMalformed},
               {QStringLiteral(" .uno:DistributeRows"), kMalformed},
               {nulDist, kMalformed},
               {QStringLiteral(".uno:DistributeColumns"), kColsReason},
               {QStringLiteral(".uno:distributecolumns"), kColsReason},
               {QStringLiteral(".uno:DistributeCOLUMNS"), kColsReason},
               {QStringLiteral(".UNO:DistributeColumns"), kMalformed},
               {QStringLiteral(".uno:DistributeColumns?a=1"), kMalformed},
               {QStringLiteral(".uno:DistributeColumns."), kMalformed},
               {QStringLiteral(".uno:MergeTable"), kMergeReason},
               {QStringLiteral(".uno:mergetable"), kMergeReason},
               {QStringLiteral(".uno:MergeTABLE"), kMergeReason},
               {QStringLiteral(".UNO:MergeTable"), kMalformed},
               {QStringLiteral(".uno:MergeTable?a=1"), kMalformed},
               {QStringLiteral(".uno:MergeTable."), kMalformed},
           })
        assertRawBlocked(uno, {}, reason, ++rawIntent);
      for (const QByteArray &badArgs : malformedArgs)
        assertRawBlocked(QStringLiteral(".uno:DistributeRows"), badArgs,
                         kMalformed, ++rawIntent);
      native.shutdown();
      QTRY_VERIFY_WITH_TIMEOUT(!rawShutdown.isEmpty(), 10000);
      QVERIFY(rawShutdown.last()[0].toBool());
      closeNative.dismiss();
    }

    // 6. Stale epoch/generation rejection + SIGSTOP race + SIGKILL crash + timeout quarantine.
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    const quint64 okEpoch = owned.documentEpoch();
    const quint64 okGen = owned.tableContextGeneration();
    QVERIFY(!owned.distributeTableRows(okEpoch - 1, okGen));
    QVERIFY(!owned.distributeTableRows(okEpoch, okGen + 1));
    QVERIFY(!owned.distributeTableRows(okEpoch, 0));
    QVERIFY(!owned.dirty());

  }
  void tableInsertionFaultRecovery() {
#ifdef Q_OS_UNIX
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = dir.filePath("mixed script formatting.odt");
    const auto source = work.path() + "/table-insert-fault source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/table-insert-fault-profile";
    lm::DocumentSession owned(config);
    QSignalSpy rejected(&owned, &lm::DocumentSession::tableInsertionRejected);
    const auto bytes = [](const QString &path) {
      QFile f(path);
      if (!f.open(QIODevice::ReadOnly))
        return QByteArray();
      return f.readAll();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),
                             20000);
    const auto pid = owned.engineProcessId();
    QVERIFY(pid > 0);
    QVERIFY(::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    // The UI still has a collapsed cursor. The worker must reject the newly
    // selected native range before InsertTable's DelRight can delete it.
    owned.command(".uno:SelectAll");
    const auto staleRejected = rejected.size();
    QVERIFY(owned.insertTable(2, 2, owned.documentEpoch()));
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), staleRejected + 1, 10000);
    QTRY_VERIFY(!owned.dirty());
    QVERIFY(owned.ready());
    QCOMPARE(bytes(source), original);

    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),
                             20000);
    const auto faultPid = owned.engineProcessId();
    QVERIFY(faultPid > 0);
    QVERIFY(::kill(faultPid, SIGSTOP) == 0);
    auto restartStopped = qScopeGuard([&] { ::kill(faultPid, SIGCONT); });
    QVERIFY(owned.insertTable(2, 2, owned.documentEpoch()));
    QVERIFY(owned.dirty());
    QVERIFY(::kill(faultPid, SIGKILL) == 0);
    restartStopped.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(), 10000);
    QVERIFY(owned.dirty() && !owned.tableInsertionAvailable());
    QCOMPARE(bytes(source), original);
    QSignalSpy protectedAction(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protectedAction.size(), 1);
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),
                             20000);
    QVERIFY(!owned.dirty());
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void tableStructureFaultRecovery() {
#ifdef Q_OS_UNIX
    struct Row { const char *mode; const char *uno; bool nonInitialCell; };
    const QList<Row> rows{
        {"rows-before", ".uno:InsertRowsBefore", false},
        {"rows-before-b2", ".uno:InsertRowsBefore", true},
        {"rows-after", ".uno:InsertRowsAfter", false},
        {"rows-after-b2", ".uno:InsertRowsAfter", true},
        {"columns-before", ".uno:InsertColumnsBefore", false},
        {"columns-before-b2", ".uno:InsertColumnsBefore", true},
        {"columns-after", ".uno:InsertColumnsAfter", false},
        {"columns-after-b2", ".uno:InsertColumnsAfter", true},
    };
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto prefix = work.path() + "/structure-fault";
    const auto source = prefix + " source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        rejected(&owned, &lm::DocumentSession::tableStructureRejected);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"] == name)
          return true;
      return false;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(), 20000);
    auto n = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
    n = results.size();
    QVERIFY(owned.insertTable(2, 2, owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertTable", n));
    owned.paste("A1 中文");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A1 中文"));
    key(1282);
    owned.paste("B1 value");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B1 value"));
    key(1282);
    owned.paste("A2 first\nA2 second");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A2 second"));
    key(1282);
    owned.paste("B2 value");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B2 value"));
    const auto baseline = prefix + " baseline.odt";
    owned.save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

    for (const auto &row : rows) {
      const QString uno = QString::fromLatin1(row.uno);
      owned.open(QUrl::fromLocalFile(baseline), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
      n = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY(receipt(".uno:JumpToNextTable", n));
      key(1028);
      key(1029 | 0x1000);
      QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A1 中文"));
      key(1028);
      if (row.nonInitialCell) {
        key(1282);
        key(1282);
        key(1282);
        key(1028);
        key(1029 | 0x1000);
        QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B2 value"));
        key(1028);
      }
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno), 10000);
      const auto from = results.size();
      const auto pid = pid_t(owned.engineProcessId());
      QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
      auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
      owned.command(".uno:SelectAll");
      const auto rejectedBefore = rejected.size();
      QVERIFY(owned.tableStructure(uno, owned.documentEpoch()));
      QVERIFY(!owned.tableStructure(uno, owned.documentEpoch())); // no duplicate queue
      const auto duplicate = rejected.size();
      QCOMPARE(duplicate, rejectedBefore + 1);
      QVERIFY(::kill(pid, SIGCONT) == 0);
      resume.dismiss();
      QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), duplicate + 1, 10000);
      QTRY_VERIFY(!owned.dirty());
      QVERIFY(!receipt(uno, from));
      QCOMPARE(bytes(source), original);
    }

    const QString uno = QStringLiteral(".uno:InsertRowsBefore");
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    auto from = results.size();
    owned.command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno), 10000);
    const auto faultPid = pid_t(owned.engineProcessId());
    QVERIFY(faultPid > 0 && ::kill(faultPid, SIGSTOP) == 0);
    auto resumeFault = qScopeGuard([&] { ::kill(faultPid, SIGCONT); });
    QVERIFY(owned.tableStructure(uno, owned.documentEpoch()));
    QVERIFY(owned.dirty());
    QVERIFY(::kill(faultPid, SIGKILL) == 0);
    resumeFault.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(), 10000);
    QVERIFY(owned.dirty() && !owned.tableStructureAvailable(uno));
    QCOMPARE(bytes(source), original);
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!owned.dirty() && !owned.tableStructureAvailable(uno));
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void tableDeleteFaultRecovery() {
#ifdef Q_OS_UNIX
    struct Row { const char *mode; const char *uno; bool nonInitialCell; int rows; int cols; };
    const QList<Row> rows{
        {"delete-rows", ".uno:DeleteRows", false, 2, 2},
        {"delete-rows-b2", ".uno:DeleteRows", true, 2, 2},
        {"delete-columns", ".uno:DeleteColumns", false, 2, 2},
        {"delete-columns-b2", ".uno:DeleteColumns", true, 2, 2},
        {"delete-table", ".uno:DeleteTable", false, 2, 2},
        {"delete-last-row", ".uno:DeleteRows", false, 1, 2},
        {"delete-last-column", ".uno:DeleteColumns", false, 2, 1},
    };
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto bytes = [](const QString &path) {
      QFile f(path);
      return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    };
    const auto prefix = work.path() + "/delete-fault";
    const auto source = prefix + " source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        rejected(&owned, &lm::DocumentSession::tableStructureRejected);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"] == name)
          return true;
      return false;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    auto buildTable = [&](int tableRows, int tableCols, const QString &path) {
      owned.open(QUrl::fromLocalFile(source), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(), 20000);
      auto n = results.size();
      owned.command(".uno:GoToEndOfDoc");
      QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", n));
      n = results.size();
      QVERIFY(owned.insertTable(tableRows, tableCols, owned.documentEpoch()));
      QTRY_VERIFY(receipt(".uno:InsertTable", n));
      owned.paste("A1 中文");
      QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A1 中文"));
      if (tableCols >= 2) {
        key(1282);
        owned.paste("B1 value");
        QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B1 value"));
      }
      if (tableRows >= 2 && tableCols >= 2) {
        key(1282);
        owned.paste("A2 first\nA2 second");
        QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A2 second"));
        key(1282);
        owned.paste("B2 value");
        QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B2 value"));
      }
      const auto saveFrom = saved.size();
      owned.save(QUrl::fromLocalFile(path));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    };
    const auto baseline2x2 = prefix + " baseline-2x2.odt";
    const auto baseline1x2 = prefix + " baseline-1x2.odt";
    const auto baseline2x1 = prefix + " baseline-2x1.odt";
    buildTable(2, 2, baseline2x2);
    buildTable(1, 2, baseline1x2);
    buildTable(2, 1, baseline2x1);

    for (const auto &row : rows) {
      const QString uno = QString::fromLatin1(row.uno);
      const QString &baseline = (row.rows == 1) ? baseline1x2
                                                : (row.cols == 1 ? baseline2x1 : baseline2x2);
      owned.open(QUrl::fromLocalFile(baseline), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
      auto n = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY(receipt(".uno:JumpToNextTable", n));
      key(1028);
      key(1029 | 0x1000);
      QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A1 中文"));
      key(1028);
      if (row.nonInitialCell) {
        key(1282);
        key(1282);
        key(1282);
        key(1028);
        key(1029 | 0x1000);
        QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B2 value"));
        key(1028);
      }
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno), 10000);
      const auto from = results.size();
      const auto pid = pid_t(owned.engineProcessId());
      QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
      auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
      owned.command(".uno:SelectAll");
      const auto rejectedBefore = rejected.size();
      QVERIFY(owned.tableStructure(uno, owned.documentEpoch()));
      QVERIFY(!owned.tableStructure(uno, owned.documentEpoch())); // no duplicate queue
      const auto duplicate = rejected.size();
      QCOMPARE(duplicate, rejectedBefore + 1);
      QVERIFY(::kill(pid, SIGCONT) == 0);
      resume.dismiss();
      QTRY_COMPARE_WITH_TIMEOUT(rejected.size(), duplicate + 1, 10000);
      QTRY_VERIFY(!owned.dirty());
      QVERIFY(!receipt(uno, from));
      QCOMPARE(bytes(source), original);
    }

    const QString uno = QStringLiteral(".uno:DeleteRows");
    owned.open(QUrl::fromLocalFile(baseline2x2), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    auto from = results.size();
    owned.command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno), 10000);
    const auto faultPid = pid_t(owned.engineProcessId());
    QVERIFY(faultPid > 0 && ::kill(faultPid, SIGSTOP) == 0);
    auto resumeFault = qScopeGuard([&] { ::kill(faultPid, SIGCONT); });
    QVERIFY(owned.tableStructure(uno, owned.documentEpoch()));
    QVERIFY(owned.dirty());
    QVERIFY(::kill(faultPid, SIGKILL) == 0);
    resumeFault.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(), 10000);
    QVERIFY(owned.dirty() && !owned.tableStructureAvailable(uno));
    QCOMPARE(bytes(source), original);
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);
    owned.open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!owned.dirty() && !owned.tableStructureAvailable(uno));
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void selectTableFaultRecovery() {
#ifdef Q_OS_UNIX
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/select-table-fault";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        selected(&owned, &lm::DocumentSession::tableSelectionFinished);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"] == name)
          return true;
      return false;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto enterTable = [&] {
      auto from = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableSelectionAvailable(), 10000);
    };
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    auto from = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    QTRY_VERIFY(owned.tableInsertionAvailable());
    from = results.size();
    QVERIFY(owned.insertTable(2, 2, owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertTable", from));
    owned.paste("A1 中文");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A1 中文"));
    key(1282);
    owned.paste("B1 value");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B1 value"));
    owned.save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());

    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    // A cell move queued ahead of the typed request changes the native context
    // generation. The helper must reject the old identity, even while the GUI
    // still exposes the preceding A1 snapshot.
    auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    key(1282);
    const auto staleResult = selected.size();
    QVERIFY(owned.selectTable(owned.documentEpoch()));
    QVERIFY(owned.tableSelectionPending() && !owned.selectTable(owned.documentEpoch()));
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(), staleResult + 1, 10000);
    QVERIFY(!selected.last()[2].toBool() && !owned.dirty());
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableSelectionAvailable(), 10000);

    // A caller deadline owns the UI ticket. A later native completion is
    // ignored and the operation remains blocked until an explicit reopen.
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeLate = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    auto selectionResult = selected.size();
    QVERIFY(owned.selectTable(owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(), selectionResult + 1, 17000);
    QVERIFY(!selected.last()[2].toBool() && owned.tableSelectionError().contains("timed out"));
    QVERIFY(!owned.tableSelectionPending() && !owned.tableSelectionAvailable() && !owned.dirty());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resumeLate.dismiss();
    QTest::qWait(1000);
    QCOMPARE(selected.size(), selectionResult + 1);
    QVERIFY(!owned.dirty());

    // A helper crash while pending also clears the ticket without dirtying the
    // read-only operation; a normal reopen/restart restores fresh availability.
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeFault = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    selectionResult = selected.size();
    QVERIFY(owned.selectTable(owned.documentEpoch()));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(), selectionResult + 1, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && !owned.tableSelectionPending(), 10000);
    QVERIFY(!owned.dirty() && !owned.recoveryRequired());
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 30000);
    enterTable();
    selectionResult = selected.size();
    QVERIFY(owned.selectTable(owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(), selectionResult + 1, 10000);
    QVERIFY(selected.last()[2].toBool());
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void splitTableCellFaultRecovery() {
#ifdef Q_OS_UNIX
    struct Row { const char *mode; bool horizontal; bool proportional; };
    const QList<Row> rows{
        {"horizontal", true, false},
        {"horizontal-proportional", true, true},
        {"vertical", false, false},
    };
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/split-cell-fault";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        split(&owned, &lm::DocumentSession::splitTableCellFinished),
        states(&owned, &lm::DocumentSession::commandState);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"] == name)
          return true;
      return false;
    };
    const auto enterTable = [&] {
      const auto stateFrom = states.size();
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
      owned.key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() == 0, 10000);
      QTRY_VERIFY_WITH_TIMEOUT(([&] {
        for (int i = stateFrom; i < states.size(); ++i)
          if (states[i][0].toString() == ".uno:SplitCell" &&
              states[i][1].toString() == "disabled")
            return true;
        return false;
      })(), 10000);
      const auto from = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0, 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableInsertionAvailable(), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.splitTableCellAvailable(), 10000);
      QVERIFY(owned.tableContextGeneration() > 0);
    };
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY2_WITH_TIMEOUT(owned.ready(), qPrintable(owned.error()), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableInsertionAvailable(), 20000);
    auto from = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    from = results.size();
    QVERIFY(owned.insertTable(1, 1, owned.documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertTable", from));
    owned.paste("A1 中文");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A1 中文"));
    owned.save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

    for (const auto &row : rows) {
      owned.open(QUrl::fromLocalFile(baseline), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
      enterTable();
      const auto epoch = owned.documentEpoch();
      const auto generation = owned.tableContextGeneration();
      // The GUI snapshot can become stale while a native selection is queued.
      // The worker must revalidate selection/context and clear the reserved edit.
      auto pid = pid_t(owned.engineProcessId());
      QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
      auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
      owned.command(".uno:SelectAll");
      const auto staleFrom = split.size();
      QVERIFY(owned.splitTableCell(2, row.horizontal, row.proportional, epoch, generation));
      QVERIFY(owned.splitTableCellPending() && owned.dirty());
      QVERIFY(!owned.splitTableCell(2, row.horizontal, row.proportional, epoch, generation));
      QVERIFY(::kill(pid, SIGCONT) == 0);
      resume.dismiss();
      QTRY_COMPARE_WITH_TIMEOUT(split.size(), staleFrom + 1, 10000);
      QVERIFY(!split.last()[5].toBool());
      QTRY_VERIFY(!owned.dirty());
    }

    const auto restart = prefix + " restart.odt";
    const auto lateRecovery = prefix + " late recovery.odt";
    QVERIFY(QFile::copy(baseline, restart));
    QVERIFY(QFile::copy(baseline, lateRecovery));
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeFault = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const auto faultFrom = split.size();
    QVERIFY(owned.splitTableCell(2, true, false, owned.documentEpoch(),
                                 owned.tableContextGeneration()));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), faultFrom + 1, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() &&
                                 !owned.splitTableCellPending(),
                             10000);
    QVERIFY(!split.last()[5].toBool() && owned.dirty());
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);
    owned.open(QUrl::fromLocalFile(restart), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 30000);
    enterTable();
    // The caller deadline owns the request. A later worker result cannot
    // clear dirty or re-enable the operation until an explicit reopen.
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeLate = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const auto lateFrom = split.size();
    QVERIFY(owned.splitTableCell(2, true, false, owned.documentEpoch(),
                                 owned.tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), lateFrom + 1, 17000);
    QVERIFY(!split.last()[5].toBool() && split.last()[6].toString().contains("timed out"));
    QVERIFY(!owned.splitTableCellPending() && !owned.splitTableCellAvailable() && owned.dirty());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resumeLate.dismiss();
    QTest::qWait(1000);
    QCOMPARE(split.size(), lateFrom + 1);
    owned.open(QUrl::fromLocalFile(lateRecovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    enterTable();
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void splitTableFaultRecovery() {
#ifdef Q_OS_UNIX
    const int mode = 2;
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture = fixtureDir.filePath("table split validation.odt");
    const auto prefix = work.path() + "/split-table-fault";
    const auto baseline = prefix + " baseline.odt";
    const auto restart = prefix + " restart.odt";
    const auto lateRecovery = prefix + " late-recovery.odt";
    QVERIFY(QFile::copy(fixture, baseline));
    QVERIFY(QFile::copy(baseline, restart));
    QVERIFY(QFile::copy(baseline, lateRecovery));

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        split(&owned, &lm::DocumentSession::splitTableFinished);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == uno)
          return true;
      return false;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto moveToRow2 = [&]() {
      const auto from = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0, 10000);
      QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(), QStringLiteral("H1"),
                                10000);
      key(1024);
      QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(), QStringLiteral("R1C1"),
                                10000);
      key(1024);
      QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(),
                                QStringLiteral("R2C1 中文"), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.splitTableAvailable(), 10000);
    };

    // Stale row-0 move queued while worker is SIGSTOPped rejects pre-dispatch.
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    moveToRow2();
    auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    key(1025);
    key(1025);
    const auto staleFrom = split.size();
    QVERIFY(owned.splitTable(mode, owned.documentEpoch(),
                             owned.tableContextGeneration()));
    QVERIFY(owned.splitTablePending() && owned.dirty());
    QVERIFY(!owned.splitTable(mode, owned.documentEpoch(),
                              owned.tableContextGeneration()));
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), staleFrom + 1, 10000);
    QVERIFY(!split.last()[3].toBool());
    QTRY_VERIFY(!owned.dirty());

    // SIGKILL crash recovery keeps dirty & protectedAction on close.
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    moveToRow2();
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeFault = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const auto faultFrom = split.size();
    QVERIFY(owned.splitTable(mode, owned.documentEpoch(),
                             owned.tableContextGeneration()));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), faultFrom + 1, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() &&
                                 !owned.splitTablePending(),
                             10000);
    QVERIFY(!split.last()[3].toBool() && owned.dirty());
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);

    // SIGSTOP timeout quarantine ignores late worker completion until reopen.
    owned.open(QUrl::fromLocalFile(restart), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 30000);
    moveToRow2();
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeLate = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const auto lateFrom = split.size();
    QVERIFY(owned.splitTable(mode, owned.documentEpoch(),
                             owned.tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), lateFrom + 1, 18000);
    QVERIFY(!split.last()[3].toBool() &&
            split.last()[4].toString().contains("timed out"));
    QVERIFY(!owned.splitTablePending() && !owned.splitTableAvailable() &&
            owned.dirty());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resumeLate.dismiss();
    QTest::qWait(500);
    QCOMPARE(split.size(), lateFrom + 1);
    owned.open(QUrl::fromLocalFile(lateRecovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    moveToRow2();
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
  void tableDistributeRowsFaultRecovery() {
#ifdef Q_OS_UNIX
    const QDir fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const QString naturalFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows.odt"));
    QVERIFY2(QFileInfo(naturalFixture).isFile(), qPrintable(naturalFixture));
    const QString prefix = work.path() + QStringLiteral("/distribute-rows-fault");
    const QString baseline = prefix + QStringLiteral(" baseline.odt");
    const QString restartCopy = prefix + QStringLiteral(" restart.odt");
    const QString lateCopy = prefix + QStringLiteral(" late.odt");
    QVERIFY(QFile::copy(naturalFixture, baseline));
    QVERIFY(QFile::copy(baseline, restartCopy));
    QVERIFY(QFile::copy(baseline, lateCopy));

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + QStringLiteral(" profile");
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult);
    QSignalSpy distDone(&owned, &lm::DocumentSession::tableDistributeRowsFinished);
    QSignalSpy tableSelected(&owned, &lm::DocumentSession::tableSelectionFinished);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == name)
          return true;
      return false;
    };
    const auto enterTable = [&]() {
      const int from = results.size();
      owned.command(QStringLiteral(".uno:JumpToNextTable"));
      QTRY_VERIFY_WITH_TIMEOUT(receipt(QStringLiteral(".uno:JumpToNextTable"), from),
                               10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0 &&
                                   owned.tableSelectionAvailable(),
                               10000);
    };
    const auto selectTyped = [&](const QString &uno) {
      const int selFrom = tableSelected.size();
      QVERIFY(owned.selectTableSelection(uno, owned.documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(tableSelected.size(), selFrom + 1, 10000);
      QVERIFY2(tableSelected.last()[1].toBool(),
               qPrintable(tableSelected.last()[2].toString()));
    };

    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    const quint64 okEpoch = owned.documentEpoch();
    const quint64 okGen = owned.tableContextGeneration();

    // SIGSTOP race: queued GoToStartOfDoc invalidates table selection before worker executes.
    auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeRace = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    owned.command(QStringLiteral(".uno:GoToStartOfDoc"));
    const int raceFrom = distDone.size();
    QVERIFY(owned.distributeTableRows(okEpoch, okGen));
    QVERIFY(owned.tableDistributeRowsPending() && owned.dirty());
    QVERIFY(!owned.distributeTableRows(okEpoch, okGen));
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resumeRace.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), raceFrom + 1, 10000);
    QVERIFY(!distDone.last()[2].toBool() && distDone.last()[3].toBool() &&
            !distDone.last()[4].toString().isEmpty());
    QVERIFY(!owned.dirty() && !owned.recoveryRequired() &&
            !owned.tableDistributeRowsPending());

    // SIGKILL crash recovery:
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeKill = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const int killFrom = distDone.size();
    QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                      owned.tableContextGeneration()));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resumeKill.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), killFrom + 1, 10000);
    QVERIFY(!distDone.last()[2].toBool() && !distDone.last()[3].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() &&
                                 !owned.tableDistributeRowsPending() &&
                                 owned.dirty(),
                             10000);
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);

    // Reopen recovers cleanly and DistributeRows succeeds:
    owned.open(QUrl::fromLocalFile(restartCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 30000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    {
      const int recFrom = distDone.size();
      QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                        owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), recFrom + 1, 15000);
      QVERIFY(distDone.last()[2].toBool() && !distDone.last()[3].toBool());
    }

    // Timeout quarantine ignores late worker completion until reopen:
    owned.open(QUrl::fromLocalFile(restartCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
    pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resumeLate = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const int lateFrom = distDone.size();
    QVERIFY(owned.distributeTableRows(owned.documentEpoch(),
                                      owned.tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), lateFrom + 1, 18000);
    QVERIFY(!distDone.last()[2].toBool() && !distDone.last()[3].toBool() &&
            distDone.last()[4].toString().contains(QStringLiteral("timed out")));
    QVERIFY(!owned.tableDistributeRowsPending() &&
            !owned.tableDistributeRowsAvailable() && owned.dirty() &&
            owned.recoveryRequired());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resumeLate.dismiss();
    QTest::qWait(500);
    QCOMPARE(distDone.size(), lateFrom + 1);
    owned.open(QUrl::fromLocalFile(lateCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly() &&
                                 !owned.recoveryRequired(),
                             20000);
    enterTable();
    selectTyped(QStringLiteral(".uno:SelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableDistributeRowsAvailable(), 10000);
#else
    QSKIP("Helper signal fault injection requires Unix");
#endif
  }
};
QTEST_MAIN(WriterTableStructureTests)
#include "WriterTableStructureTests.moc"
