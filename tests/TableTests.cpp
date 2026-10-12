#include "document/DocumentSession.h"
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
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
class TableTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
private slots:
  void initTestCase() {
    QVERIFY(work.isValid());
    QVERIFY(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).isFile());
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
#ifdef Q_OS_UNIX
    // Frontend still reports a collapsed cell while the stopped helper has
    // a selection command queued first. Native revalidation must reject.
    const auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    owned.command(".uno:SelectAll");const auto rejectedBefore=rejected.size();
    QVERIFY(owned.tableStructure(uno,owned.documentEpoch()));
    QVERIFY(!owned.tableStructure(uno,owned.documentEpoch())); // no duplicate queue
    const auto duplicate=rejected.size();QCOMPARE(duplicate,rejectedBefore+1);
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),duplicate+1,10000);QTRY_VERIFY(!owned.dirty());
    QVERIFY(!receipt(uno,from));QCOMPARE(bytes(source),original);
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
#endif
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
#ifdef Q_OS_UNIX
    if(mode=="rows-before") {
      owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
      from=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",from));
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno),10000);
      const auto faultPid=pid_t(owned.engineProcessId());QVERIFY(faultPid>0 && ::kill(faultPid,SIGSTOP)==0);
      auto resumeFault=qScopeGuard([&]{::kill(faultPid,SIGCONT);});
      QVERIFY(owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(owned.dirty());
      QVERIFY(::kill(faultPid,SIGKILL)==0);resumeFault.dismiss();
      QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),10000);
      QVERIFY(owned.dirty() && !owned.tableStructureAvailable(uno));QCOMPARE(bytes(source),original);
      QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protection.size(),1);
      owned.open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
      QVERIFY(!owned.dirty() && !owned.tableStructureAvailable(uno));
    }
#endif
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
#ifdef Q_OS_UNIX
    // Frontend still reports a collapsed cell while the stopped helper has
    // a selection command queued first. Native revalidation must reject.
    const auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    owned.command(".uno:SelectAll");const auto rejectedBefore=rejected.size();
    QVERIFY(owned.tableStructure(uno,owned.documentEpoch()));
    QVERIFY(!owned.tableStructure(uno,owned.documentEpoch())); // no duplicate queue
    const auto duplicate=rejected.size();QCOMPARE(duplicate,rejectedBefore+1);
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),duplicate+1,10000);QTRY_VERIFY(!owned.dirty());
    QVERIFY(!receipt(uno,from));QCOMPARE(bytes(source),original);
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
#endif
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
#ifdef Q_OS_UNIX
    if(mode=="delete-rows") {
      owned.open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
      from=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",from));
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableStructureAvailable(uno),10000);
      const auto faultPid=pid_t(owned.engineProcessId());QVERIFY(faultPid>0 && ::kill(faultPid,SIGSTOP)==0);
      auto resumeFault=qScopeGuard([&]{::kill(faultPid,SIGCONT);});
      QVERIFY(owned.tableStructure(uno,owned.documentEpoch()));QVERIFY(owned.dirty());
      QVERIFY(::kill(faultPid,SIGKILL)==0);resumeFault.dismiss();
      QTRY_VERIFY_WITH_TIMEOUT(owned.recoveryRequired() && !owned.ready(),10000);
      QVERIFY(owned.dirty() && !owned.tableStructureAvailable(uno));QCOMPARE(bytes(source),original);
      QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protection.size(),1);
      owned.open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
      QVERIFY(!owned.dirty() && !owned.tableStructureAvailable(uno));
    }
#endif
  }
};
QTEST_MAIN(TableTests)
#include "TableTests.moc"
