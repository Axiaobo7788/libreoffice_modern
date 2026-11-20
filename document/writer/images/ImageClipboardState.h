#pragma once

#include <QString>

namespace lm {

// The session owns the current document epoch. This state owns only the
// one pending image copy and the selected object that may fulfill it.
class ImageClipboardState final {
public:
  quint64 begin(const QString &id, quint64 generation) {
    if (m_ticket && id == m_graphicId && generation == m_generation)
      return 0;
    m_ticket = ++m_sequence;
    m_graphicId = id;
    m_generation = generation;
    return m_ticket;
  }

  bool consume(quint64 ticket, const QString &id, quint64 generation) {
    if (!ticket || ticket != m_ticket)
      return false;
    const bool valid = id == m_graphicId && generation == m_generation;
    clear();
    return valid;
  }

  void clear() {
    m_ticket = m_generation = 0;
    m_graphicId.clear();
  }

private:
  quint64 m_sequence = 0;
  quint64 m_ticket = 0;
  quint64 m_generation = 0;
  QString m_graphicId;
};

} // namespace lm
