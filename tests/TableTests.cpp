#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/TableActions.h"
#include "engine/writer/formatting/TableDistributeRowsActions.h"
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
#include <algorithm>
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
#ifdef Q_OS_UNIX
    // A cell move queued ahead of the typed request changes the native context
    // generation. The helper must reject the old identity, even while the GUI
    // still exposes the preceding A1 snapshot.
    auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    key(1282);const auto staleResult=selected.size();QVERIFY(owned.selectTable(owned.documentEpoch()));
    QVERIFY(owned.tableSelectionPending() && !owned.selectTable(owned.documentEpoch()));
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),staleResult+1,10000);
    QVERIFY(!selected.last()[2].toBool() && !owned.dirty());
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableSelectionAvailable(),10000);
#endif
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
#ifdef Q_OS_UNIX
    // A caller deadline owns the UI ticket. A later native completion is
    // ignored and the operation remains blocked until an explicit reopen.
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeLate=qScopeGuard([&]{::kill(pid,SIGCONT);});selectionResult=selected.size();
    QVERIFY(owned.selectTable(owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),selectionResult+1,17000);
    QVERIFY(!selected.last()[2].toBool() && owned.tableSelectionError().contains("timed out"));
    QVERIFY(!owned.tableSelectionPending() && !owned.tableSelectionAvailable() && !owned.dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);resumeLate.dismiss();QTest::qWait(1000);
    QCOMPARE(selected.size(),selectionResult+1);QVERIFY(!owned.dirty());
    // A helper crash while pending also clears the ticket without dirtying the
    // read-only operation; a normal reopen/restart restores fresh availability.
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeFault=qScopeGuard([&]{::kill(pid,SIGCONT);});selectionResult=selected.size();
    QVERIFY(owned.selectTable(owned.documentEpoch()));QVERIFY(::kill(pid,SIGKILL)==0);resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),selectionResult+1,10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && !owned.tableSelectionPending(),10000);
    QVERIFY(!owned.dirty() && !owned.recoveryRequired());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),30000);enterTable();
    selectionResult=selected.size();QVERIFY(owned.selectTable(owned.documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),selectionResult+1,10000);QVERIFY(selected.last()[2].toBool());
#endif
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
  void tableBorderArguments_data() {
    QTest::addColumn<QString>("preset");
    QTest::addColumn<int>("edges");
    QTest::addColumn<int>("valid");
    QTest::newRow("none") << QString("none") << 0 << 0x7f;
    QTest::newRow("left") << QString("left") << 0x1 << 0x44;
    QTest::newRow("right") << QString("right") << 0x2 << 0x48;
    QTest::newRow("left-right") << QString("left-right") << 0x3 << 0x4c;
    QTest::newRow("top") << QString("top") << 0x4 << 0x41;
    QTest::newRow("bottom") << QString("bottom") << 0x8 << 0x42;
    QTest::newRow("top-bottom") << QString("top-bottom") << 0xc << 0x43;
    QTest::newRow("outer") << QString("outer") << 0xf << 0x4f;
  }
  void tableBorderArguments() {
    QFETCH(QString,preset);QFETCH(int,edges);QFETCH(int,valid);
    const auto arguments=lm::tableBorderArguments(preset);
    QVERIFY(!arguments.isEmpty());
    const auto root=QJsonDocument::fromJson(arguments).object();
    QCOMPARE(root.size(),2);
    const auto outerObject=root["OuterBorder"].toObject();
    const auto innerObject=root["InnerBorder"].toObject();
    QCOMPARE(outerObject["type"].toString(),QString("[]any"));
    QCOMPARE(innerObject["type"].toString(),QString("[]any"));
    const auto outer=outerObject["value"].toArray();
    const auto inner=innerObject["value"].toArray();
    QCOMPARE(outer.size(),9);QCOMPARE(inner.size(),5);
    // SvxBoxItem serializes left/right/bottom/top, while the local mask keeps
    // the official popup's logical left/right/top/bottom order.
    const int orderedBits[]={0x1,0x2,0x8,0x4};
    for(int i=0;i<4;++i) {
      const auto line=outer[i].toObject();
      QCOMPARE(line["type"].toString(),QString("com.sun.star.table.BorderLine2"));
      const auto value=line["value"].toObject();
      const bool present=edges&orderedBits[i];
      QCOMPARE(value["OuterLineWidth"].toObject()["value"].toInt(),present?15:0);
      QCOMPARE(value["LineWidth"].toObject()["value"].toInt(),present?15:0);
      QCOMPARE(value["LineStyle"].toObject()["value"].toInt(),present?0:-1);
    }
    QCOMPARE(inner[3].toObject()["value"].toInt(),valid);
    QVERIFY(lm::isTableBorderPreset(preset));
    QVERIFY(!lm::isTableBorderPreset("diagonal"));
    QVERIFY(lm::tableBorderArguments("diagonal").isEmpty());
  }
  void tableCellBackgroundArguments() {
    QCOMPARE(lm::canonicalTableCellBackground("none"),QString("none"));
    QCOMPARE(lm::canonicalTableCellBackground("#FFBF00"),QString("#ffbf00"));
    QCOMPARE(lm::canonicalTableCellBackground("#000000"),QString("#000000"));
    QVERIFY(lm::canonicalTableCellBackground("automatic").isEmpty());
    QVERIFY(lm::canonicalTableCellBackground("#fff").isEmpty());
    QVERIFY(lm::canonicalTableCellBackground("#gg0000").isEmpty());
    const auto noFill=QJsonDocument::fromJson(
        lm::tableCellBackgroundArguments("none")).object();
    const auto noFillValue=noFill["TableCellBackgroundColor.Color"].toObject();
    QCOMPARE(noFillValue["type"].toString(),QString("long"));
    QCOMPARE(noFillValue["value"].toInt(),-1);
    const auto gold=QJsonDocument::fromJson(
        lm::tableCellBackgroundArguments("#FFBF00")).object();
    const auto goldValue=gold["TableCellBackgroundColor.Color"].toObject();
    QCOMPARE(goldValue["type"].toString(),QString("long"));
    QCOMPARE(goldValue["value"].toInt(),0xffbf00);
    QVERIFY(lm::tableCellBackgroundArguments("transparent").isEmpty());
  }
  void tableCellVerticalAlignmentContract() {
    QCOMPARE(lm::tableCellVerticalAlignmentUno("top"),
             QString(".uno:CellVertTop"));
    QCOMPARE(lm::tableCellVerticalAlignmentUno("center"),
             QString(".uno:CellVertCenter"));
    QCOMPARE(lm::tableCellVerticalAlignmentUno("bottom"),
             QString(".uno:CellVertBottom"));
    QVERIFY(lm::tableCellVerticalAlignmentUno("middle").isEmpty());
    QVERIFY(lm::isTableCellVerticalAlignmentCommand(".uno:CellVertTop"));
    QVERIFY(lm::isTableCellVerticalAlignmentCommand(".uno:CellVertCenter"));
    QVERIFY(lm::isTableCellVerticalAlignmentCommand(".uno:CellVertBottom"));
    QVERIFY(!lm::isTableCellVerticalAlignmentCommand(".uno:CenterPara"));
  }
  void tableCellBackgroundWorkflow() {
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/table cell background",source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),
        saved(&owned,&lm::DocumentSession::saved),
        backgrounds(&owned,&lm::DocumentSession::tableCellBackgroundFinished),
        states(&owned,&lm::DocumentSession::commandState);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto enterTable=[&] {
      const auto from=results.size();owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration()>0,10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableCellBackgroundAvailable(),10000);
    };
    QVERIFY(!owned.setTableCellBackground("#ffbf00",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    auto from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    from=results.size();QVERIFY(owned.insertTable(1,1,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));
    owned.paste("Background cell 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("Background cell 中文"));
    const auto baseline=prefix+" baseline.odt",colored=prefix+" gold.odt",
        undone=prefix+" undo.odt",redone=prefix+" redo.odt",
        reopened=prefix+" reopened.odt",nofill=prefix+" no fill.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    const auto epoch=owned.documentEpoch(),generation=owned.tableContextGeneration();
    QVERIFY(!owned.setTableCellBackground("#fff",epoch,generation));
    QVERIFY(!owned.setTableCellBackground("#ffbf00",epoch-1,generation));
    QVERIFY(!owned.setTableCellBackground("#ffbf00",epoch,generation+1));
    from=results.size();owned.command(".uno:TableCellBackgroundColor",lm::tableCellBackgroundArguments("#ffbf00"));
    QCOMPARE(results.size(),from);QVERIFY(!owned.dirty());
#ifdef Q_OS_UNIX
    // A queued native selection invalidates the GUI cell snapshot. The worker
    // must reject it and release the speculative dirty reservation.
    auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    owned.command(".uno:SelectAll");const auto staleFrom=backgrounds.size();
    QVERIFY(owned.setTableCellBackground("#ffbf00",epoch,generation));
    QVERIFY(owned.tableCellBackgroundPending() && owned.dirty());
    QVERIFY(!owned.setTableCellBackground("none",epoch,generation));
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),staleFrom+1,10000);
    QVERIFY(!backgrounds.last()[3].toBool() && !backgrounds.last()[4].toString().isEmpty());
    QTRY_VERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
#endif
    auto requestEpoch=owned.documentEpoch();auto requestGeneration=owned.tableContextGeneration();
    auto backgroundFrom=backgrounds.size();QVERIFY(owned.setTableCellBackground("#FFBF00",requestEpoch,requestGeneration));
    QVERIFY(owned.tableCellBackgroundPending() && !owned.tableCellBackgroundAvailable() && owned.dirty());
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),backgroundFrom+1,10000);
    QCOMPARE(backgrounds.last()[0].toULongLong(),requestEpoch);QCOMPARE(backgrounds.last()[1].toULongLong(),requestGeneration);
    QCOMPARE(backgrounds.last()[2].toString(),QString("#ffbf00"));QVERIFY(backgrounds.last()[3].toBool());QVERIFY(backgrounds.last()[4].toString().isEmpty());
    auto n=saved.size();owned.save(QUrl::fromLocalFile(colored));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.open(QUrl::fromLocalFile(redone),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    n=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    backgroundFrom=backgrounds.size();QVERIFY(owned.setTableCellBackground("none",owned.documentEpoch(),owned.tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),backgroundFrom+1,10000);QVERIFY(backgrounds.last()[3].toBool());
    n=saved.size();owned.save(QUrl::fromLocalFile(nofill));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--background",fixture,baseline,colored,undone,redone,reopened,nofill});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,colored,undone,redone,reopened,nofill})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/table-cell-background.json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    QCOMPARE(bytes(source),original);
#ifdef Q_OS_UNIX
    const auto restart=prefix+" restart.odt",lateRecovery=prefix+" late recovery.odt";
    QVERIFY(QFile::copy(baseline,restart));QVERIFY(QFile::copy(baseline,lateRecovery));
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeFault=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto faultFrom=backgrounds.size();
    QVERIFY(owned.setTableCellBackground("#ffbf00",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(::kill(pid,SIGKILL)==0);resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),faultFrom+1,10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() && !owned.tableCellBackgroundPending(),10000);
    QVERIFY(!backgrounds.last()[3].toBool() && owned.dirty());
    QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protection.size(),1);
    owned.open(QUrl::fromLocalFile(restart),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),30000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeLate=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto lateFrom=backgrounds.size();
    QVERIFY(owned.setTableCellBackground("#ffbf00",owned.documentEpoch(),owned.tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),lateFrom+1,17000);
    QVERIFY(!backgrounds.last()[3].toBool() && backgrounds.last()[4].toString().contains("timed out"));
    QVERIFY(!owned.tableCellBackgroundPending() && !owned.tableCellBackgroundAvailable() && owned.dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);resumeLate.dismiss();QTest::qWait(1000);QCOMPARE(backgrounds.size(),lateFrom+1);
    owned.open(QUrl::fromLocalFile(lateRecovery),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),20000);enterTable();
