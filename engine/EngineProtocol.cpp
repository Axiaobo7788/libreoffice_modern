#include "EngineProtocol.h"
#include <QDataStream>
namespace lm {
EngineChannel::EngineChannel(QIODevice *d, QObject *p)
    : QObject(p), m_device(d) {
  connect(d, &QIODevice::readyRead, this, &EngineChannel::read);
}
void EngineChannel::fail(const QString &message) {
  if (m_failed)
    return;
  m_failed = true;
  m_buffer.clear();
  emit protocolError(message);
}
bool EngineChannel::send(Message type, const QVariantMap &payload) {
  if (m_failed)
    return false;
  // Reserve the header in the same allocation as the serialized payload.
  QByteArray frame(4, '\0');
  QDataStream data(&frame, QIODevice::WriteOnly | QIODevice::Append);
  data.setVersion(QDataStream::Qt_6_8);
  data << quint16(3) << quint16(type) << payload;
  const auto bytes = frame.size() - 4;
  if (data.status() != QDataStream::Ok || bytes > MaximumFrameBytes) {
    fail("Engine frame exceeds limit");
    return false;
  }
  // Both peers fail closed under sustained overload. Tile scheduling permits
  // one 4 MiB batch; input/control traffic has a separate bounded socket tail.
  if (m_device->bytesToWrite() + frame.size() > MaximumQueuedBytes) {
    fail("Engine send queue exceeds limit");
    return false;
  }
  QDataStream header(&frame, QIODevice::ReadWrite);
  header << quint32(bytes);
  m_maximumSentFrame = qMax(m_maximumSentFrame, qint64(bytes));
  if (m_device->write(frame) != frame.size()) {
    fail("Engine transport write failed");
    return false;
  }
  return true;
}
void EngineChannel::read() {
  // Read only the current frame. readAll() could aggregate arbitrarily many
  // frames before the length guard, even when each individual frame is valid.
  while (!m_failed) {
    if (m_buffer.size() < 4) {
      m_buffer += m_device->read(4 - m_buffer.size());
      if (m_buffer.size() < 4)
        return;
    }
    QDataStream header(m_buffer.first(4));
    quint32 length = 0;
    header >> length;
    if (length > MaximumFrameBytes || length < 4) {
      fail("Engine frame exceeds limit");
      return;
    }
    const qint64 required = qint64(length) + 4;
    m_buffer += m_device->read(required - m_buffer.size());
    if (m_buffer.size() != required)
      return;
    QDataStream data(m_buffer);
    data.setVersion(QDataStream::Qt_6_8);
    data.skipRawData(4);
    quint16 version = 0, type = 0;
    QVariantMap payload;
    data >> version >> type >> payload;
    if (version != 3 || data.status() != QDataStream::Ok || !data.atEnd() ||
        type > quint16(Message::BookmarkInsertionResult)) {
      fail("Invalid engine protocol");
      return;
    }
    m_buffer.clear();
    emit received(Message(type), std::move(payload));
    if (!m_device->bytesAvailable())
      return;
  }
}
} // namespace lm
