#include "DocumentSession.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QSet>
#include <QTimer>
namespace lm {
DocumentSession::DocumentSession(RuntimeConfig config, QObject *parent)
    : QObject(parent), m_latest(std::make_shared<std::atomic<quint64>>(0)) {
  qRegisterMetaType<TileBatch>();
  m_engine = new LibreOfficeEngine(std::move(config), m_latest);
  m_engine->moveToThread(&m_thread);
  connect(m_engine, &LibreOfficeEngine::processStarted, this,
          [this](qint64 pid) {
            m_processId = pid;
            emit changed();
          });
  connect(&m_thread, &QThread::finished, m_engine, &QObject::deleteLater);
  connect(m_engine, &LibreOfficeEngine::initialized, this, [this](quint64 e) {
    if (e == m_epoch && !m_ready) {
      m_engineInitialized = true;
      m_lifecycle = Ready;
      emit changed();
    }
  });
  connect(m_engine, &LibreOfficeEngine::opened, this,
          [this](quint64 epoch, QSize size, int, double ms,
                 const QString &version) {
            if (epoch != m_epoch)
              return;
            m_ready = true;
            m_lifecycle = DocumentOpen;
            m_size = size;
            m_openMs = ms;
            m_readyMs = m_openClock.nsecsElapsed() / 1e6;
            m_version = version;
            emit changed();
            emit invalidated();
          });
  connect(m_engine, &LibreOfficeEngine::failed, this,
          [this](quint64 epoch, const QString &error) {
            if (epoch != m_epoch)
              return;
            m_error = error;
            m_ready = false;
            cancelRendering();
            m_flight.clear();
            m_flightTicket = 0;
            m_recoveryRequired = m_dirty;
            const bool pending = savePending();
            m_saveRequest = 0;
            if (m_lifecycle != TimedOut) {
              m_lifecycle = error.contains("timed out")      ? TimedOut
                            : error.startsWith("LOK helper") ? Crashed
                            : m_engineInitialized            ? Ready
                                                             : Stopped;
            }
            if (pending)
              emit saved(false);
            emit changed();
          });
  connect(
      m_engine, &LibreOfficeEngine::callback, this,
      [this](quint64 epoch, int type, const QByteArray &p) {
        if (epoch == m_epoch)
          handleCallback(type, p);
      },
      Qt::QueuedConnection);
  connect(m_engine, &LibreOfficeEngine::tiles, this,
          [this](quint64 epoch, quint64 ticket, quint64 revision,
                 const TileBatch &batch, double) {
            if (ticket != m_flightTicket)
              return;
            const auto flight = m_flight;
            m_flight.clear();
            m_flightTicket = 0;
            if (epoch == m_epoch && revision == m_revision && m_ready &&
                ticket == m_latest->load()) {
              for (const auto &tile : batch) {
                const auto expected = std::find_if(
                    flight.begin(), flight.end(), [&](const TileRequest &r) {
                      return r.key == tile.key && r.pixels == tile.image.size();
                    });
                if (expected == flight.end() ||
                    m_visibleImages.contains(tile.key)) {
                  m_error = "Malformed tile response; rendering stopped";
                  m_ready = false;
                  cancelRendering();
                  emit changed();
                  return;
                }
                m_visibleImages.insert(tile.key, tile.image);
                ++m_paintedTiles;
              }
              if (!batch.isEmpty() && m_firstTileMs < 0)
                m_firstTileMs = m_openClock.nsecsElapsed() / 1e6;
              emit tilesChanged();
            }
            pumpTiles();
          });
  connect(m_engine, &LibreOfficeEngine::selectionReady, this,
          [this](quint64 e, const QString &text) {
            if (e == m_epoch)
              emit selectionReady(text);
          });
  connect(m_engine, &LibreOfficeEngine::clipboardReady, this,
          [this](quint64 e, const QByteArray &plain, const QByteArray &html) {
            if (e != m_epoch)
              return;
            auto *mime = new QMimeData;
            mime->setText(QString::fromUtf8(plain));
            mime->setHtml(QString::fromUtf8(html));
            QGuiApplication::clipboard()->setMimeData(mime);
          });
  connect(m_engine, &LibreOfficeEngine::saved, this,
          [this](quint64 e, quint64 request, bool ok) {
            if (e != m_epoch || request != m_saveRequest || !m_ready)
              return; // Late/stale confirmations cannot clear newer edits.
            m_saveRequest = 0;
            if (ok) {
              m_error.clear();
              m_path = m_savePath;
              m_title = QFileInfo(m_path).fileName();
              if (m_editGeneration == m_saveGeneration)
                m_dirty = false;
            } else {
              m_error = "Save failed; unsaved changes remain in the helper";
            }
            m_lifecycle = m_dirty ? Editing : DocumentOpen;
            emit changed();
            emit saved(ok);
          });
  connect(m_engine, &LibreOfficeEngine::closed, this, [this](quint64 e) {
    if (e == m_epoch && m_lifecycle == Closing) {
      m_lifecycle = Ready;
      emit changed();
    }
  });
  connect(m_engine, &LibreOfficeEngine::textContext, this,
          [this](quint64 e, const QByteArray &paragraph, int cursor) {
            if (e != m_epoch)
              return;
            const auto object = QJsonDocument::fromJson(paragraph).object();
            m_contextText = object.value("content").toString();
            m_contextCursor = cursor;
            bool startOk = false, endOk = false;
            const auto start =
                object.value("start").toVariant().toInt(&startOk);
            const auto end = object.value("end").toVariant().toInt(&endOk);
            // boost property_tree serializes numeric values as JSON strings.
            // start carries the anchor and end the caret, including backwards
            // selection.
            m_selectionValid = startOk && endOk && start >= 0 && end >= 0 &&
                               start <= m_contextText.size() &&
                               end <= m_contextText.size() && end == cursor;
            m_contextAnchor = m_selectionValid ? start : cursor;
            m_contextValid = object.contains("content") && cursor >= 0 &&
                             cursor <= m_contextText.size() &&
                             m_contextAnchor >= 0 &&
                             m_contextAnchor <= m_contextText.size();
            emit textContextChanged();
          });
  connect(m_engine, &LibreOfficeEngine::replacementResult, this,
          [this](quint64 e, const QString &error) {
            if (e == m_epoch && !error.isEmpty())
              emit replacementRejected(error);
          });
  connect(m_engine, &LibreOfficeEngine::shutdownComplete, this,
          [this](bool ok) {
            if (!m_explicitStop)
              return;
            m_explicitStop = false;
            m_processId = 0;
            m_lifecycle = ok ? Stopped : TimedOut;
            emit changed();
            if (!m_restartAfterStop.isEmpty()) {
              const auto url = m_restartAfterStop;
              m_restartAfterStop.clear();
              QTimer::singleShot(0, this, [this, url] { open(url); });
            }
          });
  m_thread.setObjectName("LibreOfficeEngine");
  m_thread.start();
}
DocumentSession::~DocumentSession() {
  ++m_epoch;
  ++*m_latest;
  QMetaObject::invokeMethod(m_engine, &LibreOfficeEngine::shutdown,
                            Qt::BlockingQueuedConnection);
  m_thread.quit();
  m_thread.wait();
}
void DocumentSession::open(const QUrl &url, bool discardChanges) {
  if (!url.isLocalFile()) {
    m_error = "Only local document URLs are supported";
    emit changed();
    return;
  }
  if ((m_dirty || savePending()) && !discardChanges) {
    emit protectedAction("open", url);
    return;
  }
  if (m_explicitStop) {
    // Do not reenter transport's bounded shutdown event loop with a new open.
    // Keep only the newest requested local document and start after completion.
    m_restartAfterStop = url;
    return;
  }
  const bool recovering = m_lifecycle == Crashed || m_lifecycle == TimedOut;
  resetDocument();
  m_lifecycle = recovering ? Recovering : Starting;
  m_path = url.toLocalFile();
  m_title = QFileInfo(m_path).fileName();
  m_error.clear();
  m_openClock.restart();
  m_firstTileMs = -1;
  m_readyMs = -1;
  const auto e = m_epoch;
  const auto path = m_path;
  QMetaObject::invokeMethod(m_engine,
                            [this, path, e] { m_engine->open(path, e); });
  emit changed();
}
void DocumentSession::close(bool discardChanges) {
  if ((m_dirty || savePending()) && !discardChanges) {
    emit protectedAction("close", {});
    return;
  }
  m_restartAfterStop.clear();
  resetDocument();
  m_lifecycle = Closing;
  emit changed();
}
void DocumentSession::stop(bool discardChanges) {
  if (m_explicitStop)
    return;
  if ((m_dirty || savePending()) && !discardChanges) {
    emit protectedAction("stop", {});
    return;
  }
  m_restartAfterStop.clear();
  resetDocument();
  m_lifecycle = Closing;
  m_explicitStop = true;
  QMetaObject::invokeMethod(m_engine, &LibreOfficeEngine::shutdown);
  emit changed();
}
void DocumentSession::resetDocument() {
  ++m_epoch;
  ++*m_latest;
  m_ready = false;
  m_visible.clear();
  m_flight.clear();
  m_flightTicket = 0;
  m_visibleBytes = 0;
  m_size = {};
  m_caret = {};
  m_title.clear();
  m_path.clear();
  m_engineInitialized = false;
  m_dirty = false;
  m_saveRequest = 0;
  m_recoveryRequired = false;
  m_contextText.clear();
  m_contextCursor = m_contextAnchor = -1;
  m_contextValid = false;
  m_selectionValid = false;
  emit textContextChanged();
  m_error.clear();
  invalidate();
  const auto epoch = m_epoch;
  QMetaObject::invokeMethod(m_engine,
                            [this, epoch] { m_engine->close(epoch); });
  emit changed();
  emit caretChanged();
}
void DocumentSession::markEdited() {
  // Conservative intent protection covers edits before asynchronous Core state
  // reaches the GUI. Navigation is excluded; Core may additionally mark dirty.
  ++m_editGeneration;
  m_dirty = true;
  if (!savePending())
    m_lifecycle = Editing;
  emit changed();
}
bool DocumentSession::replaceTextContext(const QString &expectedText,
                                         int expectedCursor, int from,
                                         int length, const QString &commit) {
  if (!textContextValid() || expectedText != m_contextText ||
      expectedCursor != m_contextCursor) {
    emit replacementRejected(
        "Current document context is unavailable or stale");
    return false;
  }
  markEdited();
  QMetaObject::invokeMethod(m_engine, [=, this] {
    m_engine->replaceTextContext(expectedText, expectedCursor, from, length,
                                 commit);
  });
  return true;
}
void DocumentSession::setSelectionHandle(bool start, QPoint twips) {
  if (m_ready)
    QMetaObject::invokeMethod(
        m_engine, [=, this] { m_engine->setSelectionHandle(start, twips); });
}
void DocumentSession::invalidate() {
  ++m_revision;
  ++*m_latest;
  m_cache.clear();
  m_visibleImages.clear();
  cancelRendering();
  emit invalidated();
}
void DocumentSession::cancelRendering() {
  const auto ticket = ++*m_latest;
  QMetaObject::invokeMethod(m_engine,
                            [this, ticket] { m_engine->cancelPaint(ticket); });
  // Keep the previous flight occupied until its ACK. Viewport churn can never
  // create a second outstanding image batch, including cancelled work.
}
QImage DocumentSession::tile(const QString &key) const {
  auto it = m_visibleImages.constFind(key);
  const auto *cached =
      it == m_visibleImages.cend() ? m_cache.object(key) : nullptr;
  const QImage image = it != m_visibleImages.cend() ? it.value()
                       : cached                     ? *cached
                                                    : QImage();
  image.isNull() ? ++m_cacheMisses : ++m_cacheHits;
  return image;
}
void DocumentSession::setVisibleTiles(const QList<TileRequest> &requests) {
  if (!m_ready)
    return;
  if (requests.size() > MaximumVisibleTiles) {
    m_error = "Viewport tile count exceeds limit";
    cancelRendering();
    m_visible.clear();
    emit changed();
    return;
  }
  qint64 bytes = 0;
  QSet<QString> keys;
  for (const auto &r : requests) {
    const auto cost = tileBytes(r.pixels);
    if (cost < 0 || cost > TileBatchBytes || keys.contains(r.key) ||
        r.key.isEmpty() || r.key.size() > 256 || r.twips.width() < 1 ||
        r.twips.height() < 1 || (bytes += cost) > VisibleTileBytes) {
      m_error = "Viewport tile budget exceeded or malformed tile requested";
      cancelRendering();
      m_visible.clear();
      m_visibleImages.clear();
      m_visibleBytes = 0;
      emit changed();
      return;
    }
    keys.insert(r.key);
  }
  bool same = requests.size() == m_visible.size();
  if (same)
    for (int i = 0; i < requests.size(); ++i)
      if (requests[i].key != m_visible[i].key ||
          requests[i].twips != m_visible[i].twips ||
          requests[i].pixels != m_visible[i].pixels) {
        same = false;
        break;
      }
  if (!same) {
    cancelRendering();
    // Ordinary viewports retain the original 48 MiB total budget. Larger
    // viewports have a bounded visible-only cache, without an eviction loop.
    m_cache.setMaxCost(qMax(0, 48 * 1024 - int(bytes / 1024)));
    for (auto it = m_visibleImages.begin(); it != m_visibleImages.end();) {
      if (!keys.contains(it.key())) {
        const auto image = it.value();
        m_cache.insert(it.key(), new QImage(image),
                       int(image.sizeInBytes() / 1024));
        it = m_visibleImages.erase(it);
      } else
        ++it;
    }
    for (const auto &r : requests)
      if (!m_visibleImages.contains(r.key))
        if (const auto *image = m_cache.object(r.key)) {
          m_visibleImages.insert(r.key, *image);
          m_cache.remove(r.key);
        }
    m_visible = requests;
    m_visibleBytes = bytes;
  }
  pumpTiles();
}
void DocumentSession::requestTiles(const QList<TileRequest> &requests) {
  setVisibleTiles(requests);
}
void DocumentSession::pumpTiles() {
  if (!m_ready || m_flightTicket)
    return;
  qint64 bytes = 0;
  for (const auto &r : m_visible) {
    if (m_visibleImages.contains(r.key))
      continue;
    const auto cost = tileBytes(r.pixels);
    if (bytes + cost > TileBatchBytes || m_flight.size() >= MaximumBatchTiles)
      break;
    bytes += cost;
    m_flight.append(r);
  }
  if (m_flight.isEmpty())
    return;
  m_flightTicket = ++*m_latest;
  ++m_paintRequests;
  const auto e = m_epoch, r = m_revision, ticket = m_flightTicket;
  const auto requests = m_flight;
  QMetaObject::invokeMethod(m_engine, [this, requests, e, ticket, r] {
    m_engine->paint(requests, e, ticket, r);
  });
}
void DocumentSession::setViewport(QRect area, QSize pixels, QSize twips) {
  QMetaObject::invokeMethod(m_engine, [this, area, pixels, twips] {
    m_engine->viewport(area, pixels, twips);
  });
}
void DocumentSession::command(const QString &uno, const QByteArray &args) {
  if (m_ready) {
    if (uno != ".uno:SelectAll" && uno != ".uno:Copy")
      markEdited();
    QMetaObject::invokeMethod(
        m_engine, [this, uno, args] { m_engine->command(uno, args); });
  }
}
void DocumentSession::key(int type, int character, int code) {
  if (m_ready) {
    const int base = code & 0x0fff;
    if (type == LOK_KEYEVENT_KEYINPUT &&
        (character || base == 1280 || base == 1283 || base == 1286))
      markEdited();
    QMetaObject::invokeMethod(m_engine, [this, type, character, code] {
      m_engine->key(type, character, code);
    });
  }
}
void DocumentSession::mouse(int type, QPoint p, int count, int buttons,
                            int modifiers) {
  if (m_ready)
    QMetaObject::invokeMethod(m_engine, [=, this] {
      m_engine->mouse(type, p.x(), p.y(), count, buttons, modifiers);
    });
}
void DocumentSession::composition(int type, const QString &text) {
  if (m_ready) {
    if (!text.isEmpty())
      markEdited();
    QMetaObject::invokeMethod(
        m_engine, [this, type, text] { m_engine->composition(type, text); });
  }
}
void DocumentSession::paste(const QString &text) {
  if (m_ready) {
    markEdited();
    QMetaObject::invokeMethod(m_engine, [this, text] {
      m_engine->paste(text.toUtf8(), "text/plain;charset=utf-8");
    });
  }
}
void DocumentSession::pasteClipboard() {
  const auto *data = QGuiApplication::clipboard()->mimeData();
  if (!data || !m_ready)
    return;
  const QByteArray mime = data->hasHtml()
                              ? QByteArray("text/html")
                              : QByteArray("text/plain;charset=utf-8");
  const auto bytes = (data->hasHtml() ? data->html() : data->text()).toUtf8();
  markEdited();
  QMetaObject::invokeMethod(
      m_engine, [this, bytes, mime] { m_engine->paste(bytes, mime); });
}
void DocumentSession::copy(bool cut) {
  if (m_ready) {
    if (cut)
      markEdited();
    QMetaObject::invokeMethod(m_engine, [this, cut] { m_engine->copy(cut); });
  }
}
void DocumentSession::save(const QUrl &url) {
  const auto path = url.isEmpty() ? m_path : url.toLocalFile();
  if (savePending())
    return;
  const auto suffix = QFileInfo(path).suffix().toLower();
  if (suffix != "odt" && suffix != "docx") {
    m_error = "Save format is not implemented; choose ODT or DOCX";
    emit changed();
    emit saved(false);
    return;
  }
  if (!m_ready || path.isEmpty() || (!url.isEmpty() && !url.isLocalFile())) {
    emit saved(false);
    return;
  }
  m_saveRequest = ++m_nextSaveRequest;
  m_error.clear();
  m_saveGeneration = m_editGeneration;
  m_savePath = path;
  m_lifecycle = Saving;
  emit changed();
  const auto request = m_saveRequest, epoch = m_epoch;
  QMetaObject::invokeMethod(
      m_engine, [this, path, request] { m_engine->save(path, request); });
  QTimer::singleShot(30000, this, [this, request, epoch] {
    if (epoch == m_epoch && m_saveRequest == request) {
      m_error = "Save confirmation timed out; disk state is unknown";
      m_saveRequest = 0;
      m_dirty = true;
      m_lifecycle = TimedOut;
      emit changed();
      emit saved(false);
    }
  });
}
void DocumentSession::requestSelection() {
  QMetaObject::invokeMethod(m_engine, &LibreOfficeEngine::selection);
}
void DocumentSession::handleCallback(int type, const QByteArray &payload) {
  switch (type) {
  case LOK_CALLBACK_INVALIDATE_TILES:
    invalidate();
    break;
  case LOK_CALLBACK_DOCUMENT_SIZE_CHANGED: {
    const auto p = payload.split(',');
    if (p.size() >= 2) {
      m_size = QSize(p[0].trimmed().toInt(), p[1].trimmed().toInt());
      emit changed();
    }
    break;
  }
  case LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR: {
    auto bytes = payload;
    if (payload.startsWith('{'))
      bytes = QJsonDocument::fromJson(payload)
                  .object()
                  .value("rectangle")
                  .toString()
                  .toUtf8();
    const auto p = bytes.split(',');
    if (p.size() >= 4) {
      m_caret = QRectF(p[0].toDouble(), p[1].toDouble(), p[2].toDouble(),
                       p[3].toDouble());
      emit caretChanged();
    }
    break;
  }
  case LOK_CALLBACK_STATE_CHANGED: {
    const auto i = payload.indexOf('=');
    if (i > 0)
      emit commandState(QString::fromUtf8(payload.left(i)),
                        QString::fromUtf8(payload.mid(i + 1)));
    if (payload == ".uno:ModifiedStatus=true" && !m_dirty) {
      m_dirty = true;
      if (!savePending())
        m_lifecycle = Editing;
      emit changed();
    }
    break;
  }
  case LOK_CALLBACK_UNO_COMMAND_RESULT:
    emit commandResult(payload);
    break;
  case LOK_CALLBACK_CONTEXT_MENU:
    emit contextMenuRequested();
    break;
  case LOK_CALLBACK_TEXT_SELECTION:
    emit selectionGeometry(payload);
    break;
  case LOK_CALLBACK_TEXT_SELECTION_START:
  case LOK_CALLBACK_TEXT_SELECTION_END:
    emit selectionHandleGeometry(type == LOK_CALLBACK_TEXT_SELECTION_START,
                                 payload);
    break;
  default:
    break;
  }
}
} // namespace lm
