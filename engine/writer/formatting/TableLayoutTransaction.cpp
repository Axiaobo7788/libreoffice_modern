#include "TableLayoutTransaction.h"

#include <QJsonArray>
#include <QRegularExpression>

namespace lm {
namespace {

bool hasResponse(const QJsonObject &dialog, const char *id, int number) {
  for (const auto &entry : dialog.value("responses").toArray()) {
    const auto response = entry.toObject();
    if (response.value("id") == QString::fromLatin1(id) &&
        response.value("response").toInt(-1) == number)
      return true;
  }
  return false;
}

} // namespace

void TableLayoutTransaction::start(Phase phase, quint64 epoch,
                                   quint64 cellGeneration) {
  m_phase = phase;
  m_epoch = epoch;
  m_cellGeneration = cellGeneration;
}

bool TableLayoutTransaction::prepare(quint64 epoch, quint64 cellGeneration,
                                     quint64 ticket) {
  if (m_phase != Phase::Idle || !epoch || !cellGeneration || !ticket)
    return false;
  start(Phase::Preparing, epoch, cellGeneration);
  m_ticket = ticket;
  return true;
}

bool TableLayoutTransaction::change(
    quint64 epoch, quint64 cellGeneration, quint64 intent,
    const TableLayoutSnapshot &prepared, TableHorizontalAlignment alignment,
    int widthHundredths, int column) {
  if (m_phase != Phase::Idle || !epoch || !cellGeneration || !intent)
    return false;
  auto actions = tableLayoutActions(prepared, alignment, widthHundredths, column);
  if (actions.isEmpty())
    return false;
  start(Phase::Applying, epoch, cellGeneration);
  m_intent = intent;
  m_expected = prepared;
  if (column != -1)
    m_expectedWidths = prepared.columns->resized(column, widthHundredths);
  m_actions = std::move(actions);
  return true;
}

TableLayoutTransaction::OpenResult
TableLayoutTransaction::open(quint64 epoch, const QJsonObject &dialog) {
  if (m_phase == Phase::Idle || m_epoch != epoch || m_window ||
      dialog.value("jsontype") != "dialog" || dialog.contains("action") ||
      dialog.value("dialogid") != "TablePropertiesDialog")
    return OpenResult::Ignored;
  m_window = dialog.value("id").toVariant().toULongLong();
  m_observed = tableLayoutSnapshot(dialog);
  m_cancelReady = m_window && hasResponse(dialog, "cancel", 0);
  if (!m_cancelReady || !m_observed)
    return OpenResult::Invalid;
  if (m_phase == Phase::Applying) {
    m_acceptReady = m_observed == m_expected && hasResponse(dialog, "ok", 1);
    return m_acceptReady ? OpenResult::Dispatch : OpenResult::Invalid;
  }
  return m_phase == Phase::Preparing ? OpenResult::Prepared
                                     : OpenResult::Readback;
}

std::optional<QByteArray> TableLayoutTransaction::nextAction(
    quint64 epoch, quint64 window, quint64 currentCellGeneration) {
  if (m_epoch != epoch || !window || m_window != window ||
      currentCellGeneration != m_cellGeneration || !m_acceptReady ||
      m_responseSent || m_actionIndex >= m_actions.size())
    return std::nullopt;
  return m_actions.at(m_actionIndex++);
}

void TableLayoutTransaction::observeDraft(quint64 epoch, const QJsonObject &event) {
  if (!m_expectedWidths || m_phase != Phase::Applying || !m_acceptReady ||
      m_responseSent || m_epoch != epoch || !m_window ||
      event.value("id").toVariant().toULongLong() != m_window ||
      event.value("jsontype") != "dialog" || event.value("action") != "action" ||
      m_actionIndex != m_actions.size())
    return;
  const auto data = event.value("data").toObject();
  if (data.value("action_type") != "setText")
    return;
  const auto field = data.value("control_id");
  const int column = field == "width1" ? 0 : (field == "width2" ? 1 : -1);
  if (column == -1)
    return;
  static const QRegularExpression inches(
      QStringLiteral(R"(\A([0-9]{1,3})(?:\.([0-9]{1,2}))?\z)"));
  const auto text = data.value("text").toString();
  const auto parsed = inches.match(text);
  const int width = parsed.captured(1).toInt() * 100 +
      parsed.captured(2).leftJustified(2, QLatin1Char('0')).toInt();
  m_confirmedWidths.at(column) = parsed.hasMatch() &&
      width == m_expectedWidths->at(column);
}

bool TableLayoutTransaction::markResponseSent(
    quint64 epoch, quint64 window, quint64 currentCellGeneration, bool accept) {
  if (m_epoch != epoch || !window || m_window != window || m_responseSent ||
      !m_cancelReady ||
      (accept && (!m_acceptReady || currentCellGeneration != m_cellGeneration ||
                  m_actionIndex != m_actions.size() ||
                  (m_expectedWidths &&
                   (!m_confirmedWidths[0] || !m_confirmedWidths[1])))))
    return false;
  m_responseSent = true;
  m_mutationStarted |= accept;
  return true;
}

bool TableLayoutTransaction::close(quint64 epoch, quint64 window) {
  if (m_epoch != epoch || !window || m_window != window ||
      m_dialogClosed || !m_responseSent)
    return false;
  if (m_phase == Phase::Applying && m_mutationStarted) {
    m_phase = Phase::ReadingBack;
    m_window = 0;
    m_cancelReady = m_acceptReady = m_responseSent = false;
    m_observed.reset();
  } else {
    m_dialogClosed = true;
  }
  return true;
}

void TableLayoutTransaction::reset() {
  *this = TableLayoutTransaction{};
}

} // namespace lm
