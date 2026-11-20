#pragma once

#include <QString>
#include <optional>

namespace lm {

// The session owns the current document epoch. This state owns only the
// one pending clipboard preparation and the selected image that may fulfill it.
class ImageClipboardState final {
public:
  enum class Action { Copy, Cut };

  quint64 begin(const QString &id, quint64 generation,
                Action action = Action::Copy) {
    if (m_ticket && id == m_graphicId && generation == m_generation &&
        action == m_action)
      return 0;
    m_ticket = ++m_sequence;
    m_graphicId = id;
    m_generation = generation;
    m_action = action;
    return m_ticket;
  }

  std::optional<Action> consume(quint64 ticket, const QString &id,
                                quint64 generation) {
    if (!ticket || ticket != m_ticket)
      return std::nullopt;
    const auto action = m_action;
    const bool valid = id == m_graphicId && generation == m_generation;
    clear();
    if (!valid)
      return std::nullopt;
    return action;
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
  Action m_action = Action::Copy;
};

} // namespace lm
