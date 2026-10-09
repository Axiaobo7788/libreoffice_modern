#pragma once
#include "engine/LibreOfficeEngine.h"
#include <QCache>
#include <QElapsedTimer>
#include <QThread>
#include <QUrl>
namespace lm {
class DocumentSession : public QObject {
  Q_OBJECT
  Q_PROPERTY(qint64 engineProcessId READ engineProcessId NOTIFY changed)
  Q_PROPERTY(bool ready READ ready NOTIFY changed)
  Q_PROPERTY(QString error READ error NOTIFY changed)
  Q_PROPERTY(QString title READ title NOTIFY changed)
  Q_PROPERTY(QString runtimeVersion READ runtimeVersion NOTIFY changed)
  Q_PROPERTY(QSize documentSize READ documentSize NOTIFY changed)
  Q_PROPERTY(QRectF caret READ caret NOTIFY caretChanged)
  Q_PROPERTY(int cacheKiB READ cacheKiB NOTIFY tilesChanged)
  Q_PROPERTY(quint64 revision READ revision NOTIFY invalidated)
  Q_PROPERTY(double openMs READ openMs NOTIFY changed)
  Q_PROPERTY(double readyMs READ readyMs NOTIFY changed)
  Q_PROPERTY(double firstTileMs READ firstTileMs NOTIFY tilesChanged)
public:
  explicit DocumentSession(RuntimeConfig config, QObject *parent = nullptr);
  ~DocumentSession() override;
  qint64 engineProcessId() const { return m_processId; }
  bool ready() const { return m_ready; }
  QString error() const { return m_error; }
  QString title() const { return m_title; }
  QString runtimeVersion() const { return m_version; }
  QSize documentSize() const { return m_size; }
  QRectF caret() const { return m_caret; }
  int cacheKiB() const { return m_cache.totalCost(); }
  quint64 revision() const { return m_revision; }
  double openMs() const { return m_openMs; }
  double readyMs() const { return m_readyMs; }
  double firstTileMs() const { return m_firstTileMs; }
  QImage tile(const QString &key) const;
  void requestTiles(const QList<TileRequest> &requests);
  void setViewport(QRect area, QSize pixels, QSize twips);
  void key(int type, int character, int code);
  void mouse(int type, QPoint twips, int count, int buttons, int modifiers);
  void composition(int type, const QString &text);
  Q_INVOKABLE void open(const QUrl &url);
  Q_INVOKABLE void close();
  Q_INVOKABLE void save(const QUrl &url = {});
  void command(const QString &uno, const QByteArray &args = {});
  void paste(const QString &text);
  void pasteClipboard();
  void copy(bool cut);
  void requestSelection();
signals:
  void changed();
  void caretChanged();
  void invalidated();
  void tilesChanged();
  void commandState(QString uno, QString state);
  void commandResult(QByteArray payload);
  void selectionReady(QString text);
  void saved(bool success);
  void contextMenuRequested();
  void selectionGeometry(QByteArray payload);

private:
  void handleCallback(int type, const QByteArray &payload);
  void invalidate();
  QThread m_thread;
  LibreOfficeEngine *m_engine;
  std::shared_ptr<std::atomic<quint64>> m_latest;
  mutable QCache<QString, QImage> m_cache{48 * 1024};
  qint64 m_processId = 0;
  bool m_ready = false;
  QString m_error, m_title, m_path, m_version;
  QSize m_size;
  QRectF m_caret;
  quint64 m_epoch = 0, m_revision = 0;
  double m_openMs = 0, m_readyMs = -1, m_firstTileMs = -1;
  QElapsedTimer m_openClock;
};
} // namespace lm
