#pragma once

#include "TableLayoutState.h"

namespace lm {

class TableLayoutTransaction {
public:
  enum class Phase { Idle, Preparing, Applying, ReadingBack };
  enum class OpenResult { Ignored, Prepared, Dispatch, Readback, Invalid };

  bool prepare(quint64 epoch, quint64 cellGeneration, quint64 ticket);
  bool change(quint64 epoch, quint64 cellGeneration, quint64 intent,
              const TableLayoutSnapshot &prepared,
              TableHorizontalAlignment alignment, int widthHundredths,
              int column = -1);
  OpenResult open(quint64 epoch, const QJsonObject &dialog);
  std::optional<QByteArray> nextAction(quint64 epoch, quint64 window,
                                      quint64 currentCellGeneration);
  void observeDraft(quint64 epoch, const QJsonObject &event);
  bool markResponseSent(quint64 epoch, quint64 window,
                        quint64 currentCellGeneration, bool accept);
  bool close(quint64 epoch, quint64 window);
  void reset();

  Phase phase() const { return m_phase; }
  quint64 epoch() const { return m_epoch; }
  quint64 cellGeneration() const { return m_cellGeneration; }
  quint64 ticket() const { return m_ticket; }
  quint64 intent() const { return m_intent; }
  quint64 window() const { return m_window; }
  bool mutationStarted() const { return m_mutationStarted; }
  bool dialogClosed() const { return m_dialogClosed; }
  const auto &observed() const { return m_observed; }

private:
  void start(Phase phase, quint64 epoch, quint64 cellGeneration);

  Phase m_phase = Phase::Idle;
  quint64 m_epoch = 0;
  quint64 m_cellGeneration = 0;
  quint64 m_ticket = 0;
  quint64 m_intent = 0;
  quint64 m_window = 0;
  bool m_cancelReady = false;
  bool m_acceptReady = false;
  bool m_responseSent = false;
  bool m_dialogClosed = false;
  bool m_mutationStarted = false;
  std::optional<std::array<int, 2>> m_expectedWidths;
  std::array<bool, 2> m_confirmedWidths{};
  std::optional<TableLayoutSnapshot> m_expected;
  std::optional<TableLayoutSnapshot> m_observed;
  QList<QByteArray> m_actions;
  qsizetype m_actionIndex = 0;
};

} // namespace lm
