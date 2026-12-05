#pragma once

#include "document/DocumentSession.h"

#include <QString>
#include <QUrl>

namespace lm::test {

// RAII helper that pauses a worker process with SIGSTOP and guarantees SIGCONT
// on scope exit unless explicitly resumed or dismissed earlier.
class ScopedHelperPause {
public:
  ScopedHelperPause() = default;
  ~ScopedHelperPause();

  ScopedHelperPause(const ScopedHelperPause &) = delete;
  ScopedHelperPause &operator=(const ScopedHelperPause &) = delete;

  ScopedHelperPause(ScopedHelperPause &&other) noexcept;
  ScopedHelperPause &operator=(ScopedHelperPause &&other) noexcept;

  static ScopedHelperPause pause(qint64 pid, QString *errorOut = nullptr);

  bool active() const;
  qint64 pid() const;
  bool resume(QString *errorOut = nullptr);
  void dismiss() noexcept;

private:
  explicit ScopedHelperPause(qint64 pid);
  qint64 m_pid = -1;
  bool m_active = false;
};

// Terminate the session's active helper process with SIGKILL and wait until the
// session reports !ready() and recoveryRequired().
bool killHelper(lm::DocumentSession *session, int timeoutMs = 10000,
                QString *errorOut = nullptr);

// Close the session cleanly, verify !ready(), reopen documentUrl, and verify
// ready() && !recoveryRequired() && error().isEmpty().
bool assertCleanCloseAndReopen(lm::DocumentSession *session,
                               const QUrl &documentUrl,
                               bool discardChanges = false,
                               int closeTimeoutMs = 10000,
                               int openTimeoutMs = 20000,
                               QString *errorOut = nullptr);

} // namespace lm::test
