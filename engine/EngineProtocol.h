#pragma once
#include <QIODevice>
#include <QObject>
#include <QVariantMap>
namespace lm {
enum class Message : quint16 {
  Open,
  Close,
  Paint,
  Command,
  Key,
  Mouse,
  Composition,
  Paste,
  Copy,
  Selection,
  Save,
  Viewport,
  Shutdown,
  Hello,
  Opened,
  Failed,
  Callback,
  Tiles,
  SelectionReady,
  ClipboardReady,
  Saved,
  Stopped,
  Closed,
  TextContext,
  ReplaceContext,
  ReplacementResult,
  SelectionHandle,
  Initialized
};
class EngineChannel : public QObject {
  Q_OBJECT
public:
  explicit EngineChannel(QIODevice *device, QObject *parent = nullptr);
  void send(Message type, const QVariantMap &payload = {});
signals:
  void received(lm::Message type, QVariantMap payload);
  void protocolError(QString message);

private:
  void read();
  QIODevice *m_device;
  QByteArray m_buffer;
};
} // namespace lm
Q_DECLARE_METATYPE(lm::Message)