#endif
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes=bytes(readonly);owned.open(QUrl::fromLocalFile(readonly),true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(),20000);
    from=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!owned.tableCellBackgroundAvailable());
    QVERIFY(!owned.setTableCellBackground("#ffbf00",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void tableLayoutWorkflow() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/table layout";
    const auto source = prefix + " 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession document(config);
    QSignalSpy prepared(&document, &lm::DocumentSession::tableLayoutPrepared),
        updated(&document, &lm::DocumentSession::tableLayoutUpdated),
        commands(&document, &lm::DocumentSession::commandResult),
        saved(&document, &lm::DocumentSession::saved);
    const auto command = [&](const char *uno) {
      const auto from = commands.size();
      document.command(QString::fromLatin1(uno));
      QTRY_VERIFY_WITH_TIMEOUT(std::any_of(commands.cbegin() + from, commands.cend(),
          [uno](const QList<QVariant> &result) {
            return QJsonDocument::fromJson(result[0].toByteArray())
                       .object().value("commandName") == QString::fromLatin1(uno);
          }), 10000);
    };
    const auto save = [&](const QString &path) {
      const auto from = saved.size();
      document.save(QUrl::fromLocalFile(path));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), from + 1, 15000);
      QVERIFY2(saved.last()[0].toBool(), qPrintable(document.error()));
    };
    quint64 ticket = 0;
    QVariantMap layout;
    const auto read = [&](const char *stage) {
      layout.clear();
      ticket = 0;
      QTRY_VERIFY2_WITH_TIMEOUT(document.tableLayoutAvailable(), stage, 15000);
      const auto from = prepared.size();
      QVERIFY(document.requestTableLayout(document.documentEpoch(),
                                          document.tableContextGeneration()));
      QVERIFY(document.tableLayoutPending());
      QVERIFY(!document.requestTableLayout(document.documentEpoch(),
                                           document.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), from + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
      ticket = prepared.last()[2].toULongLong();
      layout = prepared.last()[3].toMap();
      QVERIFY(ticket && !document.tableLayoutPending());
    };

    QVERIFY(!document.requestTableLayout(0, 0));
    document.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(document.ready(), 20000);
    QVERIFY(!document.tableLayoutAvailable() && !document.dirty());
    command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(document.tableInsertionAvailable());
    QVERIFY(document.insertTable(2, 2, document.documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(document.tableLayoutAvailable(), 10000);
    document.paste("Table geometry 中文");
    QTRY_COMPARE(document.surroundingText(), QStringLiteral("Table geometry 中文"));
    const auto baseline = prefix + " baseline.odt";
    const auto centered = prefix + " centered.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    save(baseline);
    read("first saved table");
    QVERIFY(ticket);
    QVERIFY(!document.dirty());
    QCOMPARE(layout.value("alignment").toInt(), 0);
    const auto epoch = document.documentEpoch();
    const auto generation = document.tableContextGeneration();
    QVERIFY(!document.updateTableLayout(1, 450, epoch, generation + 1, ticket));
    QVERIFY(!document.updateTableLayout(1, 450, epoch - 1, generation, ticket));
    QVERIFY(!document.updateTableLayout(1, 450, epoch, generation, ticket + 1));
    QVERIFY(!document.updateTableLayout(1, 0, epoch, generation, ticket));
    QVERIFY(!document.updateTableLayout(0, 0, epoch, generation, ticket));
    QVERIFY(!document.resizeTableColumn(0, 175, epoch, generation, ticket));
    QVERIFY(!document.updateTableLayout(2, 450, epoch, generation, ticket));
    QVERIFY(!document.updateTableLayout(3, 450, epoch, generation, ticket));
    QVERIFY(!document.dirty());

    QVERIFY(document.updateTableLayout(1, 450, epoch, generation, ticket));
    QVERIFY(document.tableLayoutPending());
    QVERIFY(!document.updateTableLayout(1, 500, epoch, generation, ticket));
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 20000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("widthHundredths").toInt(), 450);
    QVERIFY(document.dirty() && !document.dirtyStateUnknown());
    save(centered);
    command(".uno:Undo");
    save(undone);
    command(".uno:Redo");
    save(redone);
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_layout.py"),
                  baseline, centered, undone, redone});
    QVERIFY2(oracle.waitForFinished(10000) && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    document.open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(document.ready(), 20000);
    command(".uno:JumpToNextTable");
    read("reopened centered table");
    QVERIFY(ticket);
    QCOMPARE(layout.value("alignment").toInt(), 1);
    QCOMPARE(layout.value("widthHundredths").toInt(), 450);
    QVERIFY(!document.dirty());
    QCOMPARE(layout.value("columns").toMap().value("widths").toList(),
             (QVariantList{225, 225}));
    const auto columnEpoch = document.documentEpoch();
    const auto columnGeneration = document.tableContextGeneration();
    QVERIFY(!document.resizeTableColumn(0, 175, columnEpoch - 1, columnGeneration, ticket));
    QVERIFY(!document.resizeTableColumn(0, 175, columnEpoch, columnGeneration + 1, ticket));
    QVERIFY(!document.resizeTableColumn(0, 175, columnEpoch, columnGeneration, ticket + 1));
    QVERIFY(!document.resizeTableColumn(-1, 175, columnEpoch, columnGeneration, ticket));
    QVERIFY(!document.resizeTableColumn(2, 175, columnEpoch, columnGeneration, ticket));
    QVERIFY(!document.resizeTableColumn(0, 450, columnEpoch, columnGeneration, ticket));
    QVERIFY(!document.resizeTableColumn(0, 225, columnEpoch, columnGeneration, ticket));
    QVERIFY(!document.dirty());
    QVERIFY(document.resizeTableColumn(0, 175, columnEpoch, columnGeneration, ticket));
    QVERIFY(!document.resizeTableColumn(1, 255, columnEpoch, columnGeneration, ticket));
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 2, 20000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("columns").toMap().value("widths").toList(),
             (QVariantList{175, 275}));
    QVERIFY(document.dirty() && !document.dirtyStateUnknown());
    const auto newColumns = prefix + " columns.odt";
    const auto undoColumns = prefix + " columns undo.odt";
    const auto redoColumns = prefix + " columns redo.odt";
    save(newColumns);
    command(".uno:Undo");
    save(undoColumns);
    command(".uno:Redo");
    save(redoColumns);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_layout.py"),
                  "--columns", redone, newColumns, undoColumns, redoColumns});
    QVERIFY2(oracle.waitForFinished(10000) && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    document.open(QUrl::fromLocalFile(redoColumns), true);
    QTRY_VERIFY_WITH_TIMEOUT(document.ready(), 20000);
    command(".uno:JumpToNextTable");
    read("reopened column widths");
    QCOMPARE(layout.value("columns").toMap().value("widths").toList(),
             (QVariantList{175, 275}));
    QVERIFY(!document.dirty());
    const auto left = prefix + " left.odt";
    const auto right = prefix + " right.odt";
    const auto alignmentUndo = prefix + " alignment undo.odt";
    const auto alignmentRedo = prefix + " alignment redo.odt";
    const auto changeAlignment = [&](int mode) {
      const auto from = updated.size();
      QVERIFY(document.updateTableLayout(mode, 450, document.documentEpoch(),
                                         document.tableContextGeneration(), ticket));
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), from + 1, 20000);
      QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
      const auto result = updated.last()[3].toMap();
      QCOMPARE(result.value("alignment").toInt(), mode);
      QCOMPARE(result.value("widthHundredths").toInt(), 450);
      QCOMPARE(result.value("columns").toMap().value("widths").toList(),
               (QVariantList{175, 275}));
      QVERIFY(document.dirty() && !document.dirtyStateUnknown());
    };
    QVERIFY(!document.updateTableLayout(2, 425, document.documentEpoch(),
                                       document.tableContextGeneration(), ticket));
    changeAlignment(2);
    save(left);
    read("left-aligned table with asymmetric widths");
    QCOMPARE(layout.value("alignment").toInt(), 2);
    changeAlignment(3);
    save(right);
    command(".uno:Undo");
    save(alignmentUndo);
    command(".uno:Redo");
    save(alignmentRedo);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_layout.py"),
                  "--alignments", redoColumns, left, right, alignmentUndo, alignmentRedo});
    QVERIFY2(oracle.waitForFinished(10000) && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    document.open(QUrl::fromLocalFile(alignmentRedo), true);
    QTRY_VERIFY_WITH_TIMEOUT(document.ready(), 20000);
    command(".uno:JumpToNextTable");
    read("reopened right-aligned table");
    QCOMPARE(layout.value("alignment").toInt(), 3);
    QVERIFY(!document.dirty());
    document.open(QUrl::fromLocalFile(redoColumns), true);
    QTRY_VERIFY_WITH_TIMEOUT(document.ready(), 20000);
    command(".uno:JumpToNextTable");
    read("centered table before the existing helper-recovery test");

#ifdef Q_OS_UNIX
    const auto restart = prefix + " restart.odt";
    QVERIFY(QFile::copy(redone, restart));
    const auto helper = pid_t(document.engineProcessId());
    QVERIFY(helper > 0 && ::kill(helper, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(helper, SIGCONT); });
    const auto crashedEpoch = document.documentEpoch();
    const auto crashedGeneration = document.tableContextGeneration();
    const auto crashedTicket = ticket;
    QVERIFY(document.updateTableLayout(1, 525, crashedEpoch, crashedGeneration, crashedTicket));
    const auto blockedSave = prefix + " blocked.odt";
    const auto saveCount = saved.size();
    document.save(QUrl::fromLocalFile(blockedSave));
    QTRY_COMPARE(saved.size(), saveCount + 1);
    QVERIFY(!saved.last()[0].toBool() && !QFileInfo::exists(blockedSave));
    QVERIFY(::kill(helper, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(document.recoveryRequired() && !document.ready() &&
                                 !document.tableLayoutPending(), 10000);
    QVERIFY(document.dirty());

    QSignalSpy protection(&document, &lm::DocumentSession::protectedAction);
    document.close();
    QCOMPARE(protection.size(), 1);
    document.open(QUrl::fromLocalFile(restart), true);
    QTRY_VERIFY_WITH_TIMEOUT(document.ready() && !document.readOnly(), 20000);
    QVERIFY(document.documentEpoch() != crashedEpoch);
    command(".uno:GoToStartOfDoc");
    command(".uno:JumpToNextTable");
    QVERIFY(!document.updateTableLayout(1, 525, crashedEpoch, crashedGeneration, crashedTicket));
    QVERIFY(!document.resizeTableColumn(1, 300, crashedEpoch, crashedGeneration, crashedTicket));
    read("first table after helper restart");
    QVERIFY(ticket);
    QCOMPARE(layout.value("widthHundredths").toInt(), 450);
#endif

    const auto readonly = prefix + " readonly.odt";
    QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", centered, readonly});
    QVERIFY2(readonlyCopy.waitForFinished(10000) && readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    document.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(document.ready() && document.readOnly(), 20000);
    command(".uno:JumpToNextTable");
    QVERIFY(!document.tableLayoutAvailable());
    QVERIFY(!document.updateTableLayout(0, 0, document.documentEpoch(),
                                        document.tableContextGeneration(), ticket));
    QVERIFY(!document.dirty());
  }

  void tableCellVerticalAlignmentWorkflow() {
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/table cell vertical alignment",source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *vertTop=commands.get("writer.tableCellVertTop");
    auto *vertCenter=commands.get("writer.tableCellVertCenter");
    auto *vertBottom=commands.get("writer.tableCellVertBottom");
    QVERIFY(vertTop && vertCenter && vertBottom);
    QCOMPARE(vertTop->uno,QString(".uno:CellVertTop"));
    QCOMPARE(vertCenter->uno,QString(".uno:CellVertCenter"));
    QCOMPARE(vertBottom->uno,QString(".uno:CellVertBottom"));
    const auto verifyActionOnly=[&](bool expectedEnabled) {
      for(auto *cmd:{vertTop,vertCenter,vertBottom}) {
        QCOMPARE(cmd->category,QString("Table"));
        QVERIFY(cmd->shortcut.isEmpty() && cmd->arguments.isEmpty());
        QVERIFY(!cmd->checkable && !cmd->requiresValue);
        QCOMPARE(cmd->enabled,expectedEnabled);
        QVERIFY(!cmd->stateObserved && !cmd->checked && cmd->value.isEmpty());
      }
    };
    verifyActionOnly(false);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),
        saved(&owned,&lm::DocumentSession::saved),
        alignments(&owned,&lm::DocumentSession::tableCellVerticalAlignmentFinished),
        structureRejected(&owned,&lm::DocumentSession::tableStructureRejected);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto enterTable=[&] {
      const auto from=results.size();owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration()>0,10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableCellVerticalAlignmentAvailable(),10000);
    };
    QVERIFY(!owned.setTableCellVerticalAlignment("center",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!commands.trigger("writer.tableCellVertCenter"));
    QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    verifyActionOnly(false);
    auto from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    from=results.size();QVERIFY(owned.insertTable(1,1,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));
    owned.paste("Alignment cell 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("Alignment cell 中文"));
    const auto baseline=prefix+" baseline.odt",
        afterSessionAttacks=prefix+" after-session-attacks.odt",
        centered=prefix+" center.odt",
        undone=prefix+" undo.odt",redone=prefix+" redo.odt",
        reopened=prefix+" reopened.odt",bottom=prefix+" bottom.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    verifyActionOnly(true);
    // Synthetic or future LOK state callbacks must never mark action-only
    // vertical alignment commands as observed or checked.
    emit owned.commandState(".uno:CellVertTop","true");
    emit owned.commandState(".uno:CellVertCenter","enabled");
    emit owned.commandState(".uno:CellVertBottom","disabled");
    verifyActionOnly(true);
    {
      const auto initEpoch=owned.documentEpoch(),initGeneration=owned.tableContextGeneration();
      QVERIFY(!owned.setTableCellVerticalAlignment("middle",initEpoch,initGeneration));
      QVERIFY(!owned.setTableCellVerticalAlignment("center",initEpoch-1,initGeneration));
      QVERIFY(!owned.setTableCellVerticalAlignment("center",initEpoch,initGeneration+1));
    }
    const QString nulUno=QString::fromLatin1(".uno:CellVertCenter\0x",21);
    const QByteArray nulArgs("{\"a\":\"b\0c\"}",11);
    QVERIFY(nulUno.contains(QChar('\0')) && nulArgs.contains('\0'));
    // DocumentSession::command() must reject canonical, case-variant,
    // query/fragment, dot-suffix, punctuation, embedded-NUL, whitespace, and
    // malformed/non-object JSON args raw-UNO attacks cleanly before
    // markEdited(), leaving dirty()==false, worker alive, and ODF unmutated.
    from=results.size();
    for(const QString &attack:{
        QStringLiteral(".uno:CellVertCenter"),
        QStringLiteral(".uno:cellvertcenter"),
        QStringLiteral(".UNO:CellVertCenter"),
        QStringLiteral(".UNO:CellVertBottom"),
        QStringLiteral(".uno:tablesort"),
        QStringLiteral(".uno:sortdialog"),
        QStringLiteral(".uno:insertcaptiondialog"),
        QStringLiteral(".uno:CellVertTop?"),
        QStringLiteral(".uno:CellVertCenter?a=b"),
        QStringLiteral(".uno:InsertCaptionDialog?"),
        QStringLiteral(".uno:InsertCaptionDialog?a=1"),
        QStringLiteral(".uno:TableSort?x=1"),
        QStringLiteral(".uno:CellVertCenter#frag"),
        QStringLiteral(".uno:CellVertCenter."),
        QStringLiteral(".uno:CellVertCenter.foo"),
        QStringLiteral(".uno:CellVertBottom."),
        QStringLiteral(".uno:InsertCaptionDialog."),
        QStringLiteral(".uno:TableSort."),
        QStringLiteral(".uno:SortDialog."),
        QStringLiteral(".uno:CellVertCenter;a=1"),
        QStringLiteral(".uno:CellVertCenter:foo"),
        QStringLiteral(".uno:CellVertCenter=1"),
        nulUno,
        QStringLiteral(".uno:CellVertCenter "),
        QStringLiteral(" .uno:CellVertCenter"),
    }) {
      owned.command(attack);
      QCOMPARE(results.size(),from);
      QVERIFY2(!owned.dirty(),qPrintable(attack));
    }
    const QList<QByteArray> malformedArgsList={
        nulArgs,
        QByteArrayLiteral("{not json"),
        QByteArrayLiteral("[1,2]"),
        QByteArrayLiteral("123"),
        QByteArrayLiteral("{} trailing"),
        QByteArrayLiteral("{\"a\":\"\\ud800\"}"),
        QByteArrayLiteral("{\"a\":\"\\udfff\"}"),
        QByteArrayLiteral("{\"a\":\"\\ud800\\u0041\"}"),
        QByteArrayLiteral("{\"a\":\"\\udc00\\ud800\"}"),
        QByteArrayLiteral("{\"\\ud800\":\"ok\"}"),
        QByteArrayLiteral("{\"a\":\"\\ud800\",\"a\":\"ok\"}"),
        QByteArray("{\"a\":\"\x01\"}",9),
        QByteArray("{\"a\":\"\t\"}",9),
        QByteArray("{\"\t\":\"ok\"}",10),
        QByteArrayLiteral("{\"a\":.5}"),
        QByteArrayLiteral("{\"a\":-.5}"),
        QByteArrayLiteral("{\"a\":1.}"),
        QByteArrayLiteral("{\"a\":0.}"),
        QByteArrayLiteral("{\"a\":-1.}"),
        QByteArrayLiteral("{\"a\":1.e2}"),
        QByteArrayLiteral("{\"a\":1.,\"a\":1}"),
    };
    const QList<QByteArray> validJsonArgsList={
        QByteArrayLiteral("{}"),
        QByteArrayLiteral("{\"a\":\"\\ud83d\\ude00\"}"),
        QByteArrayLiteral("{\"a\":\"\\\\ud800\"}"),
        QByteArrayLiteral("{\"a\":\"\\t\"}"),
        QByteArrayLiteral("  \n\t { \r\n } \t "),
        QByteArrayLiteral("{\"a\":1.5,\"b\":-0.5,\"c.d\":\".5 1.\"}"),
    };
    for(const QByteArray &badArgs:malformedArgsList) {
      owned.command(QStringLiteral(".uno:CellVertCenter"),badArgs);
      QCOMPARE(results.size(),from);
      QVERIFY2(!owned.dirty(),badArgs.constData());
      owned.command(QStringLiteral(".uno:Bold"),badArgs);
      QCOMPARE(results.size(),from);
      QVERIFY2(!owned.dirty(),badArgs.constData());
    }
    // Exact-case typed changeTextCase() must reject non-canonical UNO casing
    // with "Unsupported text-case command" and never set dirty.
    QVERIFY(!owned.changeTextCase(QStringLiteral(".UNO:ChangeCaseToUpper"),
                                  owned.documentEpoch(),
                                  owned.textContextGeneration()));
    QCOMPARE(owned.error(),QStringLiteral("Unsupported text-case command"));
    QCOMPARE(owned.textCaseError(),
             QStringLiteral("Unsupported text-case command"));
    QVERIFY(!owned.dirty());
    QVERIFY(!owned.changeTextCase(QStringLiteral(".uno:changecasetoupper"),
                                  owned.documentEpoch(),
                                  owned.textContextGeneration()));
    QCOMPARE(owned.error(),QStringLiteral("Unsupported text-case command"));
    QVERIFY(!owned.dirty());
    QTest::qWait(50);
    QCOMPARE(results.size(),from);
    QVERIFY(!owned.dirty() && owned.ready() && !owned.recoveryRequired());
    {
      const int savedBeforeAttacks=saved.size();
      owned.save(QUrl::fromLocalFile(afterSessionAttacks));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(),savedBeforeAttacks+1,10000);
      QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    }
    // Valid RFC 8259 JSON edge strings (valid astral surrogate pair, escaped
    // backslash, escaped tab, and whitespace outside strings) must still be
    // accepted on .uno:Bold without false rejection or worker crash.
    for(const QByteArray &validArgs:validJsonArgsList) {
      const int boldFrom=results.size();
      owned.command(QStringLiteral(".uno:Bold"),validArgs);
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Bold",boldFrom),10000);
      QVERIFY2(owned.ready() && !owned.recoveryRequired(),validArgs.constData());
    }
    // Lowercase valid Navigation/ReadOnly commands on a clean DocumentSession
    // must never stick dirty()==true.
    owned.open(QUrl::fromLocalFile(baseline),true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    QVERIFY(!owned.dirty());
    owned.command(QStringLiteral(".uno:selectall"));
    QVERIFY(!owned.dirty());
    owned.command(QStringLiteral(".uno:copy"));
    QVERIFY(!owned.dirty());
    from=results.size();
    owned.command(QStringLiteral(".uno:GoToStartOfDoc"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:GoToStartOfDoc",from),10000);
    QVERIFY(!owned.dirty());
    from=results.size();
    owned.command(QStringLiteral(".uno:jumptonexttable"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:jumptonexttable",from),10000);
    QVERIFY(!owned.dirty());
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration()>0,10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableCellVerticalAlignmentAvailable(),10000);
    const auto epoch=owned.documentEpoch(),generation=owned.tableContextGeneration();
    // Direct worker-side raw-UNO guard: bypassing DocumentSession::command()
    // must still emit editUnchanged and never dispatch raw UNO commands.
    {
      auto rawConfig=lm::RuntimeConfig::discover();
      rawConfig.profile=prefix+" raw-guard profile";
      lm::LibreOfficeEngine native(rawConfig,std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy rawOpened(&native,&lm::LibreOfficeEngine::opened),
          rawCallbacks(&native,&lm::LibreOfficeEngine::callback),
          rawUnchanged(&native,&lm::LibreOfficeEngine::editUnchanged),
          rawFailed(&native,&lm::LibreOfficeEngine::failed),
          rawShutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
      auto closeNative=qScopeGuard([&]{
        native.shutdown();
        rawShutdown.wait(10000);
      });
      native.open(baseline,1);
      QTRY_VERIFY_WITH_TIMEOUT(!rawOpened.isEmpty(),20000);
      const auto rawReceipt=[&](const QString &name,int since) {
        for(int i=since;i<rawCallbacks.size();++i)
          if(rawCallbacks[i][1].toInt()==LOK_CALLBACK_UNO_COMMAND_RESULT &&
             QJsonDocument::fromJson(rawCallbacks[i][2].toByteArray()).object()["commandName"]==name)
            return true;
        return false;
      };
      int cbFrom=rawCallbacks.size();
      native.command(".uno:JumpToNextTable",{},0);
      QTRY_VERIFY_WITH_TIMEOUT(rawReceipt(".uno:JumpToNextTable",cbFrom),10000);
      const auto assertRawBlocked=[&](const QString &uno,const QByteArray &args,
                                      const char *reason,quint64 rawIntent) {
        const int beforeUnchanged=rawUnchanged.size();
        const int beforeGuardCallbacks=rawCallbacks.size();
        native.command(uno,args,rawIntent);
        QTRY_COMPARE_WITH_TIMEOUT(rawUnchanged.size(),beforeUnchanged+1,5000);
        QCOMPARE(rawUnchanged.last()[0].toULongLong(),quint64(1));
        QCOMPARE(rawUnchanged.last()[1].toULongLong(),rawIntent);
        QCOMPARE(rawUnchanged.last()[2].toString(),QString::fromLatin1(reason));
        QCOMPARE(rawFailed.size(),0);
        QTest::qWait(25);
        for(int i=beforeGuardCallbacks;i<rawCallbacks.size();++i) {
          const int type=rawCallbacks[i][1].toInt();
          const QByteArray payload=rawCallbacks[i][2].toByteArray();
          QVERIFY2(type!=LOK_CALLBACK_UNO_COMMAND_RESULT,payload.constData());
          QVERIFY2(type!=LOK_CALLBACK_JSDIALOG,payload.constData());
          if(type==LOK_CALLBACK_STATE_CHANGED)
            QVERIFY2(payload!=".uno:ModifiedStatus=true",payload.constData());
        }
      };
      constexpr auto kMalformed="Malformed UNO command rejected";
      constexpr auto kVertReason="Cell vertical alignment requires the typed cell-context API";
      constexpr auto kCaptionReason="Caption insertion requires the typed dialog API";
      constexpr auto kSortReason="Sort requires the typed Sort API";
      quint64 rawIntent=100;
      for(const auto &[uno,reason]:std::initializer_list<std::pair<QString,const char *>>{
          {QStringLiteral(".uno:CellVertTop"),kVertReason},
          {QStringLiteral(".uno:CellVertCenter"),kVertReason},
          {QStringLiteral(".uno:CellVertBottom"),kVertReason},
          {QStringLiteral(".uno:InsertCaptionDialog"),kCaptionReason},
          {QStringLiteral(".uno:cellvertcenter"),kVertReason},
          {QStringLiteral(".uno:insertcaptiondialog"),kCaptionReason},
          {QStringLiteral(".UNO:CellVertCenter"),kMalformed},
          {QStringLiteral(".UNO:CellVertBottom"),kMalformed},
          {QStringLiteral(".uno:CellVertTop?"),kMalformed},
          {QStringLiteral(".uno:CellVertCenter?a=b"),kMalformed},
          {QStringLiteral(".uno:InsertCaptionDialog?"),kMalformed},
          {QStringLiteral(".uno:InsertCaptionDialog?a=1"),kMalformed},
          {QStringLiteral(".uno:CellVertCenter#frag"),kMalformed},
          {QStringLiteral(".uno:CellVertCenter."),kMalformed},
          {QStringLiteral(".uno:CellVertCenter.foo"),kMalformed},
          {QStringLiteral(".uno:CellVertBottom."),kMalformed},
          {QStringLiteral(".uno:InsertCaptionDialog."),kMalformed},
          {QStringLiteral(".uno:CellVertCenter;a=1"),kMalformed},
          {QStringLiteral(".uno:CellVertCenter:foo"),kMalformed},
          {QStringLiteral(".uno:CellVertCenter=1"),kMalformed},
          {nulUno,kMalformed},
      })
        assertRawBlocked(uno,{},reason,++rawIntent);
      for(const QByteArray &badArgs:malformedArgsList) {
        assertRawBlocked(QStringLiteral(".uno:CellVertCenter"),badArgs,kMalformed,++rawIntent);
        assertRawBlocked(QStringLiteral(".uno:Bold"),badArgs,kMalformed,++rawIntent);
      }
      cbFrom=rawCallbacks.size();
      native.command(".uno:SelectAll",{},0);
      QTRY_VERIFY_WITH_TIMEOUT(rawReceipt(".uno:SelectAll",cbFrom),10000);
      for(const auto &[uno,reason]:std::initializer_list<std::pair<QString,const char *>>{
          {QStringLiteral(".uno:TableSort"),kSortReason},
          {QStringLiteral(".uno:SortDialog"),kSortReason},
          {QStringLiteral(".uno:tablesort"),kSortReason},
          {QStringLiteral(".uno:sortdialog"),kSortReason},
          {QStringLiteral(".uno:TableSort?x=1"),kMalformed},
          {QStringLiteral(".uno:TableSort."),kMalformed},
          {QStringLiteral(".uno:SortDialog."),kMalformed},
          // Whitespace hazards followed immediately by an exact canary prove
          // zero worker crash or deadlock.
          {QStringLiteral(".uno:CellVertCenter "),kMalformed},
          {QStringLiteral(" .uno:CellVertCenter"),kMalformed},
          {QStringLiteral(".uno:CellVertTop"),kVertReason},
      })
        assertRawBlocked(uno,{},reason,++rawIntent);
      QCOMPARE(rawFailed.size(),0);
      for(const QByteArray &validArgs:validJsonArgsList) {
        const int beforeUnchanged=rawUnchanged.size();
        cbFrom=rawCallbacks.size();
        native.command(QStringLiteral(".uno:Bold"),validArgs,++rawIntent);
        QTRY_VERIFY_WITH_TIMEOUT(rawReceipt(".uno:Bold",cbFrom),10000);
        QCOMPARE(rawUnchanged.size(),beforeUnchanged);
        QCOMPARE(rawFailed.size(),0);
      }
      native.shutdown();
      QTRY_VERIFY_WITH_TIMEOUT(!rawShutdown.isEmpty(),10000);
      QVERIFY2(rawShutdown.last()[0].toBool(),
               "Worker shutdown must acknowledge cleanly without deadlock");
      closeNative.dismiss();
    }
#ifdef Q_OS_UNIX
    // A queued native selection invalidates the GUI cell snapshot. The worker
    // must reject it and release the speculative dirty reservation.
    auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    owned.command(".uno:SelectAll");const auto staleFrom=alignments.size();
    QVERIFY(owned.setTableCellVerticalAlignment("center",epoch,generation));
    QVERIFY(owned.tableCellVerticalAlignmentPending() && owned.dirty());
    QVERIFY(!owned.setTableCellVerticalAlignment("bottom",epoch,generation));
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),staleFrom+1,10000);
    QVERIFY(!alignments.last()[3].toBool() && !alignments.last()[4].toString().isEmpty());
    QTRY_VERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
#endif
    auto requestEpoch=owned.documentEpoch();auto requestGeneration=owned.tableContextGeneration();
    auto alignmentFrom=alignments.size();
    QVERIFY(commands.trigger("writer.tableCellVertCenter"));
    QCOMPARE(structureRejected.size(),0);
    QVERIFY(owned.tableCellVerticalAlignmentPending() && !owned.tableCellVerticalAlignmentAvailable() && owned.dirty());
    verifyActionOnly(false);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),alignmentFrom+1,10000);
    QCOMPARE(alignments.last()[0].toULongLong(),requestEpoch);QCOMPARE(alignments.last()[1].toULongLong(),requestGeneration);
    QCOMPARE(alignments.last()[2].toString(),QString("center"));QVERIFY(alignments.last()[3].toBool());QVERIFY(alignments.last()[4].toString().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableCellVerticalAlignmentAvailable(),10000);
    verifyActionOnly(true);
    auto n=saved.size();owned.save(QUrl::fromLocalFile(centered));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.open(QUrl::fromLocalFile(redone),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    n=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    alignmentFrom=alignments.size();QVERIFY(commands.trigger("writer.tableCellVertBottom"));
    QCOMPARE(structureRejected.size(),0);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),alignmentFrom+1,10000);
    QCOMPARE(alignments.last()[2].toString(),QString("bottom"));QVERIFY(alignments.last()[3].toBool());
    n=saved.size();owned.save(QUrl::fromLocalFile(bottom));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--vertical-alignment",fixture,baseline,centered,undone,redone,reopened,bottom});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    {
      QProcess attackOracle;attackOracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--vertical-alignment",fixture,afterSessionAttacks,centered,undone,redone,reopened,bottom});
      QVERIFY(attackOracle.waitForFinished(10000));QVERIFY2(attackOracle.exitCode()==0,attackOracle.readAllStandardError().constData());
    }
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,centered,undone,redone,reopened,bottom})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/table-cell-vertical-alignment.json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    QCOMPARE(bytes(source),original);
#ifdef Q_OS_UNIX
    const auto restart=prefix+" restart.odt",lateRecovery=prefix+" late recovery.odt";
    QVERIFY(QFile::copy(baseline,restart));QVERIFY(QFile::copy(baseline,lateRecovery));
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeFault=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto faultFrom=alignments.size();
    QVERIFY(owned.setTableCellVerticalAlignment("center",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(::kill(pid,SIGKILL)==0);resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),faultFrom+1,10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() && !owned.tableCellVerticalAlignmentPending(),10000);
    QVERIFY(!alignments.last()[3].toBool() && owned.dirty());
    QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protection.size(),1);
    owned.open(QUrl::fromLocalFile(restart),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),30000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeLate=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto lateFrom=alignments.size();
    QVERIFY(owned.setTableCellVerticalAlignment("center",owned.documentEpoch(),owned.tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),lateFrom+1,17000);
    QVERIFY(!alignments.last()[3].toBool() && alignments.last()[4].toString().contains("timed out"));
    QVERIFY(!owned.tableCellVerticalAlignmentPending() && !owned.tableCellVerticalAlignmentAvailable() && owned.dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);resumeLate.dismiss();QTest::qWait(1000);QCOMPARE(alignments.size(),lateFrom+1);
    owned.open(QUrl::fromLocalFile(lateRecovery),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),20000);enterTable();
