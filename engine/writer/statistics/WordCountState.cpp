#include "WordCountState.h"
#include <QTimer>
#include <array>

namespace lm {
namespace {
struct WordCountField {
  const char *id;
  const char *name;
};

// This is the order in SwWordCountFloatDlg::SetValues in Writer 25.8.3.2.
constexpr std::array fields = {
    WordCountField{"selectwords", "selectionWords"},
    WordCountField{"selectchars", "selectionCharacters"},
    WordCountField{"selectcharsnospaces", "selectionCharactersNoSpaces"},
    WordCountField{"selectcjkchars", "selectionCjk"},
    WordCountField{"docwords", "documentWords"},
    WordCountField{"docchars", "documentCharacters"},
    WordCountField{"doccharsnospaces", "documentCharactersNoSpaces"},
    WordCountField{"doccjkchars", "documentCjk"},
    WordCountField{"docComments", "comments"},
};
} // namespace

WordCountUpdates::WordCountUpdates(quint64 window, QVariantMap values)
    : m_window(window), m_values(std::move(values)) {}

std::optional<QVariantMap> WordCountUpdates::update(const QJsonObject &event) {
  const auto window = event.value("id").toInteger();
  if (!m_window || window <= 0 || quint64(window) != m_window ||
      event.value("jsontype") != "dialog" || event.value("action") != "update")
    return std::nullopt;

  const auto control = event.value("control").toObject();
  if (control.value("type") != "fixedtext")
    return std::nullopt;

  const auto id = control.value("id").toString();
  if (id == QLatin1String(fields[0].id)) {
    m_received = 0;
    m_pending.clear();
  }
  if (id != QLatin1String(fields[m_received].id)) {
    // A non-count update can be interleaved. A count received out of order
    // cannot be joined to values from a later native refresh.
    for (const auto &field : fields) {
      if (id == QLatin1String(field.id)) {
        m_received = 0;
        m_pending.clear();
        break;
      }
    }
    return std::nullopt;
  }

  const auto text = control.value("text").toString().trimmed();
  if (text.isEmpty() || text.size() > 128) {
    m_received = 0;
    m_pending.clear();
    return std::nullopt;
  }

  m_pending.insert(QLatin1String(fields[m_received].name), text);
  if (++m_received != int(fields.size()))
    return std::nullopt;

  auto update = m_values;
  for (auto it = m_pending.cbegin(); it != m_pending.cend(); ++it)
    update.insert(it.key(), it.value());
  m_pending.clear();
  m_received = 0;
  if (m_values == update)
    return std::nullopt;
  m_values = update;
  return update;
}

WordCountWorkerState::WordCountWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void WordCountWorkerState::reset() {
  deadline->stop();
  phase = Phase::Opening;
  ticket = contextGeneration = windowId = 0;
  snapshotView = -1;
  undoBefore = redoBefore = -1;
  data.clear();
  wantLive = responseSent = dialogClosed = finishQueued = false;
  updates.reset();
}

} // namespace lm
