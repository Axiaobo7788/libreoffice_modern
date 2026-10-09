#include "DocumentSession.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QClipboard>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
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
  connect(m_engine, &LibreOfficeEngine::opened, this,
          [this](quint64 epoch, QSize size, int, double ms,
                 const QString &version) {
            if (epoch != m_epoch)
              return;
            m_ready = true;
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
          [this](quint64 epoch, quint64, quint64 revision,
                 const TileBatch &batch, double) {
            if (epoch != m_epoch || revision != m_revision || !m_ready)
              return;
            for (const auto &tile : batch)
              m_cache.insert(tile.key, new QImage(tile.image),
                             int(tile.image.sizeInBytes() / 1024));
            if (!batch.isEmpty() && m_firstTileMs < 0)
              m_firstTileMs = m_openClock.nsecsElapsed() / 1e6;
            emit tilesChanged();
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
          [this](quint64 e, bool ok) {
            if (e == m_epoch)
              emit saved(ok);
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
void DocumentSession::open(const QUrl &url) {
  if (!url.isLocalFile()) {
    m_error = "Only local document URLs are supported";
    emit changed();
    return;
  }
  close();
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
void DocumentSession::close() {
  ++m_epoch;
  ++*m_latest;
  m_ready = false;
  m_size = {};
  m_caret = {};
  m_title.clear();
  m_path.clear();
  invalidate();
  QMetaObject::invokeMethod(m_engine, &LibreOfficeEngine::close);
  emit changed();
  emit caretChanged();
}
void DocumentSession::invalidate() {
  ++m_revision;
  ++*m_latest;
  m_cache.clear();
  emit invalidated();
}
QImage DocumentSession::tile(const QString &key) const {
  const auto *p = m_cache.object(key);
  return p ? *p : QImage();
}
void DocumentSession::requestTiles(const QList<TileRequest> &requests) {
  const auto ticket = ++*m_latest;
  if (!m_ready || requests.isEmpty())
    return;
  auto e = m_epoch, r = m_revision;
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
  if (m_ready)
    QMetaObject::invokeMethod(
        m_engine, [this, uno, args] { m_engine->command(uno, args); });
}
void DocumentSession::key(int type, int character, int code) {
  if (m_ready)
    QMetaObject::invokeMethod(m_engine, [this, type, character, code] {
      m_engine->key(type, character, code);
    });
}
void DocumentSession::mouse(int type, QPoint p, int count, int buttons,
                            int modifiers) {
  if (m_ready)
    QMetaObject::invokeMethod(m_engine, [=, this] {
      m_engine->mouse(type, p.x(), p.y(), count, buttons, modifiers);
    });
}
void DocumentSession::composition(int type, const QString &text) {
  if (m_ready)
    QMetaObject::invokeMethod(
        m_engine, [this, type, text] { m_engine->composition(type, text); });
}
void DocumentSession::paste(const QString &text) {
  if (m_ready)
    QMetaObject::invokeMethod(m_engine, [this, text] {
      m_engine->paste(text.toUtf8(), "text/plain;charset=utf-8");
    });
}
void DocumentSession::pasteClipboard() {
  const auto *data = QGuiApplication::clipboard()->mimeData();
  if (!data || !m_ready)
    return;
  const QByteArray mime = data->hasHtml()
                              ? QByteArray("text/html")
                              : QByteArray("text/plain;charset=utf-8");
  const auto bytes = (data->hasHtml() ? data->html() : data->text()).toUtf8();
  QMetaObject::invokeMethod(
      m_engine, [this, bytes, mime] { m_engine->paste(bytes, mime); });
}
void DocumentSession::copy(bool cut) {
  if (m_ready)
    QMetaObject::invokeMethod(m_engine, [this, cut] { m_engine->copy(cut); });
}
void DocumentSession::save(const QUrl &url) {
  const auto path = url.isEmpty() ? m_path : url.toLocalFile();
  if (m_ready && !path.isEmpty())
    QMetaObject::invokeMethod(m_engine, [this, path] { m_engine->save(path); });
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
  default:
    break;
  }
}
} // namespace lm