#endif
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes=bytes(readonly);owned.open(QUrl::fromLocalFile(readonly),true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(),20000);
    from=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:CellVertCenter")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!owned.tableCellVerticalAlignmentAvailable());
    verifyActionOnly(false);
    QVERIFY(!commands.trigger("writer.tableCellVertCenter"));
    QVERIFY(!owned.setTableCellVerticalAlignment("center",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void tableBorderWorkflow() {
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=work.path()+"/table borders",source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    auto config=lm::RuntimeConfig::discover();config.profile=prefix+" profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned,&lm::DocumentSession::commandResult),
        saved(&owned,&lm::DocumentSession::saved),
        borders(&owned,&lm::DocumentSession::tableBorderFinished),
        states(&owned,&lm::DocumentSession::commandState);
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    const auto state=[&](const QString &name){for(int i=states.size()-1;i>=0;--i)if(states[i][0].toString()==name)return states[i][1].toString();return QString();};
    const auto enterTable=[&] {
      const auto from=results.size();owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration()>0,10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableBorderAvailable(),10000);
    };
    QVERIFY(!owned.setTableBorder("outer",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),20000);
    auto from=results.size();owned.command(".uno:GoToEndOfDoc");QTRY_VERIFY(receipt(".uno:GoToEndOfDoc",from));
    from=results.size();QVERIFY(owned.insertTable(1,1,owned.documentEpoch()));QTRY_VERIFY(receipt(".uno:InsertTable",from));
    owned.paste("Border cell 中文");QTRY_COMPARE(owned.surroundingText(),QStringLiteral("Border cell 中文"));
    const auto baseline=prefix+" baseline.odt",none=prefix+" none.odt",outer=prefix+" outer.odt",
        undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    owned.save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    QTRY_COMPARE(state(".uno:Undo"),QStringLiteral("disabled"));
    const auto epoch=owned.documentEpoch(),generation=owned.tableContextGeneration();
    QVERIFY(!owned.setTableBorder("diagonal",epoch,generation));
    QVERIFY(!owned.setTableBorder("none",epoch-1,generation));
    QVERIFY(!owned.setTableBorder("none",epoch,generation+1));
    from=results.size();owned.command(".uno:SetBorderStyle",lm::tableBorderArguments("none"));
    owned.command(".uno:TableDialog");QCOMPARE(results.size(),from);QVERIFY(!owned.dirty());
#ifdef Q_OS_UNIX
    // A queued native selection invalidates the GUI cell snapshot. The worker
    // must reject it and release the speculative dirty reservation.
    auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    owned.command(".uno:SelectAll");const auto staleFrom=borders.size();
    QVERIFY(owned.setTableBorder("none",epoch,generation));
    QVERIFY(owned.tableBorderPending() && owned.dirty());
    QVERIFY(!owned.setTableBorder("outer",epoch,generation));
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(borders.size(),staleFrom+1,10000);
    QVERIFY(!borders.last()[3].toBool() && !borders.last()[4].toString().isEmpty());
    QTRY_VERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
#endif
    auto requestEpoch=owned.documentEpoch();auto requestGeneration=owned.tableContextGeneration();
    auto borderFrom=borders.size();QVERIFY(owned.setTableBorder("none",requestEpoch,requestGeneration));
    QVERIFY(owned.tableBorderPending() && !owned.tableBorderAvailable() && owned.dirty());
    QTRY_COMPARE_WITH_TIMEOUT(borders.size(),borderFrom+1,10000);
    QCOMPARE(borders.last()[0].toULongLong(),requestEpoch);QCOMPARE(borders.last()[1].toULongLong(),requestGeneration);
    QCOMPARE(borders.last()[2].toString(),QString("none"));QVERIFY(borders.last()[3].toBool());QVERIFY(borders.last()[4].toString().isEmpty());
    auto n=saved.size();owned.save(QUrl::fromLocalFile(none));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    // Border changes and saving preserve the same cell geometry and caret.
    // The already revalidated context stays usable for a second preset.
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableBorderAvailable(),10000);
    requestEpoch=owned.documentEpoch();requestGeneration=owned.tableContextGeneration();borderFrom=borders.size();
    QVERIFY(owned.setTableBorder("outer",requestEpoch,requestGeneration));
    QTRY_COMPARE_WITH_TIMEOUT(borders.size(),borderFrom+1,10000);QVERIFY(borders.last()[3].toBool());
    n=saved.size();owned.save(QUrl::fromLocalFile(outer));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from=results.size();owned.command(".uno:Undo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    from=results.size();owned.command(".uno:Redo");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo",from),10000);
    n=saved.size();owned.save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    owned.open(QUrl::fromLocalFile(redone),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);
    n=saved.size();owned.save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--border",fixture,baseline,none,outer,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,none,outer,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/table-border.json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    QCOMPARE(bytes(source),original);
