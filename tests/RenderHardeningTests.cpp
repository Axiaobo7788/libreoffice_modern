#include "document/DocumentSession.h"
#include "engine/EngineProtocol.h"
#include <QBuffer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
#include <signal.h>
#include <unistd.h>
class BlockedWire : public QBuffer {
public:
  qint64 bytesToWrite() const override {
    return lm::EngineChannel::MaximumQueuedBytes;
  }
};
class RenderHardeningTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  QString document;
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
    QVERIFY(QDir().mkpath(
        qEnvironmentVariable("LM_RENDER_EVIDENCE", ".local/integration-v2")));
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    session = std::make_unique<lm::DocumentSession>(config);
    document = work.path() + "/owned-render.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), document));
    session->open(QUrl::fromLocalFile(document));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             30000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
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
  void stalledSendBackpressure() {
    BlockedWire wire;
    QVERIFY(wire.open(QIODevice::ReadWrite));
    lm::EngineChannel channel(&wire);
    QSignalSpy errors(&channel, &lm::EngineChannel::protocolError);
    QVERIFY(!channel.send(lm::Message::Hello));
    QCOMPARE(errors.size(), 1);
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
        qEnvironmentVariable("LM_RENDER_EVIDENCE", ".local/integration-v2") +
        "/viewport-matrix.json");
    QVERIFY(output.open(QIODevice::WriteOnly));
    output.write(QJsonDocument(metrics).toJson());
  }
  void nativeWriterTilesPreserveWorkspaceAlpha() {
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
        qEnvironmentVariable("LM_RENDER_EVIDENCE", ".local/integration-v2") +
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
    session->setVisibleTiles({{"bad", QRect(0, 0, 100, 100), QSize(-1, 512)}});
    QVERIFY(session->error().contains("malformed"));
    QCOMPARE(session->pendingTileCount(), 0);
  }
  void stopCancelsFlight() {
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
  void helperDiesDuringTransfer() {
    const auto pid = session->engineProcessId();
    QVERIFY(::kill(pid_t(pid), SIGSTOP) == 0);
    session->setVisibleTiles(
        {{"disconnect", QRect(0, 0, 3840, 3840), QSize(512, 512)}});
    QVERIFY(session->pendingTileCount() > 0);
    QVERIFY(::kill(pid_t(pid), SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QCOMPARE(session->pendingTileCount(), 0);
    const auto recovery = work.path() + "/recovery-render.odt";
    QVERIFY(QFile::copy(document, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    session->setVisibleTiles(
        {{"recovered", QRect(0, 0, 3840, 3840), QSize(256, 256)}});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile("recovered").isNull(), 10000);
  }
  void cleanupTestCase() { session.reset(); }
};
QTEST_MAIN(RenderHardeningTests)
#include "RenderHardeningTests.moc"
