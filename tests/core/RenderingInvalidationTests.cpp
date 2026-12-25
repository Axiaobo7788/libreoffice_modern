#define LOK_USE_UNSTABLE_API
#include "document/DocumentSession.h"
#include "engine/EngineProtocol.h"
#include "engine/TileInvalidation.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QBuffer>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#include <cmath>
#ifdef Q_OS_UNIX
#include <signal.h>
#include <unistd.h>
#endif

class BlockedWire : public QBuffer {
public:
  qint64 bytesToWrite() const override {
    return lm::EngineChannel::MaximumQueuedBytes;
  }
};

class RenderingInvalidationTests : public QObject {
  Q_OBJECT
  lm::test::WorkerSessionHarness harness;
  lm::DocumentSession *session = nullptr;
  QString document;
  int documentNumber = 0;

  void resetSession() {
    harness.reset();
    session = nullptr;
  }
  void createEmptySession(const QString &caseTag = {}) {
    QString err;
    QVERIFY2(harness.createEmptySession(caseTag, &err), qPrintable(err));
    session = harness.session();
  }
  void ensureSession() {
    if (!harness.session())
      createEmptySession();
  }
  void barrier() {
    QString err;
    QVERIFY2(harness.barrier(10000, &err), qPrintable(err));
  }
  void openInSession(const QString &path) {
    ensureSession();
    const auto copy =
        harness.workPath() + QStringLiteral("/document-%1.odt").arg(++documentNumber);
    QFile::remove(copy);
    QVERIFY2(QFile::copy(path, copy), qPrintable(path));
    document = copy;
    session->open(QUrl::fromLocalFile(copy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
  QString evidenceDir;
  static double rss(qint64 pid) {
    QFile f(QString("/proc/%1/status").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
      return -1;
    for (const auto &line : f.readAll().split('\n'))
      if (line.startsWith("VmRSS:"))
        return line.simplified().split(' ').value(1).toDouble() / 1024;
    return -1;
  }
  static qint64 cpuTicks(qint64 pid) {
    QFile f(QString("/proc/%1/stat").arg(pid));
    if (!f.open(QIODevice::ReadOnly))
      return -1;
    const auto data = f.readAll();
    const auto fields = data.mid(data.lastIndexOf(')') + 2).split(' ');
    return fields.value(11).toLongLong() + fields.value(12).toLongLong();
  }
private slots:
  void initTestCase() {
    QVERIFY(harness.isValid());
    QString err;
    evidenceDir = lm::test::resolveSuiteEvidenceDir(
        QStringLiteral("LM_RENDER_EVIDENCE"), QStringLiteral("render"),
        harness.workPath(), &err);
    QVERIFY2(!evidenceDir.isEmpty(), qPrintable(err));
  }
  void cleanup() { resetSession(); }
  void oversizedFrameRejected() {
    QBuffer wire;
    QVERIFY(wire.open(QIODevice::ReadWrite));
    lm::EngineChannel channel(&wire);
    QSignalSpy errors(&channel, &lm::EngineChannel::protocolError);
    channel.send(lm::Message::Tiles,
                 {{"bytes", QByteArray(65 * 1024 * 1024, 'x')}});
    qInfo() << "oversized send bytes" << wire.size() << "errors"
            << errors.count();
    QVERIFY(!errors.isEmpty());
    QCOMPARE(wire.size(), 0);
  }
  void newestProtocolMessageRoundTrips() {
    QBuffer wire;
    QVERIFY(wire.open(QIODevice::ReadWrite));
    lm::EngineChannel channel(&wire);
    QSignalSpy received(&channel, &lm::EngineChannel::received);
    QSignalSpy errors(&channel, &lm::EngineChannel::protocolError);
    const QVariantMap payload{{"epoch", qulonglong(7)},
                              {"ticket", qulonglong(11)},
                              {"mode", 3},
                              {"error", QString()}};
    QVERIFY(channel.send(lm::Message::SelectionModeResult, payload));
    QVERIFY(wire.seek(0));
    QVERIFY(QMetaObject::invokeMethod(&wire, "readyRead", Qt::DirectConnection));
    QCOMPARE(errors.size(), 0);
    QCOMPARE(received.size(), 1);
    QCOMPARE(received.first()[0].value<lm::Message>(),
             lm::Message::SelectionModeResult);
    QCOMPARE(received.first()[1].toMap(), payload);
  }
  void messageAfterProtocolRangeIsRejected() {
    QBuffer wire;
    QVERIFY(wire.open(QIODevice::ReadWrite));
    lm::EngineChannel channel(&wire);
    QSignalSpy received(&channel, &lm::EngineChannel::received);
    QSignalSpy errors(&channel, &lm::EngineChannel::protocolError);
    const auto invalid = lm::Message::ProtocolMessageCount;
    QVERIFY(channel.send(invalid));
    QVERIFY(wire.seek(0));
    QVERIFY(QMetaObject::invokeMethod(&wire, "readyRead", Qt::DirectConnection));
    QCOMPARE(received.size(), 0);
    QCOMPARE(errors.size(), 1);
    QCOMPARE(errors.first()[0].toString(), QStringLiteral("Invalid engine protocol"));
  }
  void viewportMatrix() {
    QJsonArray metrics;
    for (const QSize viewport :
         {QSize(1280, 800), QSize(2560, 1440), QSize(3840, 2160)})
      for (double dpr : {1., 1.25, 2., 2.5})
        for (double zoom : {.5, 1., 3.}) {
          const int logical = qMin(256, int(512 / dpr));
          const int pixels = qRound(logical * dpr);
          const int columns =
              int(std::ceil(double(viewport.width()) / logical)) + 1;
          const int rows =
              int(std::ceil(double(viewport.height()) / logical)) + 1;
          const int twips = qRound(logical * 15 / zoom);
          const auto tileBytes = lm::tileBytes(QSize(pixels, pixels));
          const auto total = tileBytes * columns * rows;
          QVERIFY(total <= lm::VisibleTileBytes);
          QBuffer wire;
          QVERIFY(wire.open(QIODevice::ReadWrite));
          lm::EngineChannel channel(&wire);
          const int perBatch = int(lm::TileBatchBytes / tileBytes);
          QVariantList tiles;
          for (int i = 0; i < perBatch; ++i)
            tiles.append(
                QVariantMap{{"key", QString("matrix/%1/%2").arg(i).arg(twips)},
                            {"size", QSize(pixels, pixels)},
                            {"bytes", QByteArray(tileBytes, '\0')}});
          QVERIFY(channel.send(lm::Message::Tiles, {{"tiles", tiles}}));
          QVERIFY(channel.maximumSentFrame() <
                  lm::EngineChannel::MaximumFrameBytes);
          metrics.append(QJsonObject{
              {"width", viewport.width()},
              {"height", viewport.height()},
              {"simulatedDpr", dpr},
              {"zoom", zoom},
              {"tiles", columns * rows},
              {"visibleBytes", total},
              {"maximumFrame", channel.maximumSentFrame()},
              {"batches", int(std::ceil(double(columns * rows) / perBatch))}});
        }
    QFile output(
        evidenceDir +
        "/viewport-matrix.json");
    QVERIFY(output.open(QIODevice::WriteOnly));
    output.write(QJsonDocument(metrics).toJson());
  }
  void nativeWriterTilesPreserveWorkspaceAlpha() {
    openInSession(lm::test::testDocumentPath());
    const QList<lm::TileRequest> tiles{
        {"paper-dpr1", QRect(0, 0, 3840, 3840), QSize(256, 256)},
        {"paper-dpr2", QRect(0, 0, 3840, 3840), QSize(512, 512)}};
    session->setVisibleTiles(tiles);
    for (const auto &request : tiles) {
      QTRY_VERIFY_WITH_TIMEOUT(!session->tile(request.key).isNull(), 10000);
      const auto image = session->tile(request.key);
      QCOMPARE(image.size(), request.pixels);
      QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
      const int interior = image.width() / 4;
      QCOMPARE(image.pixelColor(interior, interior), QColor(Qt::white));
    }
  }
  void visibleCacheConverges() {
    openInSession(lm::test::testDocumentPath());
    QList<lm::TileRequest> visible;
    // Deterministic simulated high-DPR viewport, actual Core pixels. 56 MiB
    // fits the old transport but exceeds its fixed 48 MiB cache.
    for (int i = 0; i < 56; ++i)
      visible.append({QString("cache-%1").arg(i), QRect(0, i * 200, 3840, 3840),
                      QSize(512, 512)});
    session->setVisibleTiles(visible);
    QTRY_VERIFY_WITH_TIMEOUT(
        [&] {
          for (const auto &t : visible)
            if (session->tile(t.key).isNull())
              return false;
          return true;
        }(),
        15000);
    const auto paints = session->paintRequests();
    for (int i = 0; i < 100; ++i)
      session->setVisibleTiles(visible);
    QTest::qWait(250);
    QCOMPARE(session->paintRequests(), paints);
    QCOMPARE(session->pendingTileCount(), 0);
    int missing = 0;
    for (const auto &tile : visible)
      missing += session->tile(tile.key).isNull();
    qInfo() << "visible" << visible.size() << "missing" << missing
            << "cache KiB" << session->cacheKiB();
    QCOMPARE(missing, 0);
    qInfo() << "paint batches" << session->paintRequests() << "painted tiles"
            << session->paintedTiles() << "hits" << session->cacheHits()
            << "misses" << session->cacheMisses() << "GUI/helper RSS MiB"
            << rss(QCoreApplication::applicationPid())
            << rss(session->engineProcessId());
  }
  void largeViewportAndCancellation() {
    openInSession(lm::test::testDocumentPath());
    QList<lm::TileRequest> last;
    for (int generation = 0; generation < 100; ++generation) {
      QList<lm::TileRequest> visible;
      for (int i = 0; i < 100; ++i)
        visible.append({QString("rapid-%1-%2").arg(generation).arg(i),
                        QRect(i % 10 * 1000, generation * 400 + i / 10 * 1000,
                              generation % 2 ? 2000 : 3840, 3840),
                        QSize(512, 512)});
      session->setVisibleTiles(visible);
      last = visible;
    }
    QElapsedTimer clock;
    clock.start();
    QTRY_VERIFY_WITH_TIMEOUT(
        [&] {
          for (const auto &t : last)
            if (session->tile(t.key).isNull())
              return false;
          return true;
        }(),
        20000);
    QCOMPARE(session->pendingTileCount(), 0);
    const auto paints = session->paintRequests();
    const auto stableMs = clock.elapsed();
    const auto gui = QCoreApplication::applicationPid(),
               helper = session->engineProcessId();
    const auto guiTicks = cpuTicks(gui), helperTicks = cpuTicks(helper);
    QJsonArray samples;
    for (int i = 0; i < 100; ++i)
      session->setVisibleTiles(last);
    for (int i = 0; i < 3; ++i) {
      QTest::qWait(200);
      samples.append(
          QJsonObject{{"guiRssMiB", rss(gui)}, {"helperRssMiB", rss(helper)}});
    }
    QCOMPARE(session->paintRequests(), paints);
    const auto hits = session->cacheHits(), misses = session->cacheMisses();
    QFile metrics(
        evidenceDir +
        "/convergence.json");
    QVERIFY(metrics.open(QIODevice::WriteOnly));
    metrics.write(
        QJsonDocument(
            QJsonObject{{"simulatedViewport", true},
                        {"nativeCorePixels", true},
                        {"visibleUniqueTiles", last.size()},
                        {"visibleBytes", 100 * 1024 * 1024},
                        {"stableMs", stableMs},
                        {"firstTileMs", session->firstTileMs()},
                        {"idleObservationMs", 600},
                        {"idlePaintRequestsPerSecond", 0},
                        {"idleDuplicateRatio", 0},
                        {"pending", session->pendingTileCount()},
                        {"cacheHitRatio", double(hits) / double(hits + misses)},
                        {"rssSamples", samples},
                        {"idleGuiCpuSeconds", double(cpuTicks(gui) - guiTicks) /
                                                  sysconf(_SC_CLK_TCK)},
                        {"idleHelperCpuSeconds",
                         double(cpuTicks(helper) - helperTicks) /
                             sysconf(_SC_CLK_TCK)}})
            .toJson());
    qInfo() << "100 MiB viewport stable ms" << clock.elapsed()
            << "paint batches" << paints << "GUI/helper RSS MiB"
            << rss(QCoreApplication::applicationPid())
            << rss(session->engineProcessId());
  }
  void malformedSingleTile() {
    openInSession(lm::test::testDocumentPath());
    session->setVisibleTiles({{"bad", QRect(0, 0, 100, 100), QSize(-1, 512)}});
    QVERIFY(session->error().contains("malformed"));
    QCOMPARE(session->pendingTileCount(), 0);
  }
  void stopCancelsFlight() {
    openInSession(lm::test::testDocumentPath());
    session->setVisibleTiles(
        {{"before-stop", QRect(0, 0, 3840, 3840), QSize(512, 512)}});
    session->stop(true);
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                              lm::DocumentSession::Stopped, 15000);
    QCOMPARE(session->pendingTileCount(), 0);
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    session->setVisibleTiles(
        {{"after-stop", QRect(0, 0, 3840, 3840), QSize(256, 256)}});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile("after-stop").isNull(), 10000);
  }
  void invalidationPayloads() {
    QCOMPARE(lm::tileDirtyRegion("10, 20, 30, 40"),
             std::optional(QRect(10, 20, 30, 40)));
    QVERIFY(lm::tileDirtyRegion("10,20,30,40,-1"));
    QVERIFY(lm::tileDirtyRegion("10,20,30,40,0"));
    QVERIFY(lm::tileDirtyRegion("10,20,30,40,0,0"));
    for (const auto &payload :
         {"EMPTY", "EMPTY,0", "10,20,30,40,3", "10,20,30,40,0,1",
          "2147483640,0,100,1", "0,0,-1,1", "nonsense"})
      QVERIFY(!lm::tileDirtyRegion(payload));
  }
  void regionalCacheEviction() {
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QList<lm::TileRequest> tiles{
        {"left", QRect(0, 0, 4000, 4000), QSize(256, 256)},
        {"right", QRect(4000, 0, 4000, 4000), QSize(256, 256)}};
    session->setVisibleTiles(tiles);
    QTRY_VERIFY(!session->tile("left").isNull() &&
                !session->tile("right").isNull());
    const auto left = session->tile("left");
    QSignalSpy invalidations(session,
                             &lm::DocumentSession::tileInvalidationObserved);
    // Deterministic callback payload injection: native Core emission itself
    // is separately observed in the real-document test, never assumed here.
    lm::test::SessionTestAccess::invalidate(*session, "4100,100,100,100,0");
    QCOMPARE(session->tile("left"), left);
    QVERIFY(session->tile("right").isNull());
    QVERIFY(invalidations.last()[1].toBool());
    QCOMPARE(invalidations.last()[2].toInt(), 1);
    session->setVisibleTiles(tiles);
    QTRY_VERIFY(!session->tile("right").isNull());
    lm::test::SessionTestAccess::invalidate(*session, "EMPTY");
    QVERIFY(session->tile("left").isNull());
    QVERIFY(session->tile("right").isNull());
    QVERIFY(!invalidations.last()[1].toBool());
    // This invalidation comes after every paint ACK. Visible demand must
    // refill itself without an extra setVisibleTiles call from a view.
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile("left").isNull() &&
                                !session->tile("right").isNull() &&
                                session->pendingTileCount() == 0,
                            10000);
  }
  void realInvalidationMatchesFreshPaint_data() {
    QTest::addColumn<QString>("fixture");
    QTest::newRow("text-line-page-reflow") << QString("多页 validation.odt");
    QTest::newRow("image-table-reflow") << QString("layout validation.odt");
  }
  void realInvalidationMatchesFreshPaint() {
    QFETCH(QString, fixture);
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath(fixture));
    QList<lm::TileRequest> visible;
    for (int y = 0; y < 12; ++y)
      for (int x = 0; x < 3; ++x)
        visible.append({QString("region-%1-%2").arg(x).arg(y),
                        QRect(x * 4000, y * 4000, 4000, 4000),
                        QSize(256, 256)});
    auto complete = [&](const QList<lm::TileRequest> &tiles) {
      for (const auto &t : tiles)
        if (session->tile(t.key).isNull())
          return false;
      return session->pendingTileCount() == 0;
    };
    session->setViewport(QRect(0, 0, 12000, 48000), QSize(256, 256),
                         QSize(4000, 4000));
    session->setVisibleTiles(visible);
    QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 10000);
    QSignalSpy invalidations(session,
                             &lm::DocumentSession::tileInvalidationObserved);
    const QStringList edits{
        "x", " text crossing the current line " + QString(600, 'w'),
        QString("page reflow\n").repeated(150)};
    for (const auto &edit : edits) {
      QList<QImage> prior;
      for (const auto &t : visible)
        prior.append(session->tile(t.key));
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, QPoint(1500, 1500), 1, 1,
                     0);
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, QPoint(1500, 1500), 1, 1, 0);
      session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
      barrier();
      QTRY_VERIFY(session->textContextValid());
      session->paste(edit);
      barrier();
      QTRY_VERIFY_WITH_TIMEOUT(
          session->dirty() && !session->dirtyStateUnknown(), 10000);
      QSignalSpy completed(session, &lm::DocumentSession::commandResult);
      session->command(".uno:SelectAll");
      QTRY_VERIFY(!completed.isEmpty());
      QSignalSpy readback(session, &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY(!readback.isEmpty());
      const auto text = readback.last().first().toString();
      qInfo() << "readback length" << text.size() << "expected" << edit.size()
              << "last text" << text.right(100);
      // Writer selection omits a terminal paragraph separator. Verify every
      // inserted character and paragraph, with that native normalization.
      QVERIFY(text.contains(edit.endsWith('\n') ? edit.chopped(1) : edit));
      QTRY_VERIFY(!invalidations.isEmpty());
      session->setVisibleTiles(visible);
      QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
      QList<QImage> actual;
      for (const auto &t : visible)
        actual.append(session->tile(t.key));
      bool changed = false;
      for (int i = 0; i < actual.size(); ++i)
        changed |= actual[i] != prior[i];
      QVERIFY(changed);
      auto fresh = visible;
      for (auto &t : fresh)
        t.key.prepend(QString::number(session->revision()) + "/oracle/");
      session->setVisibleTiles(fresh);
      QTRY_VERIFY_WITH_TIMEOUT(complete(fresh), 15000);
      for (int i = 0; i < fresh.size(); ++i)
        QCOMPARE(actual[i], session->tile(fresh[i].key));
      session->setVisibleTiles(visible);
      QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
      for (const auto &event : invalidations)
        qInfo() << "invalidation event (empty payload = conservative fallback)"
                << event;
      invalidations.clear();
    }
    // A document-wide format change after reflow, followed by a document
    // switch, must also discard all old images and preserve save guards.
    const auto revision = session->revision();
    session->command(".uno:SelectAll");
    barrier();
    session->command(".uno:Bold");
    barrier();
    QTRY_VERIFY(session->revision() > revision);
    session->setVisibleTiles(visible);
    QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
    QList<QImage> styled;
    for (const auto &t : visible)
      styled.append(session->tile(t.key));
    auto oracle = visible;
    for (auto &t : oracle)
      t.key.prepend("styled-oracle/");
    session->setVisibleTiles(oracle);
    QTRY_VERIFY_WITH_TIMEOUT(complete(oracle), 15000);
    for (int i = 0; i < oracle.size(); ++i)
      QCOMPARE(styled[i], session->tile(oracle[i].key));
    openInSession(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
             .dir()
             .filePath("blank validation.odt"));
    QVERIFY(session->tile(oracle.first().key).isNull());
    QVERIFY(!session->dirty());
  }
  void rapidEditsAndZoomMatchFreshPaint() {
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    barrier();
    QList<lm::TileRequest> visible;
    // Interleave native edits with geometry changes before either the old
    // paint ACK or the edit callbacks arrive. The final cache must contain
    // exactly the current document/zoom, not a cancelled generation.
    for (int generation = 0; generation < 4; ++generation) {
      const int twips = 4000 / (generation + 1);
      session->paste(QString("RapidZoomMarker%1 ").arg(generation));
      visible.clear();
      for (int i = 0; i < 12; ++i)
        visible.append({QString("edit-zoom-%1-%2").arg(generation).arg(i),
                        QRect(i % 3 * twips, i / 3 * twips, twips, twips),
                        QSize(512, 512)});
      session->setViewport(QRect(0, 0, twips * 3, twips * 4), QSize(512, 512),
                           QSize(twips, twips));
      session->setVisibleTiles(visible);
    }
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->command(".uno:SelectAll");
    session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    for (int generation = 0; generation < 4; ++generation)
      QVERIFY(selected.last().first().toString().contains(
          QString("RapidZoomMarker%1").arg(generation)));
    auto complete = [&](const QList<lm::TileRequest> &tiles) {
      for (const auto &tile : tiles)
        if (session->tile(tile.key).isNull())
          return false;
      return session->pendingTileCount() == 0;
    };
    QTRY_VERIFY_WITH_TIMEOUT(complete(visible), 15000);
    QList<QImage> current;
    for (const auto &tile : visible)
      current.append(session->tile(tile.key));
    auto oracle = visible;
    for (auto &tile : oracle)
      tile.key.prepend("fresh-edit-zoom/");
    session->setVisibleTiles(oracle);
    QTRY_VERIFY_WITH_TIMEOUT(complete(oracle), 15000);
    for (int i = 0; i < oracle.size(); ++i)
      QCOMPARE(current[i], session->tile(oracle[i].key));
    const auto requests = session->paintRequests();
    for (int i = 0; i < 50; ++i)
      session->setVisibleTiles(oracle);
    QTest::qWait(100);
    QCOMPARE(session->paintRequests(), requests);
    QCOMPARE(session->pendingTileCount(), 0);
  }
  void sameViewportEditDuringPaint_data() {
    QTest::addColumn<bool>("editFirst");
    QTest::newRow("paint-then-edit") << false;
    QTest::newRow("edit-then-paint") << true;
  }
  void sameViewportEditDuringPaint() {
    QFETCH(bool, editFirst);
    using Access = lm::test::SessionTestAccess;
    openInSession(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000); // Ctrl+Home
    barrier();
    const QRect area(0, 0, 7200, 4800);
    const QSize pixels(480, 320);
    const lm::TileRequest original{"same-viewport-before", area, pixels};
    const lm::TileRequest overlapping{"same-viewport-overlap", area, pixels};
    const lm::TileRequest oracle{"same-viewport-oracle", area, pixels};
    const auto settled = [&](const lm::TileRequest &tile) {
      return !session->tile(tile.key).isNull() && session->pendingTileCount() == 0;
    };
    session->setViewport(area, pixels, area.size());
    session->setVisibleTiles({original});
    QTRY_VERIFY_WITH_TIMEOUT(settled(original), 10000);
    QTRY_VERIFY(Access::visiblePageGeometryKnown(*session));
    const auto pages = Access::visiblePhysicalPages(*session);
    const auto before = session->tile(original.key);
    const auto epoch = session->documentEpoch();
    const auto beforeRevision = session->revision();
    const QString marker = "Same viewport render receipt ";

    QElapsedTimer clock;
    clock.start();
    QJsonArray events;
    const auto trace = qScopeGuard([&] {
      qInfo().noquote() << QJsonDocument(events).toJson(QJsonDocument::Compact);
    });
    const auto record = [&](const QString &name, QJsonObject event = {}) {
      event.insert("event", name);
      event.insert("sequence", events.size());
      event.insert("ns", clock.nsecsElapsed());
      event.insert("epoch", qint64(session->documentEpoch()));
      event.insert("revision", qint64(session->revision()));
      events.append(event);
    };
    QObject observer;
    connect(Access::engine(*session), &lm::LibreOfficeEngine::tiles, &observer,
            [&](quint64 replyEpoch, quint64 ticket, quint64 revision,
                const lm::TileBatch &batch, double) {
              record("helper-reply", {{"replyEpoch", qint64(replyEpoch)},
                                      {"ticket", qint64(ticket)},
                                      {"replyRevision", qint64(revision)},
                                      {"tiles", batch.size()}});
            });
    connect(session, &lm::DocumentSession::tileInvalidationObserved, &observer,
            [&](const QByteArray &payload, bool regional, int evicted) {
              record("invalidation", {{"global", !regional},
                                      {"payload", QString::fromUtf8(payload)},
                                      {"evicted", evicted}});
            });
    bool sawEditContext = false;
    bool publishedOldPixelsAfterEdit = false;
    connect(session, &lm::DocumentSession::tilesChanged, &observer, [&] {
      const auto offered = session->tile(overlapping.key);
      if (!offered.isNull()) {
        const bool matchesBefore = offered == before;
        publishedOldPixelsAfterEdit |= sawEditContext && matchesBefore;
        record("visible-cache-published", {{"matchesBefore", matchesBefore}});
      }
    });
    connect(session, &lm::DocumentSession::textContextChanged, &observer, [&] {
      if (sawEditContext || !session->surroundingText().startsWith(marker))
        return;
      sawEditContext = true;
      record("edited-paragraph-observed");
    });

    const auto queueEdit = [&] {
      record("edit-queued");
      session->paste(marker);
    };
    if (editFirst)
      queueEdit();
    session->setVisibleTiles({overlapping});
    QCOMPARE(session->pendingTileCount(), 1);
    record("paint-queued");
    if (!editFirst)
      queueEdit();
    barrier();
    QTRY_VERIFY(sawEditContext);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->revision() > beforeRevision, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(settled(overlapping), 10000);
    const auto presented = session->tile(overlapping.key);
    record("overlap-settled");
    session->setViewport(area, pixels, area.size());
    const auto viewport = Access::viewportGeneration(*session);
    session->setVisibleTiles({oracle});
    QTRY_VERIFY_WITH_TIMEOUT(settled(oracle), 10000);
    QTRY_COMPARE(Access::visiblePageGeometryGeneration(*session), viewport);
    record("oracle-settled");
    QVERIFY(Access::visiblePageGeometryKnown(*session));
    QCOMPARE(Access::visiblePhysicalPages(*session), pages);
    QCOMPARE(session->documentEpoch(), epoch);
    QVERIFY(session->tile(oracle.key) != before);
    QVERIFY(!publishedOldPixelsAfterEdit);
    QCOMPARE(presented, session->tile(oracle.key));
  }
  void stalledSendBackpressure() {
    BlockedWire wire;
    QVERIFY(wire.open(QIODevice::ReadWrite));
    lm::EngineChannel channel(&wire);
    QSignalSpy errors(&channel, &lm::EngineChannel::protocolError);
    QVERIFY(!channel.send(lm::Message::Hello));
    QCOMPARE(errors.size(), 1);
    QCOMPARE(wire.size(), 0);
  }
  void helperDiesDuringTransfer() {
    openInSession(lm::test::testDocumentPath());
    const auto pid = session->engineProcessId();
    QVERIFY(::kill(pid_t(pid), SIGSTOP) == 0);
    session->setVisibleTiles(
        {{"disconnect", QRect(0, 0, 3840, 3840), QSize(512, 512)}});
    QVERIFY(session->pendingTileCount() > 0);
    QVERIFY(::kill(pid_t(pid), SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QCOMPARE(session->pendingTileCount(), 0);
    const auto recovery = harness.workPath() + "/recovery-render.odt";
    QVERIFY(QFile::copy(document, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    session->setVisibleTiles(
        {{"recovered", QRect(0, 0, 3840, 3840), QSize(256, 256)}});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile("recovered").isNull(), 10000);
  }
};
QTEST_MAIN(RenderingInvalidationTests)
#include "RenderingInvalidationTests.moc"