#ifdef Q_OS_UNIX
    const auto restart=prefix+" restart.odt",lateRecovery=prefix+" late recovery.odt";
    QVERIFY(QFile::copy(baseline,restart));QVERIFY(QFile::copy(baseline,lateRecovery));
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeFault=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto faultFrom=borders.size();
    QVERIFY(owned.setTableBorder("none",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(::kill(pid,SIGKILL)==0);resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(borders.size(),faultFrom+1,10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() && !owned.tableBorderPending(),10000);
    QVERIFY(!borders.last()[3].toBool() && owned.dirty());
    QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protection.size(),1);
    owned.open(QUrl::fromLocalFile(restart),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),30000);enterTable();
    pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resumeLate=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto lateFrom=borders.size();
    QVERIFY(owned.setTableBorder("none",owned.documentEpoch(),owned.tableContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(borders.size(),lateFrom+1,17000);
    QVERIFY(!borders.last()[3].toBool() && borders.last()[4].toString().contains("timed out"));
    QVERIFY(!owned.tableBorderPending() && !owned.tableBorderAvailable() && owned.dirty());
    QVERIFY(::kill(pid,SIGCONT)==0);resumeLate.dismiss();QTest::qWait(1000);QCOMPARE(borders.size(),lateFrom+1);
    owned.open(QUrl::fromLocalFile(lateRecovery),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),20000);enterTable();
#endif
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes=bytes(readonly);owned.open(QUrl::fromLocalFile(readonly),true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(),20000);
    from=results.size();owned.command(".uno:JumpToNextTable");QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable",from),10000);
    QMetaObject::invokeMethod(&owned,"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!owned.tableBorderAvailable());
    QVERIFY(!owned.setTableBorder("none",owned.documentEpoch(),owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());QCOMPARE(bytes(readonly),readonlyBytes);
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
#ifdef Q_OS_UNIX
    // The GUI snapshot can become stale while a native selection is queued.
    // The worker must revalidate selection/context and clear the reserved edit.
    auto pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    auto resume=qScopeGuard([&]{::kill(pid,SIGCONT);});
    owned.command(".uno:SelectAll");const auto staleFrom=split.size();
    QVERIFY(owned.splitTableCell(2,horizontal,proportional,epoch,generation));
    QVERIFY(owned.splitTableCellPending() && owned.dirty());
    QVERIFY(!owned.splitTableCell(2,horizontal,proportional,epoch,generation));
    QVERIFY(::kill(pid,SIGCONT)==0);resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(split.size(),staleFrom+1,10000);
    QVERIFY(!split.last()[5].toBool());QTRY_VERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
#endif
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
#ifdef Q_OS_UNIX
    if(mode=="horizontal") {
      const auto restart=prefix+" restart.odt",lateRecovery=prefix+" late recovery.odt";
      QVERIFY(QFile::copy(baseline,restart));QVERIFY(QFile::copy(baseline,lateRecovery));
      // A helper loss after reservation keeps dirty protection and clears the
      // transport ticket. The killed process leaves its document lock behind,
      // so recovery uses an independent controlled copy rather than bypassing
      // LibreOffice's lock-file safety.
      owned.open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready(),20000);enterTable();
      pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
      auto resumeFault=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto faultFrom=split.size();
      QVERIFY(owned.splitTableCell(2,true,false,owned.documentEpoch(),owned.tableContextGeneration()));
      QVERIFY(::kill(pid,SIGKILL)==0);resumeFault.dismiss();
      QTRY_COMPARE_WITH_TIMEOUT(split.size(),faultFrom+1,10000);
      QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() && !owned.splitTableCellPending(),10000);
      QVERIFY(!split.last()[5].toBool() && owned.dirty());
      QSignalSpy protection(&owned,&lm::DocumentSession::protectedAction);owned.close();QCOMPARE(protection.size(),1);
      owned.open(QUrl::fromLocalFile(restart),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),30000);enterTable();
      // The caller deadline owns the request. A later worker result cannot
      // clear dirty or re-enable the operation until an explicit reopen.
      pid=pid_t(owned.engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
      auto resumeLate=qScopeGuard([&]{::kill(pid,SIGCONT);});const auto lateFrom=split.size();
      QVERIFY(owned.splitTableCell(2,true,false,owned.documentEpoch(),owned.tableContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(split.size(),lateFrom+1,17000);
      QVERIFY(!split.last()[5].toBool() && split.last()[6].toString().contains("timed out"));
      QVERIFY(!owned.splitTableCellPending() && !owned.splitTableCellAvailable() && owned.dirty());
      QVERIFY(::kill(pid,SIGCONT)==0);resumeLate.dismiss();QTest::qWait(1000);QCOMPARE(split.size(),lateFrom+1);
      owned.open(QUrl::fromLocalFile(lateRecovery),true);QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(),20000);enterTable();
    }
#endif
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
  void tableToTextWorkflow() {
    const QString uno = QStringLiteral(".uno:ConvertTableToText");
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/table to text";
    const auto source = prefix + " source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        converted(&owned, &lm::DocumentSession::tableToTextFinished),
        states(&owned, &lm::DocumentSession::commandState);
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName").toString() == name)
          return true;
      return false;
    };
    const auto state = [&](const QString &name) {
      QString value;
      for (const auto &item : states)
        if (item[0].toString() == name)
          value = item[1].toString();
      return value;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto enterTable = [&] {
      const auto from = results.size();
      owned.command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0, 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.tableToTextAvailable(), 10000);
    };

    QVERIFY(!owned.convertTableToText("\t", owned.documentEpoch(),
                                      owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());
    owned.open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.tableInsertionAvailable(),
                             20000);
    auto from = results.size();
    owned.command(".uno:GoToEndOfDoc");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:GoToEndOfDoc", from), 10000);
    from = results.size();
    QVERIFY(owned.insertTable(2, 2, owned.documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable", from), 10000);
    owned.paste("A1 中文");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A1 中文"));
    key(1282);
    owned.paste("B1 value");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B1 value"));
    key(1282);
    owned.paste("A2 first");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("A2 first"));
    key(1282);
    owned.paste("B2 value");
    QTRY_COMPARE(owned.surroundingText(), QStringLiteral("B2 value"));

    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    owned.save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    QTRY_COMPARE(state(".uno:Undo"), QStringLiteral("disabled"));
    const auto epoch = owned.documentEpoch();
    const auto generation = owned.tableContextGeneration();

    // Raw UNO arguments can open native UI or bypass context guards and are
    // therefore rejected even when they happen to use the supported delimiter.
    const auto rawArguments = QJsonDocument(QJsonObject{
        {"Delimiter", QJsonObject{{"type", "string"}, {"value", "\t"}}}})
                                  .toJson(QJsonDocument::Compact);
    from = results.size();
    owned.command(uno, rawArguments);
    QCOMPARE(results.size(), from);
    QVERIFY(!owned.dirty() && owned.tableContextGeneration() == generation);
    QVERIFY(!owned.tableToTextError().isEmpty());

    QVERIFY(!owned.convertTableToText(";", epoch, generation));
    QVERIFY(!owned.convertTableToText("\t", epoch - 1, generation));
    QVERIFY(!owned.convertTableToText("\t", epoch, generation + 1));
    QVERIFY(!owned.dirty() && owned.tableContextGeneration() == generation);

#ifdef Q_OS_UNIX
    // Native selection queued ahead of the typed request invalidates the GUI
    // cell snapshot. The worker must prove a pre-dispatch no-op and release the
    // speculative edit intent rather than quarantining a clean document.
    auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    owned.command(".uno:SelectAll");
    const auto rejectedFrom = converted.size();
    QVERIFY(owned.convertTableToText("\t", epoch, generation));
    QVERIFY(owned.tableToTextPending() && owned.dirty());
    QVERIFY(!owned.convertTableToText("\t", epoch, generation));
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), rejectedFrom + 1, 10000);
    QVERIFY(!converted.last()[3].toBool());
    QVERIFY(!converted.last()[4].toString().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(!owned.dirty() && owned.ready() &&
                                 !owned.recoveryRequired(),
                             10000);
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
#endif

    const auto requestEpoch = owned.documentEpoch();
    const auto requestGeneration = owned.tableContextGeneration();
    const auto convertedFrom = converted.size();
    QVERIFY(owned.convertTableToText("\t", requestEpoch, requestGeneration));
    QVERIFY(owned.tableToTextPending() && !owned.tableToTextAvailable() &&
            owned.dirty());
    QVERIFY(!owned.convertTableToText("\t", requestEpoch,
                                      requestGeneration));
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), convertedFrom + 1, 10000);
    QCOMPARE(converted.last()[0].toULongLong(), requestEpoch);
    QCOMPARE(converted.last()[1].toULongLong(), requestGeneration);
    QCOMPARE(converted.last()[2].toString(), QStringLiteral("\t"));
    QVERIFY(converted.last()[3].toBool());
    QVERIFY(converted.last()[4].toString().isEmpty());
    QVERIFY(!owned.tableToTextPending() && !owned.tableToTextAvailable());
    QCOMPARE(owned.tableContextGeneration(), quint64(0));
    // The pinned runtime can still return the removed cell's A11y paragraph
    // immediately after conversion. It must remain unavailable until a real
    // later native selection/focus event supplies a fresh paragraph.
    QVERIFY(!owned.textContextValid());
    QVERIFY(owned.surroundingText().isEmpty());
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QTRY_COMPARE(state(".uno:Undo"), QStringLiteral("enabled"));
    QTRY_COMPARE(state(".uno:Redo"), QStringLiteral("disabled"));
    from = results.size();
    owned.command(".uno:SelectAll");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectAll", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.textContextValid(), 10000);
    // The all-document selection spans multiple paragraphs, so the focused
    // paragraph alone cannot safely describe that selection. A real follow-up
    // caret move collapses it and must restore a normal editable paragraph.
    key(1027); // com.sun.star.awt.Key.RIGHT
    QTRY_VERIFY_WITH_TIMEOUT(owned.imageInsertionAvailable(), 10000);
    QVERIFY(!owned.textSelectionValid());
    QVERIFY(!owned.tableToTextAvailable() &&
            owned.tableContextGeneration() == 0);
    QTRY_COMPARE(state(".uno:Undo"), QStringLiteral("enabled"));
    QTRY_COMPARE(state(".uno:Redo"), QStringLiteral("disabled"));

    auto saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    QTRY_COMPARE(state(".uno:Redo"), QStringLiteral("enabled"));
    QVERIFY(owned.dirty());
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    from = results.size();
    owned.command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() == 0, 10000);
    QVERIFY(owned.dirty());
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.close();
    QTRY_VERIFY(!owned.ready());
    owned.open(QUrl::fromLocalFile(redone));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    QVERIFY(!owned.dirty() && owned.tableContextGeneration() == 0);
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                  "--convert-to-text", source, baseline, applied, undone,
                  redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    const auto oracleReport = oracle.readAllStandardOutput();
    QVERIFY(!oracleReport.isEmpty());
    QCOMPARE(bytes(source), original);

