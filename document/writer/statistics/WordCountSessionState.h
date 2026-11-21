#pragma once

#include <QString>
#include <QtGlobal>

class QTimer;

namespace lm {

// A snapshot request is exclusive; an open statistics window is passive.
struct WordCountSessionState {
  quint64 nextTicket = 0;
  quint64 ticket = 0;
  quint64 contextGeneration = 0;
  quint64 liveTicket = 0;
  quint64 expiredLiveTicket = 0;
  QString error;
  bool blocked = false;
  bool requestedLive = false;
  bool closing = false;
  QTimer *deadline = nullptr;
};

} // namespace lm
