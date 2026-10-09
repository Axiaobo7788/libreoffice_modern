#include "EngineProtocol.h"
#include <QDataStream>
namespace lm {
EngineChannel::EngineChannel(QIODevice *d, QObject *p)
    : QObject(p), m_device(d) {
  connect(d, &QIODevice::readyRead, this, &EngineChannel::read);
}
void EngineChannel::send(Message type, const QVariantMap &payload) {
  QByteArray body;
  QDataStream data(&body, QIODevice::WriteOnly);
  data.setVersion(QDataStream::Qt_6_8);
  data << quint16(2) << quint16(type) << payload;
  QByteArray frame;
  QDataStream header(&frame, QIODevice::WriteOnly);
  header << quint32(body.size());
  frame += body;
  if (m_device->write(frame) != frame.size())
    emit protocolError("Engine transport write failed");
}
void EngineChannel::read() {
  m_buffer += m_device->readAll();
  while (m_buffer.size() >= 4) {
    QDataStream header(m_buffer.left(4));
    quint32 length = 0;
    header >> length;
    if (length > 64 * 1024 * 1024) {
      m_buffer.clear();
      emit protocolError("Engine frame exceeds limit");
      return;
    }
    if (m_buffer.size() < qsizetype(length) + 4)
      return;
    QDataStream data(m_buffer.mid(4, length));
    data.setVersion(QDataStream::Qt_6_8);
    quint16 version = 0, type = 0;
    QVariantMap payload;
    data >> version >> type >> payload;
    m_buffer.remove(0, length + 4);
    if (version != 2 || data.status() != QDataStream::Ok ||
        type > quint16(Message::Initialized)) {
      emit protocolError("Invalid engine protocol");
      return;
    }
    emit received(Message(type), payload);
  }
}
} // namespace lm
