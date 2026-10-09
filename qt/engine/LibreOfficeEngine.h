#pragma once
#include "RuntimeConfig.h"
#include <QImage>
#include <QObject>
#include <QRect>
#include <QSize>
#include <atomic>
#include <memory>
#include <vector>
struct LibreOfficeKitStruct;
struct LibreOfficeKitDocumentStruct;
namespace lm {
struct TileRequest {
  QString key;
  QRect twips;
  QSize pixels;
};
struct TileImage {
  QString key;
  QImage image;
};
using TileBatch = QList<TileImage>;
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
  struct OfficeDelete {
    void operator()(LibreOfficeKitStruct *) const;
  };
  struct DocumentDelete {
    void operator()(LibreOfficeKitDocumentStruct *) const;
  };
  struct CallbackContext {
    LibreOfficeEngine *engine;
    quint64 epoch;
  };
  static void onCallback(int type, const char *payload, void *context);
  RuntimeConfig m_config;
  std::unique_ptr<LibreOfficeKitStruct, OfficeDelete> m_office;
  std::unique_ptr<LibreOfficeKitDocumentStruct, DocumentDelete> m_document;
  std::vector<std::unique_ptr<CallbackContext>> m_contexts;
  std::shared_ptr<std::atomic<quint64>> m_latest;
  quint64 m_epoch = 0;
};
} // namespace lm
Q_DECLARE_METATYPE(lm::TileBatch)