#ifdef Q_OS_UNIX
    // A helper loss after the typed request was accepted leaves mutation
    // outcome ambiguous. Keep the edit intent, block Save, and require a fresh
    // helper/document epoch before Table to Text becomes available again.
    const auto restart = prefix + " restart.odt";
    QVERIFY(QFile::copy(baseline, restart));
    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    enterTable();
    const auto oldPid = pid_t(owned.engineProcessId());
    QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
    auto resumeFault = qScopeGuard([&] { ::kill(oldPid, SIGCONT); });
    const auto failureFrom = converted.size();
    QVERIFY(owned.convertTableToText("\t", owned.documentEpoch(),
                                     owned.tableContextGeneration()));
    QVERIFY(::kill(oldPid, SIGKILL) == 0);
    resumeFault.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), failureFrom + 1, 10000);
    QVERIFY(!converted.last()[3].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() &&
                                 !owned.tableToTextPending(),
                             10000);
    QVERIFY(owned.dirty() && owned.dirtyStateUnknown());
    QSignalSpy protection(&owned, &lm::DocumentSession::protectedAction);
    owned.close();
    QCOMPARE(protection.size(), 1);
    owned.open(QUrl::fromLocalFile(restart), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 30000);
    QVERIFY(owned.engineProcessId() > 0 && owned.engineProcessId() != oldPid);
    enterTable();
    QVERIFY(!owned.dirty() && !owned.recoveryRequired());
