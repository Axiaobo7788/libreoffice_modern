#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/KitVisiblePageGeometry.h"
#include "engine/LiteralSearch.h"
#include "engine/PageNavigation.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSignalSpy>
#include <QtTest>

class WriterSearchNavigationContractTests : public QObject {
  Q_OBJECT
  lm::test::WorkerSessionHarness harness;
  lm::DocumentSession *session = nullptr;
  lm::CommandRegistry *commands = nullptr;
  QString owned;
  int documentNumber = 0;

  void resetSession() {
    harness.reset();
    session = nullptr;
    commands = nullptr;
  }
  void createEmptySession(const QString &caseTag = {}) {
    QString err;
    QVERIFY2(harness.createEmptySession(caseTag, &err), qPrintable(err));
    session = harness.session();
    commands = harness.commands();
  }
  void ensureSession() {
    if (!harness.session())
      createEmptySession();
  }
  void barrier() {
    QString err;
    QVERIFY2(harness.barrier(10000, &err), qPrintable(err));
  }
  void key(int code) {
    QString err;
    QVERIFY2(harness.sendKey(code, 0, false, true, 10000, &err),
             qPrintable(err));
  }
  void open(const QString &name = QStringLiteral("formatting validation.odt"),
            const QString &dataTag = {}) {
    auto caseName = QString::fromLatin1(QTest::currentTestFunction());
    if (!dataTag.isEmpty())
      caseName += QStringLiteral("-") + dataTag;
    QString err;
    QVERIFY2(harness.openOwnedDocument(
                 name, caseName, 20000, &err,
                 caseName + QStringLiteral(" 中文 font.odt")),
             qPrintable(err));
    owned = harness.ownedDocumentPath();
    session = harness.session();
    commands = harness.commands();
  }
  void openInSession(const QString &path) {
    ensureSession();
    const auto copy =
        harness.workPath() + QStringLiteral("/document-%1.odt").arg(++documentNumber);
    QFile::remove(copy);
    QVERIFY2(QFile::copy(path, copy), qPrintable(path));
    owned = copy;
    session->open(QUrl::fromLocalFile(copy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
  QString formattingEvidenceDir() const {
    const QString base = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    return base.isEmpty() ? QString()
                          : QDir(base).filePath(QStringLiteral("writer-search-nav-contract"));
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
  void physicalPageNavigationWorkflow() {
    open("多页 validation.odt"); key(1028 | 0x2000);
    QTRY_VERIFY(session->pageNavigationAvailable()); QCOMPARE(session->physicalPageCount(), 8);
    QSignalSpy finished(session, &lm::DocumentSession::pageNavigationFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    for (int bad : {-1, 0, 9, 65536}) QVERIFY(!session->goToPage(bad, epoch));
    QVERIFY(!session->goToPage(1, epoch - 1));
    session->command(".uno:GotoPage", R"({"Page":{"type":"long","value":8}})");
    QVERIFY(!session->pageNavigationPending() && !session->dirty());
    const auto evidence = formattingEvidenceDir();
    const auto snapshots = harness.workPath()+"/page-navigation"; QVERIFY(QDir().mkpath(snapshots));
    const auto savePhase = [&](const QString &phase) {
      const auto count=saved.size(); session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QVERIFY(QFile::copy(owned, snapshots+"/"+phase+".odt"));
      if (!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned,evidence+"/"+phase+".odt")); }
    };
    const auto navigate = [&](int page) {
      QTRY_VERIFY(session->pageNavigationAvailable()); const int count=finished.size();
      QVERIFY(session->goToPage(page,session->documentEpoch()));
      QVERIFY(!session->goToPage(page,session->documentEpoch())); // one outstanding request
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,12000);
      QVERIFY2(finished.last()[4].toString().isEmpty(),qPrintable(finished.last()[4].toString()));
      QCOMPARE(finished.last()[2].toInt(),page); barrier(); QTRY_COMPARE(session->currentPhysicalPage(),page);
      QVERIFY(session->surroundingText().contains(QString("page %1").arg(page),Qt::CaseInsensitive));
      const auto caret=finished.last()[3].toRectF(); QVERIFY(caret.height()>0);
      QVERIFY(caret.y() >= 284+(page-1)*16124 && caret.bottom() <= 16124+(page-1)*16124);
    };
    savePhase("baseline");
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("Architecture validation",false,false,epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);QVERIFY(found.last()[2].toBool());
    QTRY_VERIFY(session->textSelectionValid() && session->anchorPosition()!=session->cursorPosition());
    navigate(8); QVERIFY(!session->dirty());
    // Native backward within-paragraph selection, not a fabricated QML value.
    key(1028 | 0x2000);key(1029);key(1028 | 0x1000);
    QTRY_VERIFY(session->textSelectionValid() && session->anchorPosition()>session->cursorPosition());
    navigate(4); QVERIFY(!session->dirty());
    for (int page : {8,4,1,1,8}) { navigate(page); QVERIFY(!session->dirty()); }
    QVERIFY(!commands->get("edit.undo")->enabled); savePhase("after-navigation");
    key(1029 | 0x2000); session->key(LOK_KEYEVENT_KEYINPUT,'Z',0); barrier();QTRY_VERIFY(session->dirty());
    navigate(1); QVERIFY(session->dirty()); navigate(8); QVERIFY(session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QVERIFY(commands->trigger("edit.undo"));barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:ModifiedStatus"),QString("false"));
    // Existing save safety deliberately retains unresolved edit intents even
    // after native Undo reports clean. Navigation must preserve that protection.
    QVERIFY(session->dirtyStateUnknown()); savePhase("undo-edit");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);QVERIFY(commands->trigger("edit.redo"));barrier();
    QTRY_VERIFY(session->dirty());savePhase("redo-edit");
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();
    navigate(8); QVERIFY(!session->dirty()); savePhase("reopened");
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_navigation.py"),snapshots});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0 && oracle.exitStatus()==QProcess::NormalExit,oracle.readAllStandardError().constData());qInfo().noquote()<<oracle.readAllStandardOutput();
    const auto readonly = harness.workPath()+"/readonly physical pages 中文.odt";
    QProcess copy; copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",owned,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); barrier();
    QVERIFY(session->readOnly()); owned=readonly;
    const auto bytes=[&]{QFile f(owned);if(!f.open(QIODevice::ReadOnly))return QByteArray();return f.readAll();}();QVERIFY(!bytes.isEmpty());
    navigate(1);navigate(8);QVERIFY(!session->dirty());session->close();
    QFile f(owned);QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),bytes);
  }
  void visiblePageGeometryWorkflow() {
    open("多页 validation.odt");
    QTRY_COMPARE(session->physicalPageCount(), 8);
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto original = source.readAll();
    source.close();
    const auto expose = [&](const QRect &area, int page,
                            const QList<int> &visiblePages) {
      session->setViewport(area, QSize(256, 256), QSize(3840, 3840));
      const auto generation =
          lm::test::SessionTestAccess::viewportGeneration(*session);
      QTRY_VERIFY_WITH_TIMEOUT(
          lm::test::SessionTestAccess::visiblePageGeometryGeneration(*session) ==
                  generation ||
              !lm::test::SessionTestAccess::visiblePageGeometryError(*session)
                   .isEmpty(),
          10000);
      QVERIFY2(lm::test::SessionTestAccess::visiblePageGeometryKnown(*session),
               qPrintable(lm::test::SessionTestAccess::visiblePageGeometryError(
                   *session)));
      QCOMPARE(session->currentPhysicalPage(), page);
      QVERIFY(!session->pageStatus().isEmpty());
      QCOMPARE(lm::test::SessionTestAccess::requestedVisibleArea(*session),
               area);
      QList<int> actual;
      for (const auto &entry :
           lm::test::SessionTestAccess::visiblePhysicalPages(*session))
        actual.push_back(entry.toMap().value("number").toInt());
      QCOMPARE(actual, visiblePages);
      QVERIFY(session->currentPhysicalPageExtent().contains(QRectF(area)) ||
              visiblePages.size() > 1);
      QVERIFY(!session->dirty());
    };
    const QRect first(1000, 1000, 4000, 6000);
    expose(first, 1, {1});
    const auto staleGeneration =
        lm::test::SessionTestAccess::viewportGeneration(*session);
    const auto stalePages =
        lm::test::SessionTestAccess::visiblePhysicalPages(*session);
    expose(QRect(1000, 33250, 4000, 6000), 3, {3});
    emit lm::test::SessionTestAccess::engine(*session)->visiblePageGeometry(
        session->documentEpoch(), staleGeneration, 0, 8,
        QStringLiteral("Page 1 of 8"), QRectF(first), stalePages, {});
    QCoreApplication::processEvents();
    QCOMPARE(session->currentPhysicalPage(), 3);
    expose(QRect(1000, 15000, 4000, 3000), 1, {1, 2});
    expose(QRect(1000, 114000, 4000, 6000), 8, {8});
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), original);
  }
  void physicalPageNavigationNativeGuards() {
    auto config=lm::RuntimeConfig::discover();config.profile=harness.workPath()+"/page-native-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),results(&native,&lm::LibreOfficeEngine::pageNavigationResult),
      context(&native,&lm::LibreOfficeEngine::textContext),callbacks(&native,&lm::LibreOfficeEngine::callback),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    native.open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("多页 validation.odt"),77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);QTRY_VERIFY(!context.isEmpty());
    QRectF caret;
    const auto latestCaret=[&]{
      QRectF candidate;
      for (const auto &row:callbacks)
        if(row[1].toInt()==LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR)
          candidate=lm::pageRectangle(row[2].toByteArray(),true);
      return candidate;
    };
    QTRY_VERIFY_WITH_TIMEOUT((caret=latestCaret(),caret.height()>0),20000);
    QVERIFY(caret.height()>0);
    const auto text=QJsonDocument::fromJson(context.last()[1].toByteArray()).object().value("content").toString();
    const auto cursor=context.last()[2].toInt();
    int n=0;
    for (const auto &request:QList<QPair<int,QString>>{{0,text},{9,text},{8,text+"stale"}}) {
      native.goToPage(request.first,request.second,cursor,caret,77,++n);
      QTRY_COMPARE(results.size(),n);QVERIFY(!results.last()[6].toString().isEmpty());
    }
    native.goToPage(8,text,cursor,caret,76,++n);QTRY_COMPARE(results.size(),n);QVERIFY(!results.last()[6].toString().isEmpty());
    native.goToPage(8,text,cursor,caret.translated(1,0),77,++n);QTRY_COMPARE(results.size(),n);QVERIFY(!results.last()[6].toString().isEmpty());
    native.goToPage(8,text,cursor,caret,77,++n);QTRY_COMPARE_WITH_TIMEOUT(results.size(),n,12000);
    QVERIFY2(results.last()[6].toString().isEmpty(),qPrintable(results.last()[6].toString()));QCOMPARE(results.last()[2].toInt(),8);
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void literalFindWorkflow() {
    open("search validation.odt"); key(1028|0x2000); QTRY_VERIFY(session->findAvailable());
    const auto source = owned;
    const auto target = harness.workPath()+"/literal search 中文.odt";
    QSignalSpy saved(session, &lm::DocumentSession::saved), found(session, &lm::DocumentSession::findFinished);
    session->saveAs(QUrl::fromLocalFile(target), "odt", session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000); QVERIFY(saved.last()[0].toBool()); owned=target;
    QStringList snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count=saved.size(); session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path=harness.workPath()+"/find-"+phase+".odt"; QVERIFY(QFile::copy(owned,path)); snapshots.append(path);
      const auto evidence=formattingEvidenceDir();
      if(!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName())); }
    };
    savePhase("baseline");
    for (const auto &bad : {QString(),QString(1025,'x'),QString("a\nb")}) QVERIFY(!session->findLiteral(bad,false,false,session->documentEpoch()));
    QVERIFY(!session->findLiteral("alpha",false,false,session->documentEpoch()-1));
    session->command(".uno:ExecuteSearch",R"({"SearchItem.Command":{"type":"short","value":3}})");
    QVERIFY(!session->dirty() && !session->findPending());
    struct Case {QString text, selected;bool backward=false,matchCase=false;int cursor=0;};
    const QList<Case> cases{{"alpha","Alpha",false,false,5},{"alpha","alpha",false,false,11},
      {"alpha","Alpha",false,false,22},{"alpha","Alpha",false,false,5},
      {"alpha","Alpha",true,false,17},{"alpha","alpha",true,true,6},
      {"中文查找","中文查找",false,false,16},{"中文查找","中文查找",false,false,33},
      {"NO_MATCH_37B9","",false,false,33}};
    QList<QRectF> rectangles;
    for (const auto &row:cases) {
      QTRY_VERIFY(session->findAvailable());const auto count=found.size();
      QVERIFY(session->findLiteral(row.text,row.backward,row.matchCase,session->documentEpoch()));
      QVERIFY(session->findPending()); QVERIFY(!session->findLiteral(row.text,row.backward,row.matchCase,session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);
      const auto receipt=found.last(); QCOMPARE(receipt[0].toULongLong(),session->documentEpoch());
      QVERIFY(receipt[1].toULongLong()>0); QVERIFY2(receipt[5].toString().isEmpty(),qPrintable(receipt[5].toString()));
      QCOMPARE(receipt[2].toBool(),!row.selected.isEmpty()); QCOMPARE(receipt[3].toString(),row.selected);
      const auto rectangle=receipt[4].toRectF(); QCOMPARE(rectangle.isEmpty(),row.selected.isEmpty());rectangles.append(rectangle);
      barrier();QTRY_COMPARE(session->cursorPosition(),row.cursor); QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!session->findPending());
    }
    QVERIFY(rectangles[0]!=rectangles[1] && rectangles[1]!=rectangles[2]); QCOMPARE(rectangles[0],rectangles[3]);
    QVERIFY(rectangles[6]!=rectangles[7]);savePhase("searched");
    key(1029|0x2000); session->key(LOK_KEYEVENT_KEYINPUT,'Z',0);barrier();QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto count=found.size();QTRY_VERIFY(session->findAvailable());QVERIFY(session->findLiteral("中文查找",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    // Search selection/receipt and Core's Undo availability are separate
    // callbacks; a successful Find must not stand in for an enabled command.
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));barrier();savePhase("undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));barrier();savePhase("redo");
    session->open(QUrl::fromLocalFile(owned));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();
    QTRY_VERIFY(session->findAvailable());QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_literal_search.py")};args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode()==0 && oracle.exitStatus()==QProcess::NormalExit,oracle.readAllStandardError().constData());qInfo().noquote()<<oracle.readAllStandardOutput();
    const auto readonly=harness.workPath()+"/literal readonly 中文.odt";
    QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",owned,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);
    QFile f(readonly);QVERIFY(f.open(QIODevice::ReadOnly));const auto original=f.readAll();f.close();
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);barrier();QVERIFY(session->readOnly());QTRY_VERIFY(session->findAvailable());
    const auto roCount=found.size();QVERIFY(session->findLiteral("中文查找",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),roCount+1,10000);QCOMPARE(found.last()[3].toString(),QString("中文查找"));
    QVERIFY(found.last()[5].toString().isEmpty() && !session->dirty());session->close();QVERIFY(!session->ready() && !session->findPending());
    QVERIFY(f.open(QIODevice::ReadOnly));QCOMPARE(f.readAll(),original);
    QVERIFY(QFile::exists(source));
  }
  void regularExpressionFindNavigation_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void regularExpressionFindNavigation() {
    QFETCH(bool, readonly);
    open(readonly ? "readonly regular expression search.odt"
                  : "regular expression search.odt");
    QCOMPARE(session->readOnly(), readonly);
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto original = source.readAll();
    source.close();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->findAvailable());
    const auto epoch = session->documentEpoch();
    const QString pattern = "Alpha[0-9]+";
    QVERIFY(!session->findRegularExpression(pattern, false, true, epoch + 1));
    QSignalSpy finished(session, &lm::DocumentSession::findFinished);
    struct Search {
      QString pattern;
      QString selection;
      bool backward = false;
      bool regularExpression = true;
    };
    const QList<Search> searches{
        {pattern, "Alpha12"},
        {pattern, "Alpha34"},
        {pattern, "Alpha12"},
        {pattern, "Alpha34", true},
        {pattern, "Alpha12", true},
        {"Missing[0-9]+", {}}, {"[", {}}, {"^", {}}, {pattern, {}, false, false}};
    QList<QRectF> geometry;
    quint64 lastTicket = 0;
    for (const auto &search : searches) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = finished.size();
      const bool started = search.regularExpression
          ? session->findRegularExpression(search.pattern, search.backward, true, epoch)
          : session->findLiteral(search.pattern, search.backward, true, epoch);
      QVERIFY(started);
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), before + 1, 10000);
      const auto result = finished.last();
      QCOMPARE(result[0].toULongLong(), epoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QVERIFY2(result[5].toString().isEmpty(), qPrintable(result[5].toString()));
      QCOMPARE(result[2].toBool(), !search.selection.isEmpty());
      QCOMPARE(result[3].toString(), search.selection);
      geometry.append(result[4].toRectF());
      QCOMPARE(geometry.last().isEmpty(), search.selection.isEmpty());
      const bool expectTicket =
          !search.selection.isEmpty() && !search.selection.contains('\n');
      QCOMPARE(session->findMatchTicket(), expectTicket ? ticket : quint64(0));
      if (expectTicket && !readonly)
        QTRY_VERIFY(session->literalReplaceAvailable());
      else
        QVERIFY(!session->literalReplaceAvailable());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    }
    QVERIFY(geometry[0] != geometry[1]);
    QCOMPARE(geometry[2], geometry[0]);
    QCOMPARE(geometry[3], geometry[1]);
    QCOMPARE(geometry[4], geometry[0]);
    QVERIFY(!session->findAllRegularExpression(pattern, true, epoch + 1));
    QSignalSpy allFound(session, &lm::DocumentSession::findAllFinished);
    struct SearchAll {
      QString pattern;
      bool matchCase;
      int count;
    };
    for (const auto &[query, matchCase, count] :
         QList<SearchAll>{{pattern, true, 2}, {pattern, false, 3},
                          {"Missing[0-9]+", true, 0}, {"[", true, 0}, {"^", true, 0}}) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(query, matchCase, epoch));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      const auto result = allFound.last();
      QCOMPARE(result[0].toULongLong(), epoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QCOMPARE(result[2].toInt(), count);
      QVERIFY2(result[4].toString().isEmpty(), qPrintable(result[4].toString()));
      const auto bounds = result[3].toRectF();
      QCOMPARE(bounds.isEmpty(), !count);
      if (count > 0)
        QVERIFY(bounds.contains(geometry[0]) && bounds.contains(geometry[1]));
      QCOMPARE(session->findMatchTicket(), quint64(0));
      QVERIFY(!session->literalReplaceAvailable() && !session->dirty());
      QVERIFY(!session->dirtyStateUnknown());
    }
    QVERIFY(!commands->get("edit.undo")->enabled && !commands->get("edit.redo")->enabled);
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), original);
    source.close();

    // Verify ^$ empty-paragraph regex Find, Find All, wrap, and subsequent
    // search recovery without modifying the shared fixture.
    const QString emptyPath =
        harness.workPath() + "/regular-expression-empty-para-" +
        (readonly ? QStringLiteral("readonly") : QStringLiteral("writable")) +
        ".odt";
    QFile::remove(emptyPath);
    QProcess emptyFixture;
    emptyFixture.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral("-c"),
         QStringLiteral(
             "import sys, zipfile\n"
             "src, dst = sys.argv[1], sys.argv[2]\n"
             "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
             "new = ('<text:p text:style-name=\"Uniform\">First Alpha12 line</text:p>'"
             "'<text:p text:style-name=\"Uniform\"/>'"
             "'<text:p text:style-name=\"Uniform\">Middle line</text:p>'"
             "'<text:p text:style-name=\"Uniform\"/>'"
             "'<text:p text:style-name=\"Uniform\">Second Alpha34 line</text:p>')\n"
             "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
             "  for item in zin.infolist():\n"
             "    data = zin.read(item.filename)\n"
             "    if item.filename == 'content.xml':\n"
             "      text = data.decode('utf-8')\n"
             "      assert old in text\n"
             "      data = text.replace(old, new, 1).encode('utf-8')\n"
             "    zout.writestr(item, data)\n"),
         owned, emptyPath});
    QVERIFY(emptyFixture.waitForFinished(10000));
    QVERIFY2(emptyFixture.exitStatus() == QProcess::NormalExit &&
                 emptyFixture.exitCode() == 0,
             emptyFixture.readAllStandardError().constData());
    QFile emptySource(emptyPath);
    QVERIFY(emptySource.open(QIODevice::ReadOnly));
    const auto emptyOriginal = emptySource.readAll();
    emptySource.close();
    QVERIFY(!emptyOriginal.isEmpty());
    session->open(QUrl::fromLocalFile(emptyPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentEpoch() > epoch, 20000);
    barrier();
    QCOMPARE(session->readOnly(), readonly);
    key(1028 | 0x2000);
    QTRY_VERIFY(session->findAvailable());
    const auto emptyEpoch = session->documentEpoch();
    const auto findEmptyStep = [&](const QString &query, bool backward,
                                   QList<QVariant> &result) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = finished.size();
      QVERIFY(session->findRegularExpression(query, backward, true, emptyEpoch));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), before + 1, 10000);
      result = finished.last();
      QCOMPARE(result[0].toULongLong(), emptyEpoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QVERIFY2(result[5].toString().isEmpty(), qPrintable(result[5].toString()));
      QVERIFY(result[2].toBool());
      const bool expectTicket = !result[3].toString().contains('\n') &&
                                !result[3].toString().contains('\r');
      QCOMPARE(session->findMatchTicket(), expectTicket ? ticket : quint64(0));
      if (expectTicket && !readonly)
        QTRY_VERIFY(session->literalReplaceAvailable());
      else
        QVERIFY(!session->literalReplaceAvailable());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!commands->get("edit.undo")->enabled &&
              !commands->get("edit.redo")->enabled);
    };
    QList<QVariant> emptyStep1;
    findEmptyStep("^$", false, emptyStep1);
    if (QTest::currentTestFailed()) return;
    const auto rect1 = emptyStep1[4].toRectF();
    QVERIFY(!rect1.isEmpty());
    QCOMPARE(emptyStep1[3].toString(), QString("\n"));
    QList<QVariant> emptyStep2;
    findEmptyStep("^$", false, emptyStep2);
    if (QTest::currentTestFailed()) return;
    const auto rect2 = emptyStep2[4].toRectF();
    QVERIFY(!rect2.isEmpty() && rect2 != rect1);
    QCOMPARE(emptyStep2[3].toString(), QString("\n"));
    QList<QVariant> emptyStep3;
    findEmptyStep("^$", true, emptyStep3);
    if (QTest::currentTestFailed()) return;
    QCOMPARE(emptyStep3[4].toRectF(), rect1);
    QCOMPARE(emptyStep3[3].toString(), QString("\n"));
    QList<QVariant> emptyStep4;
    findEmptyStep("^$", true, emptyStep4);
    if (QTest::currentTestFailed()) return;
    QCOMPARE(emptyStep4[4].toRectF(), rect2);
    QCOMPARE(emptyStep4[3].toString(), QString("\n"));

    QTRY_VERIFY(session->findAvailable());
    QList<QVariant> postFindStep;
    findEmptyStep(pattern, false, postFindStep);
    if (QTest::currentTestFailed()) return;
    QVERIFY(!postFindStep[4].toRectF().isEmpty());
    QVERIFY(postFindStep[3].toString() == QString("Alpha12") ||
            postFindStep[3].toString() == QString("Alpha34"));

    const auto findAllEmptyStep = [&](const QString &query, int expectedCount,
                                      QRectF &allBounds) {
      QTRY_VERIFY(session->findAvailable());
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(query, true, emptyEpoch));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      const auto result = allFound.last();
      QCOMPARE(result[0].toULongLong(), emptyEpoch);
      const auto ticket = result[1].toULongLong();
      QVERIFY(ticket > lastTicket);
      lastTicket = ticket;
      QCOMPARE(result[2].toInt(), expectedCount);
      QVERIFY2(result[4].toString().isEmpty(), qPrintable(result[4].toString()));
      allBounds = result[3].toRectF();
      QVERIFY(!allBounds.isEmpty());
      QCOMPARE(session->findMatchTicket(), quint64(0));
      QVERIFY(!session->literalReplaceAvailable() && !session->dirty());
      QVERIFY(!session->dirtyStateUnknown());
      QVERIFY(!commands->get("edit.undo")->enabled &&
              !commands->get("edit.redo")->enabled);
    };
    QRectF emptyAllBounds;
    findAllEmptyStep("^$", 2, emptyAllBounds);
    if (QTest::currentTestFailed()) return;
    QVERIFY(emptyAllBounds.contains(rect1) && emptyAllBounds.contains(rect2));
    QRectF postAllBounds;
    findAllEmptyStep(pattern, 2, postAllBounds);
    if (QTest::currentTestFailed()) return;

    session->close(true);
    QVERIFY(emptySource.open(QIODevice::ReadOnly));
    QCOMPARE(emptySource.readAll(), emptyOriginal);
    emptySource.close();
    QVERIFY(source.open(QIODevice::ReadOnly));
    QCOMPARE(source.readAll(), original);
  }
  void literalFindAllWorkflow() {
    open("search validation.odt");
    key(1028 | 0x2000); // Ctrl+Home.
    QTRY_VERIFY(session->findAvailable());
    QSignalSpy finished(session,
                        &lm::DocumentSession::findAllFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto baseline = harness.workPath() + "/find-all-baseline.odt";
    QVERIFY(QFile::copy(owned, baseline));
    QVERIFY(!session->findAllLiteral({}, false, session->documentEpoch()));
    QVERIFY(!session->findAllLiteral("alpha", false,
                                     session->documentEpoch() - 1));
    QVERIFY(!session->dirty() && !session->findPending());

    QVERIFY(session->findAllLiteral("alpha", false,
                                    session->documentEpoch()));
    QVERIFY(session->findPending());
    QVERIFY(!session->findAllLiteral("alpha", false,
                                     session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QCOMPARE(finished.last()[0].toULongLong(), session->documentEpoch());
    QVERIFY(finished.last()[1].toULongLong() > 0);
    QCOMPARE(finished.last()[2].toInt(), 3);
    const auto allBounds = finished.last()[3].toRectF();
    QVERIFY(!allBounds.isEmpty());
    QVERIFY(finished.last()[4].toString().isEmpty());
    barrier();
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->literalReplaceAvailable());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);

    QVERIFY(session->findAllLiteral("alpha", true,
                                    session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QCOMPARE(finished.last()[2].toInt(), 1);
    QVERIFY(!finished.last()[3].toRectF().isEmpty() &&
            finished.last()[4].toString().isEmpty());
    QVERIFY(!session->dirty());

    QVERIFY(session->findAllLiteral("NO_MATCH_37B9", false,
                                    session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QCOMPARE(finished.last()[2].toInt(), 0);
    QVERIFY(finished.last()[3].toRectF().isEmpty() &&
            finished.last()[4].toString().isEmpty());
    QVERIFY(!session->dirty());

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto searched = harness.workPath() + "/find-all-searched.odt";
    QVERIFY(QFile::copy(owned, searched));
    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_literal_find_all.py"),
         baseline, searched});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->dirty());
    QTRY_VERIFY(session->findAvailable());

    const auto readonly = harness.workPath() + "/find-all readonly \u4e2d\u6587.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    QTRY_VERIFY(session->findAvailable());
    QVERIFY(session->findAllLiteral("\u4e2d\u6587\u67e5\u627e", false,
                                    session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    QCOMPARE(finished.last()[2].toInt(), 2);
    QVERIFY(finished.last()[4].toString().isEmpty() && !session->dirty());
    session->close();
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void literalFindAllInCurrentSelection_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void literalFindAllInCurrentSelection() {
    QFETCH(bool, readonly);
    open(readonly ? "readonly scoped search.odt" : "scoped search.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    QFile file(owned);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto before = file.readAll();
    file.close();
    QCOMPARE(session->readOnly(), readonly);
    QTRY_VERIFY(session->findAvailable());
    QVERIFY(!session->literalScopedFindAllAvailable());
    key(1028 | 0x2000);
    key(1029 | 0x1000);
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto caret = session->caret();
    QSignalSpy results(session, &lm::DocumentSession::findAllFinished);
    QVERIFY(!session->findAllLiteral("target", true, epoch, false, true,
                                     generation + 1, caret));
    QVERIFY(!session->findAllLiteral("target", true, epoch, false, true,
                                     generation, caret.translated(0, 1)));
    QVERIFY(!session->findPending() && !session->dirty());
    QVERIFY(session->findAllLiteral("target", true, epoch, false, true,
                                    generation, caret));
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 10000);
    QCOMPARE(results.last()[0].toULongLong(), epoch);
    QCOMPARE(results.last()[2].toInt(), 2);
    QVERIFY(!results.last()[3].toRectF().isEmpty());
    QVERIFY2(results.last()[4].toString().isEmpty(),
             qPrintable(results.last()[4].toString()));
    barrier();
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);
    QVERIFY(!session->findAllLiteral("Scope", true, epoch, false, true,
                                     generation, caret));
    QVERIFY(!session->findPending());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), before);
  }
  void literalReplaceWorkflow() {
    open("search validation.odt");
    key(1028 | 0x2000);
    const auto originalPath = owned;
    const auto originalText =
        QStringLiteral("Alpha alpha 中文查找 Alpha omega 中文查找.");
    const auto replacedText =
        QStringLiteral("BETA alpha 中文查找 Alpha omega 中文查找.");
    QCOMPARE(session->surroundingText(), originalText);
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto firstMatchTicket = session->findMatchTicket();
    const auto generation = session->textContextGeneration();
    QVERIFY(firstMatchTicket > 0);
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch() - 1,
        firstMatchTicket, generation));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch(),
        firstMatchTicket + 1, generation));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "Alpha", false, session->documentEpoch(),
        firstMatchTicket, generation));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", QString(1025, 'x'), false, session->documentEpoch(),
        firstMatchTicket, generation));
    QVERIFY(!session->dirty());
    QVERIFY(session->replaceCurrentLiteral(
        "alpha", "BETA", false, session->documentEpoch(),
        firstMatchTicket, generation));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool());
    QCOMPARE(replaced.last()[4].toString(), QString("alpha"));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(session->findMatchTicket() > firstMatchTicket);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto evidence = formattingEvidenceDir();
    if (!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      QVERIFY(QFile::copy(originalPath,
                          evidence + "/literal-replace-result.odt"));
    }
    session->open(QUrl::fromLocalFile(originalPath));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), replacedText);
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_literal_replace.py"),
                  originalPath, replacedText});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly search.odt");
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    const auto beforeReadonlyFind = found.size();
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), beforeReadonlyFind + 1, 10000);
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BLOCKED", false, session->documentEpoch(),
        session->findMatchTicket(), session->textContextGeneration()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void literalReplaceAllWorkflow_data() {
    QTest::addColumn<bool>("selectionOnly");
    QTest::newRow("document") << false;
    QTest::newRow("selected-paragraph") << true;
  }
  void literalReplaceAllWorkflow() {
    QFETCH(bool, selectionOnly);
    const auto row = QString::fromLatin1(QTest::currentDataTag());
    open(selectionOnly ? "scoped search.odt" : "search validation.odt", row);
    const auto source = owned;
    const auto originalText = selectionOnly
        ? QStringLiteral("Scope target target")
        : QStringLiteral("Alpha alpha 中文查找 Alpha omega 中文查找.");
    const auto replacedText = selectionOnly
        ? QStringLiteral("Scope CHANGED CHANGED")
        : QStringLiteral("Alpha alpha 已替换 Alpha omega 已替换.");
    const auto query = selectionOnly ? QString("target") : QString("中文查找");
    const auto replacement = selectionOnly ? QString("CHANGED") : QString("已替换");
    QCOMPARE(session->surroundingText(), originalText);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto selectFirstParagraph = [&] {
      key(1028 | 0x2000); // Ctrl+Home
      key(1029 | 0x1000); // Shift+End on the single rendered line
    };
    if (selectionOnly) {
      QVERIFY(!session->literalScopedReplaceAvailable());
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          session->textContextGeneration(), false, true, session->caret()));
      selectFirstParagraph();
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
      const auto oldGeneration = session->textContextGeneration();
      const auto originalCaret = session->caret();
      const int originalCursor = session->cursorPosition();
      const int originalAnchor = session->anchorPosition();
      key(1029 | 0x2000); // Ctrl+End, into the identical third paragraph
      key(1028);
      key(1029 | 0x1000);
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
      QTRY_VERIFY(session->caret() != originalCaret);
      QCOMPARE(session->surroundingText(), originalText);
      QCOMPARE(session->cursorPosition(), originalCursor);
      QCOMPARE(session->anchorPosition(), originalAnchor);
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          session->textContextGeneration(), false, true, originalCaret));
      key(1028 | 0x2000);
      QTRY_VERIFY(!session->literalScopedReplaceAvailable());
      selectFirstParagraph();
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          oldGeneration, false, true, session->caret()));
      QVERIFY(!session->replaceAllLiteral(
          query, replacement, true, session->documentEpoch(),
          session->textContextGeneration(), false, true,
          session->caret().translated(0, 1)));
      QVERIFY(!session->dirty());
    }
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->replaceAllLiteral(
        query, replacement, true, epoch - 1, generation, false, selectionOnly,
        session->caret()));
    QVERIFY(!session->replaceAllLiteral(
        query, replacement, true, epoch, generation + 1, false, selectionOnly,
        session->caret()));
    QVERIFY(!session->replaceAllLiteral(
        "same", "same", true, epoch, generation));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());

    QStringList snapshots;
    const auto snapshot = [&](const QString &phase) {
      const auto path = harness.workPath() + "/replace-all-" + row + "-" + phase + ".odt";
      QVERIFY(QFile::copy(source, path));
      snapshots.append(path);
    };
    snapshot("baseline");
    QVERIFY(session->replaceAllLiteral(
        query, replacement, true, epoch, generation, false, selectionOnly,
        session->caret()));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("undo");

    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("redo");

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QCOMPARE(session->surroundingText(), replacedText);
    QVERIFY(!session->dirty());
    snapshot("reopened");
    QProcess oracle;
    QStringList arguments{QStringLiteral(
        LM_TEST_SCRIPTS "/verify_literal_replace_all.py")};
    if (selectionOnly)
      arguments.append("--selection");
    arguments.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE), arguments);
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();

    const auto beforeMissing = replaced.size();
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    if (selectionOnly) {
      selectFirstParagraph();
      QTRY_VERIFY(session->literalScopedReplaceAvailable());
    }
    QVERIFY(session->replaceAllLiteral(
        "NO_MATCH_REPLACE_ALL_37B9", "BAD", true,
        session->documentEpoch(), session->textContextGeneration(),
        false, selectionOnly, session->caret()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), beforeMissing + 1, 35000);
    QVERIFY(!replaced.last()[1].toBool() &&
            replaced.last()[2].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(session->surroundingText(), replacedText);

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath(selectionOnly ? "readonly scoped search.odt"
                                                      : "readonly search.odt");
    QFile readOnlyFile(readOnly); QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll(); readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly() && !session->literalReplaceAllAvailable());
    if (selectionOnly)
      selectFirstParagraph();
    QVERIFY(!session->literalScopedReplaceAvailable());
    QVERIFY(!session->replaceAllLiteral(
        query, "BLOCKED", false, session->documentEpoch(),
        session->textContextGeneration(), false, selectionOnly, session->caret()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void literalReplaceLastMatchAndSelectionInvalidation() {
    open("search validation.odt");
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceFinished);
    QVERIFY(session->findLiteral("omega", false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto ticket = session->findMatchTicket();
    QVERIFY(session->replaceCurrentLiteral(
        "omega", "FINAL", true, session->documentEpoch(), ticket,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QVERIFY(replaced.last()[4].toString().isEmpty());
    QVERIFY(!session->literalReplaceAvailable() &&
            session->findMatchTicket() == 0);
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(!session->dirty());

    const auto count = found.size();
    QVERIFY(session->findLiteral("alpha", false, false,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto invalidatedTicket = session->findMatchTicket();
    const auto invalidatedGeneration = session->textContextGeneration();
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BLOCKED", false, session->documentEpoch(),
        invalidatedTicket, invalidatedGeneration));
    QVERIFY(!session->dirty() && !session->literalReplacePending());
  }
  void regularExpressionReplaceWorkflow() {
    open("regular expression search.odt");
    key(1028 | 0x2000);
    const auto source = owned;
    const QString originalText = QStringLiteral("Alpha12 plain alpha50 Alpha34.");
    const QString step1Text = QStringLiteral("12-Alpha plain alpha50 Alpha34.");
    const QString step2Text = QStringLiteral("12-Alpha plain alpha50 34-Alpha.");
    QCOMPARE(session->surroundingText(), originalText);
    QVERIFY(session->regularExpressionReplaceSupported());
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", false, true, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto firstTicket = session->findMatchTicket();
    const auto firstGen = session->textContextGeneration();
    QVERIFY(firstTicket > 0);
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch - 1, firstTicket, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket + 1, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket, firstGen + 1));
    QVERIFY(!session->replaceCurrentLiteral(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", QString(1025, 'x'), true, epoch, firstTicket, firstGen));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "a\nb", true, epoch, firstTicket, firstGen));
    QVERIFY(!session->dirty());

    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, firstTicket, firstGen));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool());
    QCOMPARE(replaced.last()[4].toString(), QString("Alpha34"));
    QCOMPARE(session->surroundingText(), step1Text);
    QVERIFY(session->literalReplaceAvailable());
    const auto secondTicket = session->findMatchTicket();
    QVERIFY(secondTicket > firstTicket);

    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, secondTicket,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 2, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QVERIFY(replaced.last()[4].toString().isEmpty());
    QCOMPARE(session->surroundingText(), step2Text);
    QVERIFY(!session->literalReplaceAvailable() &&
            session->findMatchTicket() == 0);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), step1Text);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), step2Text);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), step2Text);
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
                  QStringLiteral("--phase"), source,
                  QStringLiteral(R"(["12-Alpha plain alpha50 34-Alpha."])")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Sequential identical-text matches + empty replacement "" + ^$ guard.
    const QString seqPath = harness.workPath() + "/regex-identical-empty.odt";
    QFile::remove(seqPath);
    QProcess seqFixture;
    seqFixture.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral("-c"),
         QStringLiteral(
             "import sys, zipfile\n"
             "src, dst = sys.argv[1], sys.argv[2]\n"
             "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
             "new = ('<text:p text:style-name=\"Uniform\">Alpha12 plain Alpha12 end.</text:p>'"
             "'<text:p text:style-name=\"Uniform\"/>'"
             "'<text:p text:style-name=\"Uniform\">Tail</text:p>')\n"
             "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
             "  for item in zin.infolist():\n"
             "    data = zin.read(item.filename)\n"
             "    if item.filename == 'content.xml':\n"
             "      data = data.decode('utf-8').replace(old, new, 1).encode('utf-8')\n"
             "    zout.writestr(item, data)\n"),
         QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir().filePath("regular expression search.odt"),
         seqPath});
    QVERIFY(seqFixture.waitForFinished(10000) && seqFixture.exitCode() == 0);
    session->open(QUrl::fromLocalFile(seqPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto seqEpoch = session->documentEpoch();
    const auto foundBeforeSeq = found.size();
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", false, true, seqEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), foundBeforeSeq + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto seqTicket1 = session->findMatchTicket();
    const auto replacedBeforeSeq = replaced.size();
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, seqEpoch, seqTicket1,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replacedBeforeSeq + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QString("Alpha12"));
    QCOMPARE(session->surroundingText(), QString("12-Alpha plain Alpha12 end."));
    QVERIFY(session->literalReplaceAvailable());
    const auto seqTicket2 = session->findMatchTicket();
    QVERIFY(seqTicket2 > seqTicket1);
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "", true, seqEpoch, seqTicket2,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replacedBeforeSeq + 2, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QCOMPARE(session->surroundingText(), QString("12-Alpha plain  end."));
    QVERIFY(!session->literalReplaceAvailable());

    const auto emptyFoundBefore = found.size();
    QVERIFY(session->findRegularExpression("^$", false, true, seqEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), emptyFoundBefore + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("\n"));
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentRegularExpression(
        "^$", "", true, seqEpoch, session->findMatchTicket(),
        session->textContextGeneration()));

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly regular expression search.odt");
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() > seqEpoch, 20000);
    barrier();
    QVERIFY(session->readOnly());
    const auto beforeRoFind = found.size();
    QVERIFY(session->findRegularExpression(
        "(Alpha)([0-9]+)", false, true, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), beforeRoFind + 1, 10000);
    QTRY_VERIFY(session->textSelectionValid());
    QVERIFY(!session->literalReplaceAvailable());
    QVERIFY(!session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->findMatchTicket(), session->textContextGeneration()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":2},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void identicalParagraphsSingleReplace_data() {
    QTest::addColumn<bool>("regularExpression");
    QTest::newRow("regex") << true;
    QTest::newRow("literal") << false;
  }
  void identicalParagraphsSingleReplace() {
    QFETCH(bool, regularExpression);
    const auto row = QString::fromLatin1(QTest::currentDataTag());
    open("regular expression search.odt", row);
    const auto buildOdt = [&](const QString &name, const QString &bodyXml,
                              QString &dst) {
      dst = harness.workPath() + "/" + name + "-" + row + ".odt";
      QFile::remove(dst);
      QProcess proc;
      proc.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral("-c"),
           QStringLiteral(
               "import sys, zipfile\n"
               "src, dst, new = sys.argv[1], sys.argv[2], sys.argv[3]\n"
               "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
               "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
               "  for item in zin.infolist():\n"
               "    data = zin.read(item.filename)\n"
               "    if item.filename == 'content.xml':\n"
               "      text = data.decode('utf-8')\n"
               "      assert old in text\n"
               "      data = text.replace(old, new, 1).encode('utf-8')\n"
               "    zout.writestr(item, data)\n"),
           QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
               .dir().filePath("regular expression search.odt"),
           dst, bodyXml});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    const auto verifyXml = [&](const QString &path, const QString &expectedJson) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
                    QStringLiteral("--phase"), path, expectedJson});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const QString twoIdentical = QStringLiteral(
        "<text:p text:style-name=\"Uniform\">Alpha12</text:p>"
        "<text:p text:style-name=\"Uniform\">Alpha12</text:p>");
    const QString pattern =
        regularExpression ? QStringLiteral("Alpha[0-9]+")
                          : QStringLiteral("Alpha12");
    const auto findQuery = [&](bool backward, quint64 epoch) {
      return regularExpression
          ? session->findRegularExpression(pattern, backward, true, epoch)
          : session->findLiteral(pattern, backward, true, epoch);
    };
    const auto replaceCurrent = [&](const QString &replacement, quint64 epoch,
                                    quint64 ticket, quint64 gen) {
      return regularExpression
          ? session->replaceCurrentRegularExpression(
                pattern, replacement, true, epoch, ticket, gen)
          : session->replaceCurrentLiteral(
                pattern, replacement, true, epoch, ticket, gen);
    };

    // 1. Forward single Replace across consecutive identical paragraphs.
    QString fwdPath;
    buildOdt("ident-fwd", twoIdentical, fwdPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(fwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto epoch = session->documentEpoch();
    QVERIFY(findQuery(false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto firstTicket = session->findMatchTicket();
    QVERIFY(firstTicket > 0);

    QVERIFY(replaceCurrent("Beta", epoch, firstTicket,
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool());
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(replaced.last()[6].toString().isEmpty());
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto secondTicket = session->findMatchTicket();
    QVERIFY(secondTicket > firstTicket);

    // Immediate Step 2 without re-finding replaces Paragraph 2 cleanly.
    QVERIFY(replaceCurrent("Beta", epoch, secondTicket,
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 2, 15000);
    QVERIFY2(replaced.last()[2].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QVERIFY(!session->literalReplaceAvailable());
    QCOMPARE(session->surroundingText(), QStringLiteral("Beta"));

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(session->surroundingText(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(fwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() > epoch,
                             20000);
    barrier();
    QCOMPARE(session->surroundingText(), QStringLiteral("Beta"));
    verifyXml(fwdPath, QStringLiteral(R"(["Beta", "Beta"])"));

    // 2. Backward single Replace across consecutive identical paragraphs.
    QString bwdPath;
    buildOdt("ident-bwd", twoIdentical, bwdPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(bwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    const auto bwdEpoch = session->documentEpoch();
    const auto bwdFoundBefore = found.size();
    QVERIFY(findQuery(true, bwdEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), bwdFoundBefore + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto bwdReplaceBefore = replaced.size();
    QVERIFY(replaceCurrent("Gamma", bwdEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), bwdReplaceBefore + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(replaceCurrent("Gamma", bwdEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), bwdReplaceBefore + 2, 15000);
    QVERIFY2(replaced.last()[2].toBool() && !replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    const auto savedBeforeBwd = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBeforeBwd + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(bwdPath, QStringLiteral(R"(["Gamma", "Gamma"])"));

    if (!regularExpression)
      return;

    // 3. Regex $0 self-referential & empty "" on consecutive identical paragraphs.
    QString refPath;
    buildOdt("ident-ref", twoIdentical, refPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(refPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto refEpoch = session->documentEpoch();
    const auto refFoundBefore = found.size();
    QVERIFY(findQuery(false, refEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), refFoundBefore + 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto refReplaceBefore = replaced.size();
    QVERIFY(replaceCurrent("$0", refEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), refReplaceBefore + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QVERIFY(replaceCurrent("$0", refEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), refReplaceBefore + 2, 15000);
    // $0 keeps "Alpha12" in Paragraph 1, so Writer wraps back to it.
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty());

    QString emptyPath;
    buildOdt("ident-empty", twoIdentical, emptyPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(emptyPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto emptyEpoch = session->documentEpoch();
    const auto emptyFoundBefore = found.size();
    QVERIFY(findQuery(false, emptyEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), emptyFoundBefore + 1, 10000);
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto emptyReplaceBefore = replaced.size();
    QVERIFY(replaceCurrent("", emptyEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), emptyReplaceBefore + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->literalReplaceError().isEmpty() &&
            session->literalReplaceAllAvailable());
    QVERIFY(replaceCurrent("", emptyEpoch, session->findMatchTicket(),
                           session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), emptyReplaceBefore + 2, 15000);
    QVERIFY2(replaced.last()[2].toBool() && !replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    const auto savedBeforeEmpty = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBeforeEmpty + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(emptyPath, QStringLiteral(R"(["", ""])"));
  }
  void regularExpressionReplaceEdgeCases() {
    open("regular expression search.odt");
    const auto buildOdt = [&](const QString &name, const QString &bodyXml,
                              QString &dst) {
      dst = harness.workPath() + "/" + name + ".odt";
      QFile::remove(dst);
      QProcess proc;
      proc.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral("-c"),
           QStringLiteral(
               "import sys, zipfile\n"
               "src, dst, new = sys.argv[1], sys.argv[2], sys.argv[3]\n"
               "old = '<text:p text:style-name=\"Uniform\">Alpha12 plain alpha50 Alpha34.</text:p>'\n"
               "with zipfile.ZipFile(src, 'r') as zin, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as zout:\n"
               "  for item in zin.infolist():\n"
               "    data = zin.read(item.filename)\n"
               "    if item.filename == 'content.xml':\n"
               "      text = data.decode('utf-8')\n"
               "      assert old in text\n"
               "      data = text.replace(old, new, 1).encode('utf-8')\n"
               "    zout.writestr(item, data)\n"),
           QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
               .dir().filePath("regular expression search.odt"),
           dst, bodyXml});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    const auto verifyXml = [&](const QString &path, const QString &expectedJson) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
                    QStringLiteral("--phase"), path, expectedJson});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy replacedAll(session,
                           &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);

    // 1. Backward regex Replace after Find Previous (leading <text:s/> space).
    QString bwdPath;
    buildOdt("edge-bwd-regex",
             "<text:p text:style-name=\"Uniform\">Alpha12 mid Alpha34 tail Alpha56.</text:p>",
             bwdPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(bwdPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    const auto bwdEpoch = session->documentEpoch();
    QVERIFY(session->findRegularExpression("(Alpha)([0-9]+)", true, true, bwdEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha56"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, bwdEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha34"));
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, bwdEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 2, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha12"));
    QVERIFY(session->replaceCurrentRegularExpression(
        "(Alpha)([0-9]+)", "", true, bwdEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 3, 15000);
    QVERIFY2(replaced.last()[2].toBool() && !replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(session->surroundingText(),
             QStringLiteral(" mid 34-Alpha tail 56-Alpha."));
    for (int i = 0; i < 3; ++i) {
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
    }
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha12 mid Alpha34 tail Alpha56."));
    QTRY_VERIFY(!session->dirty());
    for (int i = 0; i < 3; ++i) {
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
    }
    QCOMPARE(session->surroundingText(),
             QStringLiteral(" mid 34-Alpha tail 56-Alpha."));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(bwdPath, QStringLiteral(R"([" mid 34-Alpha tail 56-Alpha."])"));

    // 2. ^$ under Replace All: non-empty cursor, empty cursor, non-empty replacement, no-match.
    QString emptyMultiPath;
    buildOdt("edge-empty-multi",
             "<text:p text:style-name=\"Uniform\">First</text:p>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\">Second</text:p>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\">Third</text:p>",
             emptyMultiPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(emptyMultiPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QCOMPARE(session->surroundingText(), QStringLiteral("First"));
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 1, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(emptyMultiPath, QStringLiteral(R"(["First", "Second", "Third"])"));

    QString emptyCurPath;
    buildOdt("edge-empty-cursor",
             "<text:p text:style-name=\"Uniform\">First</text:p>"
             "<text:p text:style-name=\"Uniform\"/>"
             "<text:p text:style-name=\"Uniform\">Third</text:p>",
             emptyCurPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(emptyCurPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    key(1024);
    QTRY_COMPARE(session->surroundingText(), QString());
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 2, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "FILL", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 3, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(emptyCurPath, QStringLiteral(R"(["First", "FILLThird"])"));

    QString noEmptyPath;
    buildOdt("edge-no-empty",
             "<text:p text:style-name=\"Uniform\">First</text:p>"
             "<text:p text:style-name=\"Uniform\">Second</text:p>",
             noEmptyPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(noEmptyPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "^$", "FILL", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 4, 35000);
    QVERIFY(!replacedAll.last()[1].toBool() &&
            replacedAll.last()[2].toString().isEmpty());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    // 3. replacement == pattern on matching text (single Replace & Replace All).
    QString samePatPath;
    buildOdt("edge-same-pattern",
             "<text:p text:style-name=\"Uniform\">Alpha12 plain Alpha34.</text:p>",
             samePatPath);
    if (QTest::currentTestFailed()) return;
    session->open(QUrl::fromLocalFile(samePatPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    const auto patEpoch = session->documentEpoch();
    const auto foundBeforePat = found.size();
    QVERIFY(session->findRegularExpression("Alpha[0-9]+", false, true, patEpoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), foundBeforePat + 1, 10000);
    QCOMPARE(found.last()[3].toString(), QStringLiteral("Alpha12"));
    QTRY_VERIFY(session->literalReplaceAvailable());
    const auto replaceBeforePat = replaced.size();
    QVERIFY(session->replaceCurrentRegularExpression(
        "Alpha[0-9]+", "Alpha[0-9]+", true, patEpoch,
        session->findMatchTicket(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replaceBeforePat + 1, 15000);
    QVERIFY2(replaced.last()[2].toBool() && replaced.last()[3].toBool(),
             qPrintable(replaced.last()[6].toString()));
    QCOMPARE(replaced.last()[4].toString(), QStringLiteral("Alpha34"));
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha[0-9]+ plain Alpha34."));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha12 plain Alpha34."));
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(session->literalReplaceAllAvailable() &&
                session->regularExpressionReplaceSupported());
    QVERIFY(session->replaceAllRegularExpression(
        "Alpha[0-9]+", "Alpha[0-9]+", true, patEpoch,
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 5, 35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QCOMPARE(session->surroundingText(),
             QStringLiteral("Alpha[0-9]+ plain Alpha[0-9]+."));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyXml(samePatPath,
              QStringLiteral(R"(["Alpha[0-9]+ plain Alpha[0-9]+."])"));
  }
  void regularExpressionReplaceAllWorkflow() {
    open("regular expression search.odt");
    const auto source = owned;
    const QString originalText = QStringLiteral("Alpha12 plain alpha50 Alpha34.");
    const QString replacedText = QStringLiteral("12-Alpha plain alpha50 34-Alpha.");
    QCOMPARE(session->surroundingText(), originalText);
    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch - 1, generation));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, generation + 1));
    QVERIFY(!session->replaceAllRegularExpression(
        "", "$2-$1", true, epoch, generation));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", QString(1025, 'x'), true, epoch, generation));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());

    QStringList snapshots;
    const auto snapshot = [&](const QString &phase) {
      const auto path = harness.workPath() + "/regex-replace-all-" + phase + ".odt";
      QVERIFY(QFile::copy(source, path));
      snapshots.append(path);
    };
    snapshot("baseline");
    QVERIFY(session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, generation));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalText);
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("undo");

    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replacedText);
    QTRY_VERIFY(session->dirty());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("redo");

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), replacedText);
    QVERIFY(!session->dirty());
    snapshot("reopened");
    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
         "--phase", snapshots[0], R"(["Alpha12 plain alpha50 Alpha34."])",
         "--phase", snapshots[1], R"(["12-Alpha plain alpha50 34-Alpha."])",
         "--phase", snapshots[2], R"(["Alpha12 plain alpha50 Alpha34."])",
         "--phase", snapshots[3], R"(["12-Alpha plain alpha50 34-Alpha."])",
         "--phase", snapshots[4], R"(["12-Alpha plain alpha50 34-Alpha."])"});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // No-match and invalid regex leave !dirty(); replacement == pattern with
    // matchCase=true is NOT rejected by the literal no-op guard.
    for (const auto &[pattern, replacement] :
         QList<QPair<QString, QString>>{
             {"Missing[0-9]+", "$0"}, {"[", "$0"}, {"Alpha[0-9]+", "Alpha[0-9]+"}}) {
      const auto before = replaced.size();
      QTRY_VERIFY(session->literalReplaceAllAvailable());
      QVERIFY(session->replaceAllRegularExpression(
          pattern, replacement, true, session->documentEpoch(),
          session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), before + 1, 35000);
      QVERIFY(!replaced.last()[1].toBool() &&
              replaced.last()[2].toString().isEmpty());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(session->surroundingText(), replacedText);
    }

    // Empty replacement "" on regex Replace All.
    QTRY_VERIFY(session->literalReplaceAllAvailable());
    const auto beforeEmptyAll = replaced.size();
    QVERIFY(session->replaceAllRegularExpression(
        "plain ", "", true, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), beforeEmptyAll + 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QCOMPARE(session->surroundingText(), QString("12-Alpha alpha50 34-Alpha."));
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(), replacedText);

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly regular expression search.odt");
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly() && !session->literalReplaceAllAvailable());
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration()));
    session->command(
        ".uno:ExecuteSearch",
        R"({"SearchItem.Command":{"type":"short","value":3},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2}})");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void regularExpressionScopedFindAllWorkflow_data() {
    QTest::addColumn<bool>("readonly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void regularExpressionScopedFindAllWorkflow() {
    QFETCH(bool, readonly);
    open(readonly ? "readonly regular expression search.odt"
                  : "regular expression search.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    const auto target = harness.workPath() + "/scoped-regex-find-all-" +
                        QString::fromLatin1(QTest::currentDataTag()) + ".odt";
    QFile::remove(target);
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
         owned, target});
    QVERIFY(builder.waitForFinished(10000));
    QVERIFY2(builder.exitStatus() == QProcess::NormalExit &&
                 builder.exitCode() == 0,
             builder.readAllStandardError().constData());
    QFile file(target);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto originalBytes = file.readAll();
    file.close();
    session->open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->readOnly(), readonly);
    QVERIFY(session->scopedRegularExpressionSupported());

    const auto selectSpan = [&](int offset, int len) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
      for (int i = 0; i < offset; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
      for (int i = 0; i < len; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      barrier();
    };

    // Multi-paragraph selection (Ctrl+A) must be rejected by worker scope verification.
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(!session->selectedText().isEmpty());
    QSignalSpy multiParaFind(session,
                             &lm::DocumentSession::findAllFinished);
    if (session->findAllRegularExpression(
            "Alpha[0-9]+", true, session->documentEpoch(), false, true,
            session->textContextGeneration(), session->caret())) {
      QTRY_COMPARE_WITH_TIMEOUT(multiParaFind.size(), 1, 10000);
      QCOMPARE(multiParaFind.last()[2].toInt(), 0);
      QCOMPARE(multiParaFind.last()[4].toString(),
               tr("The selected range changed or cannot be verified"));
    } else {
      QVERIFY(!session->literalScopedFindAllAvailable());
    }
    // Collapsed cursor must remain excluded at DocumentSession.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QVERIFY(!session->literalScopedFindAllAvailable());
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, session->documentEpoch(), false, true,
        session->textContextGeneration(), session->caret()));

    // Partial single-paragraph selection.
    // LoadReadonly Writer scrolls on unmodified Right; use col 0..19 via Shift+Right
    // on readonly while still excluding Alpha34, Alpha99, P2, and P3.
    const QString scopedSpan = readonly
        ? QStringLiteral("Alpha00 mid Alpha12")
        : QStringLiteral("mid Alpha12 Alpha34 tail");
    const auto selectScopedSpan = [&] {
      selectSpan(readonly ? 0 : 8, readonly ? 19 : 24);
      QTRY_COMPARE(session->selectedText(), scopedSpan);
    };
    selectScopedSpan();
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto gen = session->textContextGeneration();
    const auto caret = session->caret();

    // Stale epoch / generation / caret fail closed without dirtying state.
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch - 1, false, true, gen, caret));
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch, false, true, gen + 1, caret));
    QCOMPARE(session->findError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch, false, true, gen, caret.translated(0, 1)));
    QCOMPARE(session->findError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->findPending() && !session->dirty());

    QSignalSpy allFound(session, &lm::DocumentSession::findAllFinished);
    QVERIFY(session->findAllRegularExpression(
        "Alpha[0-9]+", true, epoch, false, true, gen, caret));
    QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), 1, 10000);
    QCOMPARE(allFound.last()[0].toULongLong(), epoch);
    QCOMPARE(allFound.last()[2].toInt(), 2);
    QVERIFY(!allFound.last()[3].toRectF().isEmpty());
    QVERIFY2(allFound.last()[4].toString().isEmpty(),
             qPrintable(allFound.last()[4].toString()));
    barrier();
    QCOMPARE(session->findMatchTicket(), quint64(0));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled &&
                !commands->get("edit.redo")->enabled);

    // Anchors remain paragraph-anchored: mid-paragraph boundaries do not match ^/$.
    selectScopedSpan();
    for (const auto &anchorPattern :
         readonly ? QStringList{"Alpha12$"} : QStringList{"^mid", "tail$"}) {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          anchorPattern, true, session->documentEpoch(), false, true,
          session->textContextGeneration(), session->caret()));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 0);
      QVERIFY(allFound.last()[4].toString().isEmpty());
      QCOMPARE(session->selectedText(), scopedSpan);
      QVERIFY(!session->dirty());
    }

    // Col-0 selection ("Alpha00 mid") matches ^Alpha[0-9]+ once.
    selectSpan(0, 11);
    QTRY_COMPARE(session->selectedText(), QString("Alpha00 mid"));
    {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          "^Alpha[0-9]+", true, session->documentEpoch(), false, true,
          session->textContextGeneration(), session->caret()));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 1);
      QVERIFY(allFound.last()[4].toString().isEmpty());
    }

    // No-match inside partial selection preserves selection/gen/caret for follow-up Find All.
    selectScopedSpan();
    const auto preservedGen = session->textContextGeneration();
    const auto preservedCaret = session->caret();
    {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          "Outside|Alpha56|Alpha99", true, session->documentEpoch(), false, true,
          preservedGen, preservedCaret));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 0);
      QVERIFY(allFound.last()[4].toString().isEmpty());
      QCOMPARE(session->selectedText(), scopedSpan);
      QCOMPARE(session->textContextGeneration(), preservedGen);
      QCOMPARE(session->caret(), preservedCaret);
      QVERIFY(!session->dirty());
    }
    {
      const auto before = allFound.size();
      QVERIFY(session->findAllRegularExpression(
          "Alpha[0-9]+", true, session->documentEpoch(), false, true,
          preservedGen, preservedCaret));
      QTRY_COMPARE_WITH_TIMEOUT(allFound.size(), before + 1, 10000);
      QCOMPARE(allFound.last()[2].toInt(), 2);
      QVERIFY(allFound.last()[4].toString().isEmpty());
      QVERIFY(!session->dirty());
    }
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), originalBytes);
  }
  void regularExpressionScopedReplaceAllWorkflow() {
    open("regular expression search.odt");
    const auto buildThreePara = [&](bool readonly, const QString &name,
                                    QString &dst) {
      dst = harness.workPath() + "/" + name + ".odt";
      QFile::remove(dst);
      QProcess proc;
      proc.start(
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
           QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
               .dir()
               .filePath(readonly ? "readonly regular expression search.odt"
                                  : "regular expression search.odt"),
           dst});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    QString source;
    buildThreePara(false, "scoped-regex-replace-all", source);
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->scopedRegularExpressionSupported());

    const auto selectSpan = [&](bool fromDocEnd, int offset, int len) {
      session->key(LOK_KEYEVENT_KEYINPUT, 0, (fromDocEnd ? 1029 : 1028) | 0x2000);
      if (fromDocEnd)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028);
      for (int i = 0; i < offset; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
      for (int i = 0; i < len; ++i)
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
      barrier();
    };

    // Multi-paragraph selection (Ctrl+A) must be rejected by worker scope verification.
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(!session->selectedText().isEmpty());
    QSignalSpy multiParaReplace(session,
                                &lm::DocumentSession::literalReplaceAllFinished);
    if (session->replaceAllRegularExpression(
            "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
            session->textContextGeneration(), false, true, session->caret())) {
      QTRY_COMPARE_WITH_TIMEOUT(multiParaReplace.size(), 1, 15000);
      QVERIFY(!multiParaReplace.last()[1].toBool());
      QCOMPARE(multiParaReplace.last()[2].toString(),
               tr("The selected range changed or cannot be verified"));
    } else {
      QVERIFY(!session->literalScopedReplaceAvailable());
    }
    QVERIFY(!session->dirty());
    // Collapsed cursor must remain excluded at DocumentSession.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QVERIFY(!session->literalScopedReplaceAvailable());
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, session->caret()));

    // Identical P1 vs P3 caret guard.
    selectSpan(false, 8, 24);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid Alpha12 Alpha34 tail"));
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    const auto p1Gen = session->textContextGeneration();
    const auto p1Caret = session->caret();
    const auto p1Text = session->surroundingText();

    selectSpan(true, 8, 24);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid Alpha12 Alpha34 tail"));
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    QTRY_VERIFY(session->caret() != p1Caret);
    QCOMPARE(session->surroundingText(), p1Text);
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, p1Caret));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));

    // Re-select P1 and reject stale epoch / generation / caret.
    selectSpan(false, 8, 24);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid Alpha12 Alpha34 tail"));
    const auto epoch = session->documentEpoch();
    const auto gen = session->textContextGeneration();
    const auto caret = session->caret();
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, p1Gen, false, true, caret));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch - 1, gen, false, true, caret));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, gen + 1, false, true, caret));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, gen, false, true,
        caret.translated(0, 1)));
    QCOMPARE(session->literalReplaceError(),
             tr("The selected range changed or cannot be verified"));
    QVERIFY(!session->dirty());

    QSignalSpy replaced(session,
                        &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);

    // Anchor and outside-selection patterns leave !dirty() and selection preserved.
    for (const auto &[pattern, replacement] :
         QList<QPair<QString, QString>>{{"^mid", ""}, {"Outside|Alpha99", "BAD"}}) {
      const auto before = replaced.size();
      QVERIFY(session->replaceAllRegularExpression(
          pattern, replacement, true, epoch, gen, false, true, caret));
      QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), before + 1, 35000);
      QVERIFY(!replaced.last()[1].toBool() &&
              replaced.last()[2].toString().isEmpty());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(session->selectedText(),
               QString("mid Alpha12 Alpha34 tail"));
      QCOMPARE(session->caret(), caret);
    }

    QStringList snapshots;
    const auto snapshot = [&](const QString &phase) {
      const auto path =
          harness.workPath() + "/scoped-regex-replace-all-" + phase + ".odt";
      QVERIFY(QFile::copy(source, path));
      snapshots.append(path);
    };
    const QString originalP1 =
        QStringLiteral("Alpha00 mid Alpha12 Alpha34 tail Alpha99.");
    const QString replacedP1 =
        QStringLiteral("Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.");
    snapshot("baseline");

    const auto replaceBefore = replaced.size();
    QVERIFY(session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, epoch, gen, false, true, caret));
    QVERIFY(session->literalReplacePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), replaceBefore + 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QTRY_COMPARE(session->surroundingText(), replacedP1);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("applied");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), originalP1);
    QTRY_VERIFY(session->dirty() && commands->get("edit.redo")->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("undo");

    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replacedP1);
    QTRY_VERIFY(session->dirty());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    snapshot("redo");

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QCOMPARE(session->surroundingText(), replacedP1);
    QVERIFY(!session->dirty());
    snapshot("reopened");

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
         "--phase", snapshots[0],
         R"(["Alpha00 mid Alpha12 Alpha34 tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[1],
         R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[2],
         R"(["Alpha00 mid Alpha12 Alpha34 tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[3],
         R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])",
         "--phase", snapshots[4],
         R"(["Alpha00 mid 12-Alpha 34-Alpha tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])"});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Scoped empty replacement "".
    selectSpan(false, 8, 26);
    QTRY_COMPARE(session->selectedText(),
                 QString("mid 12-Alpha 34-Alpha tail"));
    QTRY_VERIFY(session->literalScopedReplaceAvailable());
    const auto emptyBefore = replaced.size();
    QVERIFY(session->replaceAllRegularExpression(
        "[0-9]+-Alpha ", "", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, session->caret()));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), emptyBefore + 1, 35000);
    QVERIFY2(replaced.last()[1].toBool(),
             qPrintable(replaced.last()[2].toString()));
    QCOMPARE(session->surroundingText(),
             QString("Alpha00 mid tail Alpha99."));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess emptyOracle;
    emptyOracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_regex_replace.py"),
         "--phase", source,
         R"(["Alpha00 mid tail Alpha99.", "Outside Alpha56 mid Alpha78.", "Alpha00 mid Alpha12 Alpha34 tail Alpha99."])"});
    QVERIFY(emptyOracle.waitForFinished(10000));
    QVERIFY2(emptyOracle.exitStatus() == QProcess::NormalExit &&
                 emptyOracle.exitCode() == 0,
             emptyOracle.readAllStandardError().constData());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QCOMPARE(session->surroundingText(), replacedP1);

    // LoadReadonly + raw .uno:ExecuteSearch Command=3 SearchFlags=0x1800 rejection.
    QString readOnly;
    buildThreePara(true, "readonly-scoped-regex-replace", readOnly);
    QFile readOnlyFile(readOnly);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto readOnlyBytes = readOnlyFile.readAll();
    readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly());
    selectSpan(false, 0, 19);
    QTRY_COMPARE(session->selectedText(),
                 QString("Alpha00 mid Alpha12"));
    QVERIFY(!session->literalScopedReplaceAvailable());
    QVERIFY(!session->replaceAllRegularExpression(
        "(Alpha)([0-9]+)", "$2-$1", true, session->documentEpoch(),
        session->textContextGeneration(), false, true, session->caret()));
    session->command(
        ".uno:ExecuteSearch",
        R"json({"SearchItem.Command":{"type":"short","value":3},"SearchItem.SearchFlags":{"type":"long","value":6144},"SearchItem.AlgorithmType":{"type":"short","value":1},"SearchItem.AlgorithmType2":{"type":"short","value":2},"SearchItem.SearchString":{"type":"string","value":"(Alpha)([0-9]+)"},"SearchItem.ReplaceString":{"type":"string","value":"$2-$1"}})json");
    QVERIFY(!session->dirty() && !session->literalReplacePending());
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), readOnlyBytes);
  }
  void literalDiacriticWorkflow_data() {
    QTest::addColumn<bool>("readOnly");
    QTest::newRow("writable") << false;
    QTest::newRow("readonly") << true;
  }
  void literalDiacriticWorkflow() {
    QFETCH(bool, readOnly);
    open(readOnly ? "readonly diacritic search.odt" : "diacritic search.odt",
         QString::fromLatin1(QTest::currentDataTag()));
    const auto original = QStringLiteral("cafe café Cafe Café");
    QCOMPARE(session->surroundingText(), original);
    QCOMPARE(session->readOnly(), readOnly);
    QVERIFY(session->diacriticSearchSupported());
    const auto epoch = session->documentEpoch();
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QSignalSpy all(session, &lm::DocumentSession::findAllFinished);
    QSignalSpy replaced(session, &lm::DocumentSession::literalReplaceFinished);
    QSignalSpy replacedAll(session, &lm::DocumentSession::literalReplaceAllFinished);
    QSignalSpy saved(session, &lm::DocumentSession::saved);

    const auto findAll = [&](bool matchCase, bool matchDiacritics, int count) {
      const auto size = all.size();
      QVERIFY(session->findAllLiteral("cafe", matchCase, epoch, false, false, 0,
                                      {}, matchDiacritics));
      QTRY_COMPARE_WITH_TIMEOUT(all.size(), size + 1, 10000);
      QVERIFY2(all.last()[4].toString().isEmpty(), qPrintable(all.last()[4].toString()));
      QCOMPARE(all.last()[2].toInt(), count);
      QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    };
    findAll(false, false, 4);
    findAll(false, true, 2);
    findAll(true, true, 1);

    key(1028 | 0x2000); // Ctrl+Home
    const auto find = [&](const QString &query, bool strict, const QString &expected) {
      const auto size = found.size();
      QVERIFY(session->findLiteral(query, false, true, epoch, false, strict));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), size + 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      QCOMPARE(found.last()[3].toString(), expected);
      QTRY_VERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    };
    find("cafe", false, "cafe");
    find("cafe", false, "café");
    find("cafe", true, "cafe");
    QTRY_VERIFY(session->textSelectionValid());
    const auto ticket = session->findMatchTicket();
    QVERIFY(ticket > 0);
    QVERIFY(!session->replaceCurrentLiteral("cafe", "tea", true, epoch, ticket,
                                            session->textContextGeneration()));
    QVERIFY(!session->dirty() && !session->literalReplacePending());

    if (readOnly) {
      QVERIFY(!session->replaceCurrentLiteral("cafe", "tea", true, epoch, ticket,
                                              session->textContextGeneration(), false, true));
      QVERIFY(!session->replaceAllLiteral("cafe", "tea", true, epoch,
                                          session->textContextGeneration(), false, false, {}, true));
      QCOMPARE(session->surroundingText(), original);
      QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
      session->close(true);
      return;
    }

    QTRY_VERIFY(session->literalReplaceAvailable());
    QVERIFY(session->replaceCurrentLiteral("cafe", "tea", true, epoch, ticket,
                                           session->textContextGeneration(), false, true));
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(), 1, 15000);
    QVERIFY2(replaced.last()[2].toBool(), qPrintable(replaced.last()[6].toString()));
    QVERIFY(!replaced.last()[3].toBool());
    QTRY_COMPARE(session->surroundingText(), QString("tea café Cafe Café"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);

    QTRY_VERIFY(session->literalReplaceAllAvailable());
    QVERIFY(session->replaceAllLiteral("cafe", "tea", false, epoch,
                                       session->textContextGeneration(), false, false, {}, true));
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(), 1, 15000);
    QVERIFY2(replacedAll.last()[1].toBool(), qPrintable(replacedAll.last()[2].toString()));
    const auto expected = QStringLiteral("tea café tea Café");
    QTRY_COMPARE(session->surroundingText(), expected);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_literal_replace.py"), owned, expected});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QCOMPARE(session->surroundingText(), expected);
    QVERIFY(!session->dirty());
  }
  void literalFindNativeGuards() {
    auto config=lm::RuntimeConfig::discover();config.profile=harness.workPath()+"/find-native-profile";
    lm::LibreOfficeEngine native(config,std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native,&lm::LibreOfficeEngine::opened),results(&native,&lm::LibreOfficeEngine::literalSearchResult),
      allResults(&native,&lm::LibreOfficeEngine::literalFindAllResult),
      unchanged(&native,&lm::LibreOfficeEngine::editUnchanged),shutdown(&native,&lm::LibreOfficeEngine::shutdownComplete);
    native.open(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("search validation.odt"),77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(),1,20000);
    native.findLiteral("alpha",false,false,76,10);QTRY_COMPARE(results.size(),1);QVERIFY(!results.last()[5].toString().isEmpty());
    native.findLiteral(QString(1025,'x'),false,false,77,11);QTRY_COMPARE(results.size(),2);QVERIFY(!results.last()[5].toString().isEmpty());
    native.command(".uno:ExecuteSearch",R"({"SearchItem.Command":{"type":"short","value":3}})",995);
    QTRY_COMPARE(unchanged.size(),1);QCOMPARE(unchanged.last()[1].toULongLong(),quint64(995));
    native.findLiteral("alpha",false,false,77,12);QTRY_COMPARE_WITH_TIMEOUT(results.size(),3,10000);
    QCOMPARE(results.last()[1].toULongLong(),quint64(12));QVERIFY(results.last()[2].toBool() && results.last()[5].toString().isEmpty());
    native.findAllLiteral("alpha",false,76,20);QTRY_COMPARE(allResults.size(),1);QVERIFY(!allResults.last()[4].toString().isEmpty());
    native.findAllLiteral(QString(1025,'x'),false,77,21);QTRY_COMPARE(allResults.size(),2);QVERIFY(!allResults.last()[4].toString().isEmpty());
    native.findAllLiteral("alpha", false, 77, 22, false,
                          lm::LiteralSearchRange{"Alpha", 5, 0, QRectF(1, 1, 1, 1)});
    QTRY_COMPARE(allResults.size(), 3);
    QCOMPARE(allResults.last()[1].toULongLong(), quint64(22));
    QCOMPARE(allResults.last()[2].toInt(), 0);
    QVERIFY(!allResults.last()[4].toString().isEmpty());
    QVERIFY(allResults.last()[5].toBool());
    native.findAllLiteral("alpha", false, 77, 23);
    QTRY_COMPARE_WITH_TIMEOUT(allResults.size(), 4, 10000);
    QCOMPARE(allResults.last()[1].toULongLong(), quint64(23));
    QCOMPARE(allResults.last()[2].toInt(), 3);
    QVERIFY(!allResults.last()[3].toRectF().isEmpty() && allResults.last()[4].toString().isEmpty());
    QVERIFY(!allResults.last()[5].toBool());
    native.shutdown();QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(),1,5000);QVERIFY(shutdown.last()[0].toBool());
  }
  void physicalPageNavigationSelectedGuards() {
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));QTRY_VERIFY(session->findAvailable());
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("Architecture validation",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(session->anchorPosition()!=session->cursorPosition());
    const auto epoch=session->documentEpoch();const auto text=session->surroundingText();
    const auto caret=session->caret();const int cursor=session->cursorPosition(), anchor=session->anchorPosition();
    QSignalSpy result(lm::test::SessionTestAccess::engine(*session),&lm::LibreOfficeEngine::pageNavigationResult);
    // Marshal onto the real engine thread. These bypass only the GUI API to
    // exercise the native context fence with actual selection state.
    for(int expected : {-1,cursor}) {
      const int n=result.size();
      QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session),[this,text,cursor,caret,epoch,expected] {
        lm::test::SessionTestAccess::engine(*session)->goToPage(8,text,cursor,caret,epoch,1000+expected,expected);
      });
      QTRY_COMPARE_WITH_TIMEOUT(result.size(),n+1,10000);QVERIFY(!result.last()[6].toString().isEmpty());
      QCOMPARE(session->anchorPosition(),anchor);QVERIFY(!session->dirty());
    }
    QSignalSpy finish(session,&lm::DocumentSession::pageNavigationFinished);
    QVERIFY(session->goToPage(8,epoch));QTRY_COMPARE_WITH_TIMEOUT(finish.size(),1,12000);
    QVERIFY(finish.last()[4].toString().isEmpty());QVERIFY(!session->dirty());
  }
  void physicalPageGeometryBounds() {
    const QByteArray raw="284,284,12240,15840;284,16408,12240,15840";
    QCOMPARE(lm::physicalPageRectangle(raw,2,2),QRectF(284,16408,12240,15840));
    for (int page:{-1,0,3,65536})QVERIFY(lm::physicalPageRectangle(raw,page,2).isEmpty());
    for (auto bad:{QByteArray("0,0,NaN,4;0,0,4,4"),QByteArray("0,0,-1,4;0,0,4,4"),QByteArray(1024*1024+1,'x')})
      QVERIFY(lm::physicalPageRectangle(bad,1,2).isEmpty());
    QVERIFY(lm::physicalPageRectangle(raw,1,1).isEmpty());
    const auto caret=lm::pageRectangle("1418,17542,0,276",true);
    QVERIFY(lm::caretInsidePage(caret,lm::physicalPageRectangle(raw,2,2)));
    QVERIFY(!lm::caretInsidePage(caret,lm::physicalPageRectangle(raw,1,2)));
    QCOMPARE(lm::physicalPageForCaret(raw,2,caret),2);
    QCOMPARE(lm::physicalPageForCaret(raw,2,QRectF(0,0,0,4)),0);

    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/page-extent-state-profile";
    lm::DocumentSession owned(config);
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 9;
    lm::test::SessionTestAccess::size(owned) = QSize(12808, 129276);
    emit lm::test::SessionTestAccess::engine(owned)->physicalPageCountChanged(
        8, 2, 1, QRectF(284, 284, 12240, 15840));
    QVERIFY(owned.currentPhysicalPageExtent().isEmpty());
    emit lm::test::SessionTestAccess::engine(owned)->physicalPageCountChanged(
        9, 2, 1, QRectF(284, 284, 12240, 15840));
    QCOMPARE(owned.currentPhysicalPage(), 1);
    QCOMPARE(owned.currentPhysicalPageExtent(),
             QRectF(284, 284, 12240, 15840));
    emit lm::test::SessionTestAccess::engine(owned)->physicalPageCountChanged(
        9, 2, 1, QRectF(284, 284, -1, 15840));
    QVERIFY(owned.currentPhysicalPageExtent().isEmpty());

    lm::test::SessionTestAccess::pageTicket(owned) = 44;
    lm::test::SessionTestAccess::requestedPage(owned) = 2;
    emit lm::test::SessionTestAccess::engine(owned)->pageNavigationResult(
        9, 44, 2, 2, QRectF(1418, 17000, 0, 276),
        QRectF(284, 16408, 12240, 15840), {});
    QCOMPARE(owned.currentPhysicalPage(), 2);
    QCOMPARE(owned.currentPhysicalPageExtent(),
             QRectF(284, 16408, 12240, 15840));
  }
  void visiblePageGeometryParserAndGenerationGuards() {
    const QRect visible(1000, 17000, 4000, 6000);
    const QByteArray raw = R"({"schema":2,"status":"ready","viewId":7,"pageCount":2,"pageStatus":"Page 2 of 2","visible":{"x":1000,"y":17000,"width":4000,"height":6000},"pages":[{"number":2,"bounds":{"x":284,"y":16408,"width":12240,"height":15840},"printBounds":{"x":1418,"y":17542,"width":9972,"height":13572},"intersection":{"x":1000,"y":17000,"width":4000,"height":6000}}]})";
    QString error;
    auto parsed = lm::parseKitVisiblePageGeometry(
        raw, 7, visible, QSize(12808, 32248), &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(parsed->pageCount, 2);
    QCOMPARE(parsed->pageStatus, QStringLiteral("Page 2 of 2"));
    QCOMPARE(parsed->pages.size(), 1);
    QCOMPARE(parsed->pages.first().number, 2);
    QCOMPARE(parsed->pages.first().printBounds,
             QRectF(1418, 17542, 9972, 13572));
    const QRect centeredVisible(-1000, 0, 5000, 6000);
    const QByteArray centeredRaw = R"({"schema":2,"status":"ready","viewId":7,"pageCount":2,"pageStatus":"Page 1 of 2","visible":{"x":-1000,"y":0,"width":5000,"height":6000},"pages":[{"number":1,"bounds":{"x":284,"y":284,"width":3000,"height":5000},"printBounds":{"x":500,"y":500,"width":2500,"height":4000},"intersection":{"x":284,"y":284,"width":3000,"height":5000}}]})";
    parsed = lm::parseKitVisiblePageGeometry(
        centeredRaw, 7, centeredVisible, QSize(12808, 32248), &error);
    QVERIFY2(parsed.has_value(), qPrintable(error));
    QCOMPARE(parsed->visible, QRectF(centeredVisible));
    QCOMPARE(parsed->pages.first().number, 1);
    QVERIFY(!lm::parseKitVisiblePageGeometry(
        raw, 8, visible, QSize(12808, 32248), &error));
    QVERIFY(!lm::parseKitVisiblePageGeometry(
        raw, 7, visible.translated(0, 1), QSize(12808, 32248), &error));
    auto malformed = QJsonDocument::fromJson(raw).object();
    auto pages = malformed.value("pages").toArray();
    auto page = pages.first().toObject();
    auto overlap = page.value("intersection").toObject();
    overlap.insert("height", 5999);
    page.insert("intersection", overlap);
    pages[0] = page;
    malformed.insert("pages", pages);
    QVERIFY(!lm::parseKitVisiblePageGeometry(
        QJsonDocument(malformed).toJson(QJsonDocument::Compact), 7, visible,
        QSize(12808, 32248), &error));
    malformed = QJsonDocument::fromJson(raw).object();
    pages = malformed.value("pages").toArray();
    page = pages.first().toObject();
    auto printing = page.value("printBounds").toObject();
    printing.insert("height", 16000);
    page.insert("printBounds", printing);
    pages[0] = page;
    malformed.insert("pages", pages);
    QVERIFY(!lm::parseKitVisiblePageGeometry(
        QJsonDocument(malformed).toJson(QJsonDocument::Compact), 7, visible,
        QSize(12808, 32248), &error));
    QVERIFY(!lm::parseKitVisiblePageGeometry(
        QByteArray(262145, 'x'), 7, visible, QSize(12808, 32248), &error));

    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/visible-page-generation-profile";
    lm::DocumentSession owned(config);
    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 9;
    lm::test::SessionTestAccess::size(owned) = QSize(12808, 32248);
    emit lm::test::SessionTestAccess::engine(owned)->physicalPageCountChanged(
        9, 2, 1, QRectF(284, 284, 12240, 15840));
    lm::test::SessionTestAccess::viewportGeneration(owned) = 12;
    lm::test::SessionTestAccess::requestedVisibleArea(owned) = visible;
    const QVariantList payload{QVariantMap{
        {"number", 2}, {"bounds", QRectF(284, 16408, 12240, 15840)},
        {"printBounds", QRectF(1418, 17542, 9972, 13572)},
        {"intersection", QRectF(visible)}}};
    emit lm::test::SessionTestAccess::engine(owned)->visiblePageGeometry(
        8, 12, 7, 2, QStringLiteral("Page 2 of 2"), QRectF(visible), payload,
        {});
    emit lm::test::SessionTestAccess::engine(owned)->visiblePageGeometry(
        9, 11, 7, 2, QStringLiteral("Page 2 of 2"), QRectF(visible), payload,
        {});
    QCOMPARE(owned.currentPhysicalPage(), 1);
    emit lm::test::SessionTestAccess::engine(owned)->visiblePageGeometry(
        9, 12, 7, 2, QStringLiteral("Page 2 of 2"), QRectF(visible), payload,
        {});
    QCOMPARE(owned.currentPhysicalPage(), 2);
    QVERIFY(lm::test::SessionTestAccess::visiblePageGeometryKnown(owned));
    const QVariantList invalid{QVariantMap{
        {"number", 2}, {"bounds", QRectF(284, 16408, 12240, 15840)},
        {"printBounds", QRectF(1418, 17542, 9972, 13572)},
        {"intersection", QRectF(1000, 17000, 4000, 5999)}}};
    emit lm::test::SessionTestAccess::engine(owned)->visiblePageGeometry(
        9, 12, 7, 2, QStringLiteral("Page 2 of 2"), QRectF(visible), invalid,
        {});
    QVERIFY(!lm::test::SessionTestAccess::visiblePageGeometryKnown(owned));
    QCOMPARE(owned.currentPhysicalPage(), 1);
    QVERIFY(!lm::test::SessionTestAccess::visiblePageGeometryError(owned)
                 .isEmpty());
  }
  void literalDiacriticCompatibilityGuard() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir().filePath("search validation.odt"));
    barrier();
    const auto epoch = session->documentEpoch();
    QVERIFY(session->diacriticSearchSupported());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(epoch, true, true, true, false, true, true, true);
    QTRY_VERIFY(!session->diacriticSearchSupported());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(epoch - 1, true, true, true, true, true, true, true);
    QVERIFY(!session->findLiteral("alpha", false, false, epoch, false, true));
    QVERIFY(!session->findAllLiteral("alpha", false, epoch, false, false, 0, {}, true));
    QVERIFY(!session->replaceAllLiteral("alpha", "tea", false, epoch,
                                        session->textContextGeneration(), false, false, {}, true));
    QVERIFY(!session->findPending() && !session->literalReplacePending() && !session->dirty());
    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("alpha", false, false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QCOMPARE(found.last()[3].toString(), QString("Alpha"));
    QVERIFY(found.last()[5].toString().isEmpty() && !session->dirty());
  }
  void regularExpressionCompatibilityGuard() {
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir().filePath("search validation.odt"));
    barrier();
    const auto epoch = session->documentEpoch();
    QVERIFY(session->regularExpressionSearchSupported());
    QVERIFY(session->regularExpressionReplaceSupported());
    QVERIFY(session->scopedRegularExpressionSupported());
    // A mixed installation's older helper sends no regex capability. Its
    // literal search path must remain usable and never misinterpret a pattern.
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(epoch, true, true, true, true, false, false, false);
    QTRY_VERIFY(!session->regularExpressionSearchSupported() &&
                !session->regularExpressionReplaceSupported() &&
                !session->scopedRegularExpressionSupported());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(epoch - 1, true, true, true, true, true, true, true);
    QVERIFY(!session->findRegularExpression("alpha", false, false, epoch));
    QVERIFY(!session->findAllRegularExpression("alpha", false, epoch));
    QVERIFY(!session->replaceCurrentRegularExpression(
        "Alpha", "BETA", true, epoch, session->findMatchTicket(),
        session->textContextGeneration()));
    QVERIFY(!session->replaceAllRegularExpression(
        "Alpha", "BETA", true, epoch, session->textContextGeneration()));
    QVERIFY(!session->findPending() && !session->literalReplacePending() && !session->dirty());
    QSignalSpy result(session, &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("alpha", false, false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(result.size(), 1, 10000);
    QCOMPARE(result.last()[3].toString(), QString("Alpha"));
    QVERIFY(result.last()[5].toString().isEmpty() && !session->dirty());

    // A mixed helper from the earlier Find-only milestone reports regex Find
    // without regex Replace. Keep regex Find working while rejecting Replace.
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, false, false);
    QTRY_VERIFY(session->regularExpressionSearchSupported() &&
                !session->regularExpressionReplaceSupported() &&
                !session->scopedRegularExpressionSupported());
    QVERIFY(session->findRegularExpression("alpha", false, false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(result.size(), 2, 10000);
    QCOMPARE(result.last()[3].toString(), QString("alpha"));
    QVERIFY(result.last()[2].toBool() && session->findMatchTicket() > 0);
    QVERIFY(!session->replaceCurrentRegularExpression(
        "alpha", "BETA", false, epoch, session->findMatchTicket(),
        session->textContextGeneration()));
    QVERIFY(!session->replaceAllRegularExpression(
        "alpha", "BETA", false, epoch, session->textContextGeneration()));
    QVERIFY(!session->replaceCurrentLiteral(
        "alpha", "BETA", false, epoch, session->findMatchTicket(),
        session->textContextGeneration()));
    QVERIFY(!session->literalReplacePending() && !session->dirty());

    // A mixed helper from the unscoped regex Replace milestone reports all
    // existing regex/scoped flags except scopedRegularExpressionSupported.
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, true);
    QTRY_VERIFY(session->scopedRegularExpressionSupported());
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x1000);
    barrier();
    QTRY_VERIFY(session->literalScopedFindAllAvailable() &&
                session->literalScopedReplaceAvailable());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, false);
    QTRY_VERIFY(!session->scopedRegularExpressionSupported());
    QVERIFY(session->regularExpressionSearchSupported() &&
            session->regularExpressionReplaceSupported() &&
            session->literalScopedFindAllAvailable() &&
            session->literalScopedReplaceAvailable());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch - 1, true, true, true, true, true, true, true);
    QVERIFY(!session->scopedRegularExpressionSupported());
    const auto scopeGen = session->textContextGeneration();
    const auto scopeCaret = session->caret();
    QVERIFY(!session->findAllRegularExpression(
        "alpha", false, epoch, false, true, scopeGen, scopeCaret));
    QVERIFY(!session->replaceAllRegularExpression(
        "alpha", "BETA", false, epoch, scopeGen, false, true, scopeCaret));
    QVERIFY(!session->findPending() && !session->literalReplacePending() &&
            !session->dirty());
    QSignalSpy findAllSpy(session, &lm::DocumentSession::findAllFinished);
    QVERIFY(session->findAllRegularExpression("alpha", false, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(findAllSpy.size(), 1, 10000);
    QVERIFY(findAllSpy.last()[2].toInt() >= 1 && !session->dirty());
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x1000);
    barrier();
    QTRY_VERIFY(session->literalScopedFindAllAvailable());
    QVERIFY(session->findAllLiteral("alpha", false, epoch, false, true,
                                    session->textContextGeneration(),
                                    session->caret()));
    QTRY_COMPARE_WITH_TIMEOUT(findAllSpy.size(), 2, 10000);
    QVERIFY(findAllSpy.last()[2].toInt() >= 1 && !session->dirty());
    emit lm::test::SessionTestAccess::engine(*session)->literalSearchCapabilities(
        epoch, true, true, true, true, true, true, true);
    QTRY_VERIFY(session->scopedRegularExpressionSupported());
  }
  void writerViewLayoutWorkflow() {
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY_WITH_TIMEOUT(session->viewLayoutKnown(), 10000);
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("automatic"));
    QVERIFY(session->viewLayoutAvailable());
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto automaticSize = session->documentSize();
    QVERIFY(automaticSize.width() > 0 && automaticSize.height() > 0);
    lm::test::SessionTestAccess::findTicket(*session) = 99;
    QVERIFY(!session->viewLayoutAvailable());
    QVERIFY(!session->setViewLayoutMode(QStringLiteral("book"), epoch));
    lm::test::SessionTestAccess::findTicket(*session) = 0;
    QVERIFY(session->viewLayoutAvailable());

    QVERIFY(!session->setViewLayoutMode(QStringLiteral("book"), epoch - 1));
    QVERIFY(session->viewLayoutError().contains(QStringLiteral("current")));
    QVERIFY(!session->setViewLayoutMode(QStringLiteral("multiple"), epoch));
    QVERIFY(session->viewLayoutError().contains(QStringLiteral("unavailable")));

    QSignalSpy finished(session,
                        &lm::DocumentSession::viewLayoutFinished);
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"), epoch));
    QVERIFY(session->viewLayoutPending());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QVERIFY(finished.last().at(4).toString().isEmpty());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("book"));
    QVERIFY(session->documentSize().width() > automaticSize.width());
    QVERIFY(session->documentSize().height() < automaticSize.height());
    QVERIFY(!session->dirty() && session->viewLayoutAvailable());

    QVERIFY(session->setViewLayoutMode(QStringLiteral("single"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("single"));
    QCOMPARE(session->documentSize(), automaticSize);
    QVERIFY(!session->dirty());

    QVERIFY(session->setViewLayoutMode(QStringLiteral("automatic"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("automatic"));
    QCOMPARE(session->documentSize(), automaticSize);
    QVERIFY(!session->dirty());

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(session->viewLayoutAvailable());
    QSignalSpy readonlyFinished(session,
                                &lm::DocumentSession::viewLayoutFinished);
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"),
                                       session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(readonlyFinished.size(), 1, 15000);
    QVERIFY(readonlyFinished.last().at(3).toBool());
    QCOMPARE(session->viewLayoutMode(), QStringLiteral("book"));
    QVERIFY(!session->dirty());
  }
  void writerSelectionModeWorkflow() {
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown(), 10000);
    QCOMPARE(session->selectionMode(), 0);
    QVERIFY(session->selectionModeAvailable());
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto undoBefore = session->undoHistory();
    const auto redoBefore = session->redoHistory();

    QVERIFY(!session->setSelectionMode(3, epoch - 1));
    QVERIFY(session->selectionModeError().contains(QStringLiteral("current")));
    QVERIFY(!session->setSelectionMode(-1, epoch));
    QVERIFY(session->selectionModeError().contains(QStringLiteral("unavailable")));

    QSignalSpy finished(session,
                        &lm::DocumentSession::selectionModeFinished);
    QVERIFY(session->setSelectionMode(3, epoch));
    QVERIFY(session->selectionModePending());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY(finished.last().at(3).toBool());
    QVERIFY(finished.last().at(4).toString().isEmpty());
    QCOMPARE(session->selectionMode(), 3);
    QVERIFY(!session->dirty());
    QCOMPARE(session->undoHistory(), undoBefore);
    QCOMPARE(session->redoHistory(), redoBefore);

    QSignalSpy viewLayoutFinished(session,
                                  &lm::DocumentSession::viewLayoutFinished);
    QVERIFY(session->setViewLayoutMode(QStringLiteral("book"), epoch));
    QTRY_COMPARE_WITH_TIMEOUT(viewLayoutFinished.size(), 1, 15000);
    QVERIFY(viewLayoutFinished.last().at(3).toBool());
    QTRY_VERIFY(session->selectionModeKnown() &&
                session->selectionModeAvailable());
    QCOMPARE(session->selectionMode(), 3);
    QVERIFY(!session->dirty());
    QCOMPARE(session->undoHistory(), undoBefore);
    QCOMPARE(session->redoHistory(), redoBefore);

    for (const int mode : {1, 2, 0}) {
      const int expectedFinished = finished.size() + 1;
      QVERIFY(session->setSelectionMode(mode, epoch));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), expectedFinished, 15000);
      QVERIFY(finished.last().at(3).toBool());
      QCOMPARE(session->selectionMode(), mode);
      QVERIFY(!session->dirty());
      QCOMPARE(session->undoHistory(), undoBefore);
      QCOMPARE(session->redoHistory(), redoBefore);
    }

    const auto reopenUrl = session->documentUrl();
    session->open(reopenUrl, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown(), 10000);
    QCOMPARE(session->selectionMode(), 0);
    QVERIFY(!session->dirty());

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(session->selectionModeAvailable());
    QSignalSpy readonlyFinished(session,
                                &lm::DocumentSession::selectionModeFinished);
    QVERIFY(session->setSelectionMode(2, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(readonlyFinished.size(), 1, 15000);
    QVERIFY(readonlyFinished.last().at(3).toBool());
    QCOMPARE(session->selectionMode(), 2);
    QVERIFY(!session->dirty());
  }
};
QTEST_MAIN(WriterSearchNavigationContractTests)
#include "WriterSearchNavigationContractTests.moc"
