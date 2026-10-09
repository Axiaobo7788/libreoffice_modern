#pragma once
#include "EngineProtocol.h"
#include "RuntimeConfig.h"
#include "TileTypes.h"
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>
#include <atomic>
#include <memory>
#include <vector>
class QLocalServer;
class QLocalSocket;
class QProcess;
namespace lm {
class LibreOfficeEngine : public QObject {
  Q_OBJECT
public:
  explicit LibreOfficeEngine(RuntimeConfig config,
                             std::shared_ptr<std::atomic<quint64>> latest);
  ~LibreOfficeEngine() override;
  void open(const QString &path, quint64 epoch);
  void close();
  void shutdown();
  void paint(const QList<TileRequest> &requests, quint64 epoch, quint64 ticket,
             quint64 revision);
  void command(const QString &uno, const QByteArray &args);
  void key(int type, int character, int code);
  void mouse(int type, int x, int y, int count, int buttons, int modifiers);
  void composition(int type, const QString &text);
  void paste(const QByteArray &bytes, const QByteArray &mime);
  void copy(bool cut);
  void selection();
  void save(const QString &path);
  void viewport(QRect twips, QSize pixels, QSize tileTwips);
signals:
  void processStarted(qint64 pid);
  void opened(quint64 epoch, QSize size, int parts, double milliseconds,
              QString version);
  void failed(quint64 epoch, QString message);
  void callback(quint64 epoch, int type, QByteArray payload);
  void tiles(quint64 epoch, quint64 ticket, quint64 revision,
             lm::TileBatch batch, double milliseconds);
  void selectionReady(quint64 epoch, QString text);
  void clipboardReady(quint64 epoch, QByteArray plain, QByteArray html);
  void saved(quint64 epoch, bool success);

private:
  void start();
  void send(Message type, QVariantMap payload = {});
  void receive(Message type, const QVariantMap &payload);
  RuntimeConfig m_config;
  std::shared_ptr<std::atomic<quint64>> m_latest;
  QLocalServer *m_server = nullptr;
  QLocalSocket *m_socket = nullptr;
  QProcess *m_process = nullptr;
  EngineChannel *m_channel = nullptr;
  QList<QPair<Message, QVariantMap>> m_pending;
  quint64 m_epoch = 0;
  bool m_stopping = false, m_stopped = false, m_openPending = false;
};
} // namespace lm