#endif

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
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    from = results.size();
    owned.command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
    QMetaObject::invokeMethod(
        &owned, "commandState", Qt::DirectConnection,
        Q_ARG(QString, QString(".uno:SplitCell")),
        Q_ARG(QString, QString("enabled")));
    QVERIFY(!owned.tableToTextAvailable());
    QVERIFY(!owned.convertTableToText("\t", owned.documentEpoch(),
                                      owned.tableContextGeneration()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);

    if (const auto evidence = qEnvironmentVariable("LM_TABLE_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path : {baseline, applied, undone, redone, reopened}) {
        const auto target = evidence + "/" + QFileInfo(path).fileName();
        QVERIFY(!QFileInfo::exists(target) || QFile::remove(target));
        QVERIFY(QFile::copy(path, target));
      }
      QFile report(evidence + "/table-to-text.json");
      QVERIFY(report.open(QIODevice::WriteOnly));
      report.write(oracleReport);
    }
  }
  void textToTableContractPreflight() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    const auto prefix = work.path() + "/text to table";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    const auto readonly = prefix + " readonly.odt";
    const QString selectedText =
        QStringLiteral("A1 中文\tB1 value\nA2 first\tB2 value");
    QVERIFY(QFile::copy(fixture, source));

    const auto receipt = [](const QSignalSpy &callbacks, const QString &name,
                            int from) {
      for (int i = from; i < callbacks.size(); ++i) {
        if (callbacks[i][1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT)
          continue;
        const auto result =
            QJsonDocument::fromJson(callbacks[i][2].toByteArray()).object();
        if (result.value("commandName").toString() == name)
          return result;
      }
      return QJsonObject();
    };
    const auto stateSeen = [](const QSignalSpy &callbacks,
                              const QByteArray &state, int from = 0) {
      for (int i = from; i < callbacks.size(); ++i)
        if (callbacks[i][1].toInt() == LOK_CALLBACK_STATE_CHANGED &&
            callbacks[i][2].toByteArray() == state)
          return true;
      return false;
    };
    const auto focusedCell = [](const QSignalSpy &callbacks, int from) {
      for (int i = callbacks.size() - 1; i >= from; --i)
        if (callbacks[i][1].toInt() ==
            LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED)
          return QJsonDocument::fromJson(callbacks[i][2].toByteArray())
              .object();
      return QJsonObject();
    };
    // Build a deterministic two-paragraph, tab-delimited source through the
    // same isolated helper used by the application, then reopen it so its
    // native history starts from a clean boundary.
    {
      auto config = lm::RuntimeConfig::discover();
      config.profile = prefix + " source profile";
      lm::LibreOfficeEngine native(
          config, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
          pasted(&native, &lm::LibreOfficeEngine::pasteResult),
          saved(&native, &lm::LibreOfficeEngine::saved),
          shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      native.createWriter(70);
      QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
      QVERIFY(!opened.last()[5].toBool());
      native.paste(selectedText.toUtf8(), "text/plain;charset=utf-8", 70, 1);
      QTRY_COMPARE_WITH_TIMEOUT(pasted.size(), 1, 10000);
      QVERIFY(pasted.last()[2].toBool());
      native.save(baseline, 2);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      native.shutdown();
      QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
      QVERIFY(shutdown.last()[0].toBool());
    }

    QJsonObject conversionReceipt;
    QString observedSelection;
    QJsonObject convertedCell;
    {
      auto config = lm::RuntimeConfig::discover();
      config.profile = prefix + " conversion profile";
      lm::LibreOfficeEngine native(
          config, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
          callbacks(&native, &lm::LibreOfficeEngine::callback),
          contexts(&native, &lm::LibreOfficeEngine::textContext),
          selections(&native, &lm::LibreOfficeEngine::selectionReady),
          identities(&native,
                     &lm::LibreOfficeEngine::textSelectionIdentityResult),
          conversions(&native, &lm::LibreOfficeEngine::textToTableResult),
          unchanged(&native, &lm::LibreOfficeEngine::editUnchanged),
          saved(&native, &lm::LibreOfficeEngine::saved),
          shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      native.open(baseline, 71);
      QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
      QVERIFY(!opened.last()[5].toBool());
      auto from = callbacks.size();
      native.command(".uno:SelectAll", {});
      QTRY_VERIFY_WITH_TIMEOUT(!receipt(callbacks, ".uno:SelectAll", from).isEmpty(),
                               10000);
      native.selection();
      QTRY_COMPARE_WITH_TIMEOUT(selections.size(), 1, 10000);
      observedSelection = selections.last()[1].toString();
      QCOMPARE(observedSelection, selectedText);
      QTRY_VERIFY_WITH_TIMEOUT(!contexts.isEmpty(), 10000);
      const auto paragraph =
          QJsonDocument::fromJson(contexts.last()[1].toByteArray()).object();
      QVERIFY(paragraph.contains("content"));
      const auto expectedParagraph = paragraph.value("content").toString();
      const int expectedCursor = contexts.last()[2].toInt();
      QVERIFY(expectedCursor >= 0 &&
              expectedCursor <= expectedParagraph.size());
      QTRY_VERIFY_WITH_TIMEOUT(stateSeen(callbacks, ".uno:Undo=disabled"),
                               10000);
      QTRY_VERIFY_WITH_TIMEOUT(stateSeen(callbacks, ".uno:Redo=disabled"),
                               10000);

      // The generic command path is deliberately closed. A valid selection
      // must still cross the capture/revalidation API before mutation.
      from = callbacks.size();
      native.command(".uno:ConvertTextToTable", {}, 90);
      QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
      QVERIFY(receipt(callbacks, ".uno:ConvertTextToTable", from).isEmpty());
      QVERIFY(!stateSeen(callbacks, ".uno:Undo=enabled", from));
      native.command(".uno:ConvertTableText", {}, 91);
      QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 2, 10000);
      QVERIFY(receipt(callbacks, ".uno:ConvertTableText", from).isEmpty());

      native.captureTextSelectionIdentity(expectedParagraph, expectedCursor,
                                          -1, 1, 71, 92);
      QTRY_COMPARE_WITH_TIMEOUT(identities.size(), 1, 10000);
      QCOMPARE(identities.last()[0].toULongLong(), quint64(71));
      QCOMPARE(identities.last()[1].toULongLong(), quint64(92));
      QCOMPARE(identities.last()[2].toULongLong(), quint64(1));
      const auto selectionSha256 = identities.last()[3].toByteArray();
      const int selectionUtf8Bytes = identities.last()[4].toInt();
      QCOMPARE(selectionSha256.size(), 32);
      QCOMPARE(selectionUtf8Bytes, selectedText.toUtf8().size());
      QVERIFY(identities.last()[5].toString().isEmpty());

      from = callbacks.size();
      native.convertTextToTable(selectionSha256, selectionUtf8Bytes,
                                expectedParagraph, expectedCursor, -1, 1, 71,
                                93);
      QTRY_COMPARE_WITH_TIMEOUT(conversions.size(), 1, 10000);
      QCOMPARE(conversions.last()[0].toULongLong(), quint64(71));
      QCOMPARE(conversions.last()[1].toULongLong(), quint64(93));
      QCOMPARE(conversions.last()[2].toULongLong(), quint64(1));
      QVERIFY(conversions.last()[3].toBool());
      QVERIFY(!conversions.last()[4].toBool());
      QVERIFY(conversions.last()[5].toBool());
      QVERIFY(conversions.last()[6].toString().isEmpty());
      QTRY_VERIFY_WITH_TIMEOUT(
          !(conversionReceipt =
                receipt(callbacks, ".uno:ConvertTextToTable", from))
               .isEmpty(),
          10000);
      // Writer's SfxVoidItem receipt is deliberately preserved as negative
      // evidence: both fields are false even when the native model mutates.
      QCOMPARE(conversionReceipt.value("success"), QJsonValue(false));
      QCOMPARE(conversionReceipt.value("wasModified"), QJsonValue(false));
      QTRY_VERIFY_WITH_TIMEOUT(stateSeen(callbacks, ".uno:Undo=enabled", from),
                               10000);
      QTRY_VERIFY_WITH_TIMEOUT(stateSeen(callbacks, ".uno:ModifiedStatus=true", from),
                               10000);
      QTRY_VERIFY_WITH_TIMEOUT(
          !(convertedCell = focusedCell(callbacks, from)).isEmpty(), 10000);
      const auto convertedTable =
          convertedCell.value("inList").toArray().first().toObject();
      QCOMPARE(convertedTable.value("rowCount").toString(), QStringLiteral("2"));
      QCOMPARE(convertedTable.value("colCount").toString(), QStringLiteral("2"));

      native.save(applied, 10);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      from = callbacks.size();
      native.command(".uno:Undo", {});
      QTRY_VERIFY_WITH_TIMEOUT(!receipt(callbacks, ".uno:Undo", from).isEmpty(),
                               10000);
      native.save(undone, 11);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
      QVERIFY(saved.last()[2].toBool());
      from = callbacks.size();
      native.command(".uno:Redo", {});
      QTRY_VERIFY_WITH_TIMEOUT(!receipt(callbacks, ".uno:Redo", from).isEmpty(),
                               10000);
      native.save(redone, 12);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
      QVERIFY(saved.last()[2].toBool());
      native.shutdown();
      QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
      QVERIFY(shutdown.last()[0].toBool());
    }

    {
      auto config = lm::RuntimeConfig::discover();
      config.profile = prefix + " reopen profile";
      lm::LibreOfficeEngine native(
          config, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
          callbacks(&native, &lm::LibreOfficeEngine::callback),
          saved(&native, &lm::LibreOfficeEngine::saved),
          shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      native.open(redone, 72);
      QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
      QTRY_VERIFY_WITH_TIMEOUT(!focusedCell(callbacks, 0).isEmpty(), 10000);
      auto from = callbacks.size();
      native.command(".uno:JumpToNextTable", {});
      QTRY_VERIFY_WITH_TIMEOUT(
          !receipt(callbacks, ".uno:JumpToNextTable", from).isEmpty(), 10000);
      // Reopen itself restores the real focused-cell context. JumpToNextTable
      // is still exercised as the Classic navigation path, but Core does not
      // emit a duplicate A11y cell event when the cursor is already there.
      const auto cell = focusedCell(callbacks, 0);
      const auto table = cell.value("inList").toArray().first().toObject();
      QCOMPARE(table.value("rowCount").toString(), QStringLiteral("2"));
      QCOMPARE(table.value("colCount").toString(), QStringLiteral("2"));
      native.save(reopened, 20);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      native.shutdown();
      QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
      QVERIFY(shutdown.last()[0].toBool());
    }

    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    QString readonlySelection;
    QString readonlyCaptureError;
    {
      auto config = lm::RuntimeConfig::discover();
      config.profile = prefix + " readonly profile";
      lm::LibreOfficeEngine native(
          config, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
          callbacks(&native, &lm::LibreOfficeEngine::callback),
          contexts(&native, &lm::LibreOfficeEngine::textContext),
          selections(&native, &lm::LibreOfficeEngine::selectionReady),
          identities(&native,
                     &lm::LibreOfficeEngine::textSelectionIdentityResult),
          unchanged(&native, &lm::LibreOfficeEngine::editUnchanged),
          shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      native.open(readonly, 73);
      QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
      QVERIFY(opened.last()[5].toBool());
      auto from = callbacks.size();
      native.command(".uno:SelectAll", {});
      QTRY_VERIFY_WITH_TIMEOUT(!receipt(callbacks, ".uno:SelectAll", from).isEmpty(),
                               10000);
      native.selection();
      QTRY_COMPARE_WITH_TIMEOUT(selections.size(), 1, 10000);
      readonlySelection = selections.last()[1].toString();
      QCOMPARE(readonlySelection, selectedText);
      QTRY_VERIFY_WITH_TIMEOUT(!contexts.isEmpty(), 10000);
      const auto paragraph =
          QJsonDocument::fromJson(contexts.last()[1].toByteArray()).object();
      QVERIFY(paragraph.contains("content"));
      const auto expectedParagraph = paragraph.value("content").toString();
      const int expectedCursor = contexts.last()[2].toInt();
      QTRY_VERIFY_WITH_TIMEOUT(stateSeen(callbacks, ".uno:Undo=disabled"),
                               10000);

      native.captureTextSelectionIdentity(expectedParagraph, expectedCursor,
                                          -1, 1, 73, 1);
      QTRY_COMPARE_WITH_TIMEOUT(identities.size(), 1, 10000);
      QVERIFY(identities.last()[3].toByteArray().isEmpty());
      QCOMPARE(identities.last()[4].toInt(), 0);
      readonlyCaptureError = identities.last()[5].toString();
      QVERIFY(readonlyCaptureError.contains("read-only"));

      from = callbacks.size();
      native.command(".uno:ConvertTextToTable", {}, 2);
      QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
      QVERIFY(receipt(callbacks, ".uno:ConvertTextToTable", from).isEmpty());
      QVERIFY(focusedCell(callbacks, from).isEmpty());
      QVERIFY(!stateSeen(callbacks, ".uno:Undo=enabled", from));
      QVERIFY(!stateSeen(callbacks, ".uno:ModifiedStatus=true", from));
      native.selection();
      QTRY_COMPARE_WITH_TIMEOUT(selections.size(), 2, 10000);
      QCOMPARE(selections.last()[1].toString(), selectedText);
      native.shutdown();
      QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
      QVERIFY(shutdown.last()[0].toBool());
    }
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                  "--convert-to-table", source, baseline, applied, undone,
                  redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    const auto oracleReport = oracle.readAllStandardOutput();
    QVERIFY(!oracleReport.isEmpty());
    if (const auto evidence = qEnvironmentVariable("LM_TABLE_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path : {baseline, applied, undone, redone, reopened,
                               readonly}) {
        const auto target = evidence + "/" + QFileInfo(path).fileName();
        QVERIFY(!QFileInfo::exists(target) || QFile::remove(target));
        QVERIFY(QFile::copy(path, target));
      }
      QFile report(evidence + "/text-to-table-preflight.json");
      QVERIFY(report.open(QIODevice::WriteOnly));
      report.write(QJsonDocument(QJsonObject{
          {"status", "PASS"},
          {"selectedText", observedSelection},
          {"conversionReceipt", conversionReceipt},
          {"convertedCell", convertedCell},
          {"readonlySelection", readonlySelection},
          {"readonlyCaptureError", readonlyCaptureError},
          {"odfOracle", QJsonDocument::fromJson(oracleReport).object()}})
                       .toJson());
    }
  }
  void textToTableWorkflow() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    const auto prefix = work.path() + "/typed text to table";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    const auto readonly = prefix + " readonly.odt";
    const auto crashSource = prefix + " crash source.odt";
    const auto recoverySource = prefix + " recovery source.odt";
    const auto trackedSource = prefix + " tracked source.odt";
    const QString selectedText =
        QStringLiteral("A1 中文\tB1 value\nA2 first\tB2 value");
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };

    {
      auto config = lm::RuntimeConfig::discover();
      config.profile = prefix + " fixture profile";
      lm::LibreOfficeEngine native(
          config, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
          pasted(&native, &lm::LibreOfficeEngine::pasteResult),
          saved(&native, &lm::LibreOfficeEngine::saved),
          shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      native.createWriter(80);
      QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
      native.paste(selectedText.toUtf8(), "text/plain;charset=utf-8", 80, 1);
      QTRY_COMPARE_WITH_TIMEOUT(pasted.size(), 1, 10000);
      QVERIFY(pasted.last()[2].toBool());
      native.save(baseline, 2);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      native.shutdown();
      QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
      QVERIFY(shutdown.last()[0].toBool());
    }
    QVERIFY(QFile::copy(baseline, crashSource));
    QVERIFY(QFile::copy(baseline, recoverySource));
    QVERIFY(QFile::copy(baseline, trackedSource));

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " session profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        prepared(&owned, &lm::DocumentSession::textToTablePrepared),
        converted(&owned, &lm::DocumentSession::textToTableFinished),
        states(&owned, &lm::DocumentSession::commandState);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName").toString() == name)
          return true;
      return false;
    };
    const auto state = [&](const QString &name) {
      QString value;
      for (const auto &item : states)
        if (item[0].toString() == name)
          value = item[1].toString();
      return value;
    };
    const auto key = [&](int code) {
      owned.key(LOK_KEYEVENT_KEYINPUT, 0, code);
      owned.key(LOK_KEYEVENT_KEYUP, 0, code);
    };
    const auto selectAll = [&] {
      const auto from = results.size();
      owned.command(".uno:SelectAll");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectAll", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(owned.textToTableAvailable(), 10000);
    };
    const auto prepare = [&](quint64 &ticket) {
      const auto epoch = owned.documentEpoch();
      const auto generation = owned.textContextGeneration();
      const auto from = prepared.size();
      QVERIFY(owned.prepareTextToTable(epoch, generation));
      QVERIFY(owned.textToTablePending());
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), from + 1, 10000);
      QCOMPARE(prepared.last()[0].toULongLong(), epoch);
      QCOMPARE(prepared.last()[1].toULongLong(), generation);
      QVERIFY(prepared.last()[2].toULongLong() > 0);
      QVERIFY2(prepared.last()[3].toBool(),
               qPrintable(prepared.last()[4].toString()));
      QVERIFY(prepared.last()[4].toString().isEmpty());
      QVERIFY(!owned.textToTablePending());
      ticket = prepared.last()[2].toULongLong();
    };

    QVERIFY(!owned.prepareTextToTable(owned.documentEpoch(),
                                      owned.textContextGeneration()));
    owned.open(QUrl::fromLocalFile(baseline));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    selectAll();
    const auto epoch = owned.documentEpoch();
    const auto generation = owned.textContextGeneration();

    // Every generic alias is blocked before markEdited/postUnoCommand.
    const auto rawFrom = results.size();
    for (const auto &uno : {".uno:ConvertTextToTable",
                            ".uno:ConvertTableText"})
      owned.command(uno, R"({"Unverified":{"type":"boolean","value":true}})");
    QCOMPARE(results.size(), rawFrom);
    QVERIFY(!owned.dirty());
    QVERIFY(!owned.prepareTextToTable(epoch - 1, generation));
    QVERIFY(!owned.prepareTextToTable(epoch, generation + 1));
    QVERIFY(!owned.dirty());

    // A captured identity is single-use and tied to the exact live context.
    quint64 invalidatedTicket = 0;
    prepare(invalidatedTicket);
    QVERIFY(invalidatedTicket > 0);
    key(1027); // RIGHT collapses the selection.
    QTRY_VERIFY_WITH_TIMEOUT(owned.textContextGeneration() != generation,
                             10000);
    QVERIFY(!owned.convertTextToTable(epoch, generation,
                                      invalidatedTicket));
    QVERIFY(!owned.dirty());

    owned.open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    selectAll();
    const auto requestEpoch = owned.documentEpoch();
    const auto requestGeneration = owned.textContextGeneration();
    quint64 selectionTicket = 0;
    prepare(selectionTicket);
    QVERIFY(selectionTicket > 0);
    const auto convertedFrom = converted.size();
    QVERIFY(owned.convertTextToTable(requestEpoch, requestGeneration,
                                     selectionTicket));
    QVERIFY(owned.textToTablePending() && owned.dirty());
    QVERIFY(!owned.convertTextToTable(requestEpoch, requestGeneration,
                                      selectionTicket));
    const auto blockedSave = saved.size();
    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), blockedSave + 1, 3000);
    QVERIFY(!saved.last()[0].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), convertedFrom + 1, 10000);
    QCOMPARE(converted.last()[0].toULongLong(), requestEpoch);
    QCOMPARE(converted.last()[1].toULongLong(), requestGeneration);
    QCOMPARE(converted.last()[2].toULongLong(), selectionTicket);
    QVERIFY2(converted.last()[3].toBool(),
             qPrintable(converted.last()[4].toString()));
    QVERIFY(converted.last()[4].toString().isEmpty());
    QVERIFY(!owned.textToTablePending() && !owned.textToTableAvailable());
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.caret().height() > 0, 10000);
    const auto restoredCaret = owned.caret();
    QVERIFY(restoredCaret.x() >= 0 && restoredCaret.y() >= 0 &&
            restoredCaret.width() >= 0 && restoredCaret.height() > 0 &&
            restoredCaret.right() <= owned.documentSize().width() + 1 &&
            restoredCaret.bottom() <= owned.documentSize().height() + 1);
    QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(),
                              QStringLiteral("A1 中文"), 10000);
    key(1282); // Tab: ordinary Writer cell navigation.
    QTRY_COMPARE_WITH_TIMEOUT(owned.surroundingText(),
                              QStringLiteral("B1 value"), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.tableContextGeneration() > 0 &&
                                 owned.caret().height() > 0,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(state(".uno:Undo"), QStringLiteral("enabled"),
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(state(".uno:Redo"), QStringLiteral("disabled"),
                              10000);

    auto saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    auto commandFrom = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", commandFrom), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    commandFrom = results.size();
    owned.command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", commandFrom), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_table_insertion.py"),
                  "--convert-to-table", source, baseline, applied, undone,
                  redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    const auto oracleReport = oracle.readAllStandardOutput();
    QVERIFY(!oracleReport.isEmpty());

    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    commandFrom = results.size();
    owned.command(".uno:SelectAll");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectAll", commandFrom), 10000);
    QVERIFY(!owned.textToTableAvailable());
    QVERIFY(!owned.prepareTextToTable(owned.documentEpoch(),
                                      owned.textContextGeneration()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);

#ifdef Q_OS_UNIX
    owned.open(QUrl::fromLocalFile(crashSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    selectAll();
    const auto crashEpoch = owned.documentEpoch();
    const auto crashGeneration = owned.textContextGeneration();
    quint64 crashTicket = 0;
    prepare(crashTicket);
    QVERIFY(crashTicket > 0);
    const auto pid = pid_t(owned.engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    const auto crashResult = converted.size();
    QVERIFY(owned.convertTextToTable(crashEpoch, crashGeneration,
                                     crashTicket));
    QVERIFY(owned.textToTablePending() && owned.dirty());
    const auto crashSave = saved.size();
    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), crashSave + 1, 3000);
    QVERIFY(!saved.last()[0].toBool());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), crashResult + 1, 10000);
    QVERIFY(!converted.last()[3].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired() &&
                                 !owned.textToTablePending(),
                             10000);
    QVERIFY(owned.dirty());
    QCOMPARE(bytes(crashSource), bytes(baseline));
    owned.open(QUrl::fromLocalFile(recoverySource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.recoveryRequired(),
                             30000);
    selectAll();
    quint64 recoveredTicket = 0;
    prepare(recoveredTicket);
    QVERIFY(recoveredTicket > 0);
#endif

    // Writer's native implementation accepts selected redlines before
    // conversion. The bounded v1 therefore disables known tracked documents
    // and the helper independently rejects them without changing history.
    owned.open(QUrl::fromLocalFile(trackedSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.readOnly(), 20000);
    commandFrom = results.size();
    owned.command(".uno:TrackChanges");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:TrackChanges", commandFrom), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(state(".uno:TrackChanges"),
                              QStringLiteral("true"), 10000);
    key(1028 | 0x2000); // Ctrl+End
    owned.paste("LM_TEXT_TO_TABLE_TRACKED_5A7C");
    QTRY_VERIFY_WITH_TIMEOUT(!owned.redlines().isEmpty(), 10000);
    commandFrom = results.size();
    owned.command(".uno:TrackChanges");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:TrackChanges", commandFrom), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(state(".uno:TrackChanges"),
                              QStringLiteral("false"), 10000);
    saveFrom = saved.size();
    owned.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    const auto trackedBytes = bytes(trackedSource);
    QVERIFY(!trackedBytes.isEmpty());
    commandFrom = results.size();
    owned.command(".uno:SelectAll");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectAll", commandFrom), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!owned.redlines().isEmpty(), 10000);
    QVERIFY(!owned.textToTableAvailable());
    QVERIFY(!owned.prepareTextToTable(owned.documentEpoch(),
                                      owned.textContextGeneration()));
    QVERIFY(!owned.dirty());
    owned.close(true);
    QCOMPARE(bytes(trackedSource), trackedBytes);

    // Bypass the session's cached redline catalogue to prove that the helper
    // independently checks the authoritative live native catalogue.
    {
      auto trackedConfig = lm::RuntimeConfig::discover();
      trackedConfig.profile = prefix + " tracked helper profile";
      lm::LibreOfficeEngine native(
          trackedConfig, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
          callbacks(&native, &lm::LibreOfficeEngine::callback),
          contexts(&native, &lm::LibreOfficeEngine::textContext),
          identities(&native,
                     &lm::LibreOfficeEngine::textSelectionIdentityResult),
          shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      const auto nativeReceipt = [](const QSignalSpy &items,
                                    const QString &name, int from) {
        for (int i = from; i < items.size(); ++i) {
          if (items[i][1].toInt() != LOK_CALLBACK_UNO_COMMAND_RESULT)
            continue;
          const auto result =
              QJsonDocument::fromJson(items[i][2].toByteArray()).object();
          if (result.value("commandName").toString() == name)
            return true;
        }
        return false;
      };
      const auto nativeStateSeen = [](const QSignalSpy &items,
                                      const QByteArray &value, int from = 0) {
        for (int i = from; i < items.size(); ++i)
          if (items[i][1].toInt() == LOK_CALLBACK_STATE_CHANGED &&
              items[i][2].toByteArray() == value)
            return true;
        return false;
      };
      native.open(trackedSource, 82);
      QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
      QTRY_VERIFY_WITH_TIMEOUT(
          nativeStateSeen(callbacks, ".uno:Undo=disabled"),
                               10000);
      const auto from = callbacks.size();
      native.command(".uno:SelectAll", {});
      QTRY_VERIFY_WITH_TIMEOUT(
          nativeReceipt(callbacks, ".uno:SelectAll", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(!contexts.isEmpty(), 10000);
      const auto paragraph =
          QJsonDocument::fromJson(contexts.last()[1].toByteArray()).object();
      const auto expectedParagraph = paragraph.value("content").toString();
      const int expectedCursor = contexts.last()[2].toInt();
      native.captureTextSelectionIdentity(expectedParagraph, expectedCursor,
                                          -1, 1, 82, 1);
      QTRY_COMPARE_WITH_TIMEOUT(identities.size(), 1, 10000);
      QVERIFY(identities.last()[3].toByteArray().isEmpty());
      QCOMPARE(identities.last()[4].toInt(), 0);
      QVERIFY(identities.last()[5].toString().contains("tracked changes"));
      QVERIFY(!nativeStateSeen(callbacks, ".uno:Undo=enabled", from));
      QCOMPARE(bytes(trackedSource), trackedBytes);
      native.shutdown();
      QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
      QVERIFY(shutdown.last()[0].toBool());
    }

    if (const auto evidence = qEnvironmentVariable("LM_TABLE_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path :
           {baseline, applied, undone, redone, reopened, readonly,
            trackedSource}) {
        const auto target = evidence + "/" + QFileInfo(path).fileName();
        QVERIFY(!QFileInfo::exists(target) || QFile::remove(target));
        QVERIFY(QFile::copy(path, target));
      }
      QFile report(evidence + "/text-to-table-workflow.json");
      QVERIFY(report.open(QIODevice::WriteOnly));
      report.write(oracleReport);
    }
  }
  void sortSelectionWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("descending");
    QTest::newRow("text-ascending") << QStringLiteral("text") << false;
    QTest::newRow("text-descending") << QStringLiteral("text") << true;
    QTest::newRow("table-ascending") << QStringLiteral("table") << false;
    QTest::newRow("table-descending") << QStringLiteral("table") << true;
  }
  void sortSelectionWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, descending);
    const auto prefix = work.path() + "/sort " + mode +
        (descending ? " descending" : " ascending");
    const auto textBaseline = prefix + " text baseline.odt";
    const auto baseline = prefix + " baseline.odt";
    const auto applied = prefix + " applied.odt";
    const auto undone = prefix + " undo.odt";
    const auto redone = prefix + " redo.odt";
    const auto reopened = prefix + " reopened.odt";
    const auto readonly = prefix + " readonly.odt";
    const auto crashSource = prefix + " crash.odt";
    const QString selectedText = mode == QStringLiteral("table")
        ? QStringLiteral("Zulu\t3\nAlpha\t1\nMike\t2")
        : QStringLiteral("Zulu\nAlpha\nMike");
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };

    // Create an exact native source using the isolated helper. Table cases
    // cross the already-verified typed Text-to-Table path so Sort is exercised
    // against a real two-column Writer table rather than a synthetic context.
    {
      auto config = lm::RuntimeConfig::discover();
      config.profile = prefix + " source profile";
      lm::LibreOfficeEngine native(
          config, std::make_shared<std::atomic<quint64>>(0));
      QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened),
          pasted(&native, &lm::LibreOfficeEngine::pasteResult),
          saved(&native, &lm::LibreOfficeEngine::saved),
          shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
      native.createWriter(101);
      QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
      native.paste(selectedText.toUtf8(), "text/plain;charset=utf-8", 101, 1);
      QTRY_COMPARE_WITH_TIMEOUT(pasted.size(), 1, 10000);
      QVERIFY(pasted.last()[2].toBool());
      native.save(textBaseline, 2);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[2].toBool());
      native.shutdown();
      QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
      QVERIFY(shutdown.last()[0].toBool());
    }
    if (mode == QStringLiteral("text")) {
      QVERIFY(QFile::copy(textBaseline, baseline));
    } else {
      auto config = lm::RuntimeConfig::discover();
      config.profile = prefix + " table fixture profile";
      lm::DocumentSession converter(config);
      QSignalSpy results(&converter, &lm::DocumentSession::commandResult),
          prepared(&converter, &lm::DocumentSession::textToTablePrepared),
          converted(&converter, &lm::DocumentSession::textToTableFinished),
          saved(&converter, &lm::DocumentSession::saved);
      const auto receipt = [&](const QString &name, int from) {
        for (int i = from; i < results.size(); ++i)
          if (QJsonDocument::fromJson(results[i][0].toByteArray())
                  .object().value("commandName").toString() == name)
            return true;
        return false;
      };
      converter.open(QUrl::fromLocalFile(textBaseline));
      QTRY_VERIFY_WITH_TIMEOUT(converter.ready(), 20000);
      auto from = results.size();
      converter.command(".uno:SelectAll");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectAll", from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(converter.textToTableAvailable(), 10000);
      const auto epoch = converter.documentEpoch();
      const auto generation = converter.textContextGeneration();
      QVERIFY(converter.prepareTextToTable(epoch, generation));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
      QVERIFY2(prepared.last()[3].toBool(),
               qPrintable(prepared.last()[4].toString()));
      const auto ticket = prepared.last()[2].toULongLong();
      QVERIFY(ticket > 0);
      QVERIFY(converter.convertTextToTable(epoch, generation, ticket));
      QTRY_COMPARE_WITH_TIMEOUT(converted.size(), 1, 15000);
      QVERIFY2(converted.last()[3].toBool(),
               qPrintable(converted.last()[4].toString()));
      converter.save(QUrl::fromLocalFile(baseline));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !converter.dirty());
      converter.close();
    }
    QVERIFY(!bytes(baseline).isEmpty());
    QVERIFY(QFile::copy(baseline, crashSource));

    auto config = lm::RuntimeConfig::discover();
    config.profile = prefix + " workflow profile";
    lm::DocumentSession owned(config);
    QSignalSpy results(&owned, &lm::DocumentSession::commandResult),
        saved(&owned, &lm::DocumentSession::saved),
        prepared(&owned, &lm::DocumentSession::sortSelectionPrepared),
        sorted(&owned, &lm::DocumentSession::sortSelectionFinished),
        states(&owned, &lm::DocumentSession::commandState);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName").toString() == name)
          return true;
      return false;
    };
    const auto state = [&](const QString &name) {
      QString value;
      for (const auto &item : states)
        if (item[0].toString() == name)
          value = item[1].toString();
      return value;
    };
    const auto selectScope = [&] {
      const auto from = results.size();
      owned.command(mode == QStringLiteral("table")
                        ? QStringLiteral(".uno:SelectTable")
                        : QStringLiteral(".uno:SelectAll"));
      QTRY_VERIFY_WITH_TIMEOUT(
          receipt(mode == QStringLiteral("table")
                      ? QStringLiteral(".uno:SelectTable")
                      : QStringLiteral(".uno:SelectAll"), from),
          10000);
      QTRY_VERIFY_WITH_TIMEOUT(
          mode == QStringLiteral("table") ? owned.tableSortAvailable()
                                           : owned.textSortAvailable(),
          10000);
    };
    const auto prepare = [&](quint64 &ticket, quint64 &generation) {
      const auto epoch = owned.documentEpoch();
      generation = owned.textContextGeneration();
      const auto from = prepared.size();
      QVERIFY(owned.prepareSortSelection(mode, epoch, generation));
      QVERIFY(owned.sortPending());
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), from + 1, 10000);
      QCOMPARE(prepared.last()[0].toULongLong(), epoch);
      QCOMPARE(prepared.last()[1].toULongLong(), generation);
      QCOMPARE(prepared.last()[3].toString(), mode);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      ticket = prepared.last()[2].toULongLong();
      QVERIFY(ticket > 0 && !owned.sortPending());
    };

    QVERIFY(!owned.prepareSortSelection(mode, owned.documentEpoch(),
                                        owned.textContextGeneration()));
    owned.open(QUrl::fromLocalFile(baseline));
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.dirty(), 20000);
    selectScope();
    const auto epoch = owned.documentEpoch();
    quint64 ticket = 0, generation = 0;
    prepare(ticket, generation);
    QVERIFY(!owned.sortSelection(mode, descending, epoch - 1, generation,
                                 ticket));
    QVERIFY(!owned.sortSelection(mode, descending, epoch, generation + 1,
                                 ticket));
    QVERIFY(!owned.dirty());

    const auto sortedFrom = sorted.size();
    QVERIFY(owned.sortSelection(mode, descending, epoch, generation, ticket));
    QVERIFY(owned.sortPending() && owned.dirty());
    QVERIFY(!owned.sortSelection(mode, descending, epoch, generation, ticket));
    QTRY_COMPARE_WITH_TIMEOUT(sorted.size(), sortedFrom + 1, 20000);
    QVERIFY2(sorted.last()[5].toBool(),
             qPrintable(sorted.last()[6].toString()));
    QCOMPARE(sorted.last()[0].toULongLong(), epoch);
    QCOMPARE(sorted.last()[1].toULongLong(), generation);
    QCOMPARE(sorted.last()[2].toULongLong(), ticket);
    QCOMPARE(sorted.last()[3].toString(), mode);
    QCOMPARE(sorted.last()[4].toBool(), descending);
    QVERIFY(!owned.sortPending());
    QVERIFY(owned.dirty() && !owned.dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(state(".uno:Undo"), QStringLiteral("enabled"),
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(state(".uno:Redo"), QStringLiteral("disabled"),
                              10000);

    auto saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    auto commandFrom = results.size();
    owned.command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", commandFrom), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    commandFrom = results.size();
    owned.command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", commandFrom), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(owned.dirty() && !owned.dirtyStateUnknown(),
                             10000);
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());
    owned.open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready(), 20000);
    saveFrom = saved.size();
    owned.save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !owned.dirty());

    QProcess oracle;
    QStringList oracleArgs{
        QStringLiteral(LM_TEST_SCRIPTS "/verify_sort.py"),
        QStringLiteral("--mode"), mode};
    if (descending)
      oracleArgs << QStringLiteral("--descending");
    oracleArgs << baseline << applied << undone << redone << reopened;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), oracleArgs);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    const auto oracleReport = oracle.readAllStandardOutput();
    QVERIFY(!oracleReport.isEmpty());

    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    owned.open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && owned.readOnly(), 20000);
    const auto readonlyFrom = results.size();
    owned.command(mode == QStringLiteral("table")
                      ? QStringLiteral(".uno:SelectTable")
                      : QStringLiteral(".uno:SelectAll"));
    QTRY_VERIFY_WITH_TIMEOUT(
        receipt(mode == QStringLiteral("table")
                    ? QStringLiteral(".uno:SelectTable")
                    : QStringLiteral(".uno:SelectAll"), readonlyFrom),
        10000);
    QVERIFY(!(mode == QStringLiteral("table") ? owned.tableSortAvailable()
                                               : owned.textSortAvailable()));
    QVERIFY(!owned.prepareSortSelection(mode, owned.documentEpoch(),
                                        owned.textContextGeneration()));
    QVERIFY(!owned.dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);

