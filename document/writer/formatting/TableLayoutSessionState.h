#pragma once

#include "engine/writer/formatting/TableLayoutState.h"

#include <QObject>
#include <QTimer>

#include <utility>

namespace lm {

// Retain at most one result from the public Table Properties request. The
// document facade supplies the current epoch and authoritative cell generation.
class TableLayoutPreparation {
public:
  quint64 begin(quint64 epoch, quint64 cellGeneration) {
    if (!epoch || !cellGeneration || m_pending.ticket)
      return 0;
    m_prepared.reset();
    if (++m_nextTicket == 0)
      ++m_nextTicket;
    m_pending = {epoch, cellGeneration, m_nextTicket};
    return m_pending.ticket;
  }

  bool complete(quint64 epoch, quint64 cellGeneration, quint64 ticket,
                std::optional<TableLayoutSnapshot> native) {
    const Context response{epoch, cellGeneration, ticket};
    if (!ticket || response != m_pending)
      return false;
    m_pending = {};
    if (native)
      m_prepared = Prepared{response, std::move(*native)};
    return true;
  }

  std::optional<TableLayoutSnapshot> take(quint64 epoch, quint64 cellGeneration,
                                          quint64 ticket,
                                          std::optional<TableHorizontalAlignment> alignment,
                                          int widthHundredths, int column) {
    const Context current{epoch, cellGeneration, ticket};
    if (!m_prepared || current != m_prepared->context ||
        tableLayoutActions(m_prepared->native,
            alignment.value_or(m_prepared->native.alignment), widthHundredths,
            column).isEmpty())
      return std::nullopt;
    auto native = std::move(m_prepared->native);
    m_prepared.reset();
    return native;
  }

  quint64 pendingTicket() const { return m_pending.ticket; }

  void reset() {
    m_pending = {};
    m_prepared.reset();
  }

private:
  struct Context {
    quint64 epoch = 0;
    quint64 generation = 0;
    quint64 ticket = 0;

    bool operator==(const Context &other) const = default;
  };

  struct Prepared {
    Context context;
    TableLayoutSnapshot native;
  };

  quint64 m_nextTicket = 0;
  Context m_pending;
  std::optional<Prepared> m_prepared;
};

class TableLayoutSessionState final : public QObject {
public:
  explicit TableLayoutSessionState(QObject *parent)
      : QObject(parent), deadline(new QTimer(this)) {
    deadline->setSingleShot(true);
  }

  bool pending() const { return preparation.pendingTicket() || intent; }

  void reset() {
    deadline->stop();
    preparation.reset();
    original.reset();
    generation = intent = preparationTicket = 0;
    alignment = TableHorizontalAlignment::Automatic;
    width = 0;
    column = -1;
    dirtyReason.clear();
    error.clear();
    blocked = wasDirty = wasConfirmedDirty = hadValidatedHistory = false;
  }

  TableLayoutPreparation preparation;
  std::optional<TableLayoutSnapshot> original;
  TableHorizontalAlignment alignment = TableHorizontalAlignment::Automatic;
  int width = 0;
  int column = -1;
  quint64 generation = 0;
  quint64 intent = 0;
  quint64 preparationTicket = 0;
  bool blocked = false;
  bool wasDirty = false;
  bool wasConfirmedDirty = false;
  bool hadValidatedHistory = false;
  QString dirtyReason;
  QString error;
  QTimer *deadline;
};

} // namespace lm
