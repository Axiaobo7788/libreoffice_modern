#pragma once
#include "RuntimeConfig.h"
#include "TileTypes.h"
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <vector>
struct LibreOfficeKitStruct;
struct LibreOfficeKitDocumentStruct;
namespace lm {
class LibreOfficeWorker : public QObject {
  Q_OBJECT
public:
  explicit LibreOfficeWorker(RuntimeConfig config,
                             std::shared_ptr<std::atomic<quint64>> latest);
  ~LibreOfficeWorker() override;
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
  void enqueue(std::function<void()> operation);
signals:
  void opened(quint64 epoch, QSize size, int parts, double milliseconds,
              QString version);
  void failed(quint64 epoch, QString message);
  void callback(quint64 epoch, int type, QByteArray payload);
  void tiles(quint64 epoch, quint64 ticket, quint64 revision,
             lm::TileBatch batch, double milliseconds);
  void selectionReady(quint64 epoch, QString text);
  void clipboardReady(quint64 epoch, QByteArray plain, QByteArray html);
  void saved(quint64 epoch, bool success);
  void stopped();

private:
  struct OfficeDelete {
    void operator()(LibreOfficeKitStruct *) const;
  };
  struct DocumentDelete {
    void operator()(LibreOfficeKitDocumentStruct *) const;
  };
  struct CallbackContext {
    LibreOfficeWorker *engine;
    quint64 epoch;
  };
  static void onCallback(int type, const char *payload, void *context);
  void runLoop();
  static int poll(void *context, int timeoutUs);
  static void wake(void *context);
  RuntimeConfig m_config;
  std::unique_ptr<LibreOfficeKitStruct, OfficeDelete> m_office;
  std::unique_ptr<LibreOfficeKitDocumentStruct, DocumentDelete> m_document;
  std::vector<std::unique_ptr<CallbackContext>> m_contexts;
  std::shared_ptr<std::atomic<quint64>> m_latest;
  quint64 m_epoch = 0;
  bool m_loopRunning = false;
  bool m_stopping = false;
  bool m_executingOperation = false;
  std::deque<std::function<void()>> m_operations;
};
} // namespace lm