#ifdef Q_OS_UNIX
    if (mode == QStringLiteral("text") && !descending) {
      owned.open(QUrl::fromLocalFile(crashSource), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.dirty(), 20000);
      selectScope();
      prepare(ticket, generation);
      const auto oldPid = pid_t(owned.engineProcessId());
      QVERIFY(oldPid > 0 && ::kill(oldPid, SIGSTOP) == 0);
      auto resume = qScopeGuard([&] { ::kill(oldPid, SIGCONT); });
      QVERIFY(owned.sortSelection(mode, descending, owned.documentEpoch(),
                                  generation, ticket));
      QVERIFY(owned.sortPending() && owned.dirty());
      QVERIFY(::kill(oldPid, SIGKILL) == 0);
      resume.dismiss();
      QTRY_VERIFY_WITH_TIMEOUT(!owned.ready() && owned.recoveryRequired(),
                               10000);
      QVERIFY(owned.dirty() && !owned.sortPending());
      QCOMPARE(bytes(crashSource), bytes(baseline));
      owned.open(QUrl::fromLocalFile(crashSource), true);
      QTRY_VERIFY_WITH_TIMEOUT(owned.ready() && !owned.dirty(), 30000);
      QVERIFY(!owned.recoveryRequired());
    }
#endif

    if (const auto evidence = qEnvironmentVariable("LM_TABLE_EVIDENCE");
        !evidence.isEmpty()) {
      const auto root = evidence + "/sort-" + mode +
          (descending ? "-descending" : "-ascending");
      QVERIFY(QDir().mkpath(root));
      for (const auto &path : {baseline, applied, undone, redone, reopened})
        QVERIFY(QFile::copy(path, root + "/" + QFileInfo(path).fileName()));
      QFile report(root + "/result.json");
      QVERIFY(report.open(QIODevice::WriteOnly));
      report.write(oracleReport);
    }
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

#ifdef Q_OS_UNIX
    if (mode == 2) {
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
      const auto restart = prefix + " restart.odt";
      const auto lateRecovery = prefix + " late-recovery.odt";
      QVERIFY(QFile::copy(baseline, restart));
      QVERIFY(QFile::copy(baseline, lateRecovery));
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
    }
#endif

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
          QVERIFY2(type != LOK_CALLBACK_JSDIALOG, payload.constData());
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

#ifdef Q_OS_UNIX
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
    const QString restartCopy = prefix + QStringLiteral(" restart.odt");
    const QString lateCopy = prefix + QStringLiteral(" late.odt");
    QVERIFY(QFile::copy(baseline, restartCopy));
    QVERIFY(QFile::copy(baseline, lateCopy));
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
#endif
  }
};
QTEST_MAIN(TableTests)
#include "TableTests.moc"
