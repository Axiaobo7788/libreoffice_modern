#include "tests/support/FaultInjection.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QtTest>
#include <functional>
#include <limits>

#ifdef Q_OS_UNIX
#include <cerrno>
#include <csignal>
#include <cstring>
#include <sys/types.h>
#endif

namespace lm::test {

namespace {

bool waitUntil(int timeoutMs, const std::function<bool()> &predicate) {
  QElapsedTimer timer;
  timer.start();
  if (predicate())
    return true;
  while (timer.elapsed() < timeoutMs) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    if (predicate())
      return true;
    QTest::qWait(10);
    if (predicate())
      return true;
  }
  return predicate();
}

#ifdef Q_OS_UNIX
bool isValidUnixPid(qint64 pid) {
  return pid > 0 && pid <= static_cast<qint64>(std::numeric_limits<pid_t>::max());
}
#endif

} // namespace

ScopedHelperPause::ScopedHelperPause(qint64 pid) : m_pid(pid), m_active(true) {}

ScopedHelperPause::~ScopedHelperPause() {
  if (m_active)
    resume(nullptr);
}

ScopedHelperPause::ScopedHelperPause(ScopedHelperPause &&other) noexcept
    : m_pid(other.m_pid), m_active(other.m_active) {
  other.m_pid = -1;
  other.m_active = false;
}

ScopedHelperPause &ScopedHelperPause::operator=(
    ScopedHelperPause &&other) noexcept {
  if (this != &other) {
    if (m_active)
      resume(nullptr);
    m_pid = other.m_pid;
    m_active = other.m_active;
    other.m_pid = -1;
    other.m_active = false;
  }
  return *this;
}

ScopedHelperPause ScopedHelperPause::pause(qint64 pid, QString *errorOut) {
#ifdef Q_OS_UNIX
  if (!isValidUnixPid(pid)) {
    if (errorOut)
      *errorOut = QStringLiteral("Invalid helper PID for SIGSTOP: %1").arg(pid);
    return {};
  }
  if (::kill(static_cast<pid_t>(pid), SIGSTOP) != 0) {
    if (errorOut) {
      *errorOut = QStringLiteral("SIGSTOP failed for PID %1: %2")
                      .arg(pid)
                      .arg(QString::fromLocal8Bit(std::strerror(errno)));
    }
    return {};
  }
  return ScopedHelperPause(pid);
#else
  Q_UNUSED(pid);
  if (errorOut)
    *errorOut = QStringLiteral("SIGSTOP fault injection requires Unix");
  return {};
#endif
}

bool ScopedHelperPause::active() const { return m_active; }

qint64 ScopedHelperPause::pid() const { return m_pid; }

void ScopedHelperPause::dismiss() noexcept {
  m_active = false;
  m_pid = -1;
}

bool ScopedHelperPause::resume(QString *errorOut) {
  if (!m_active)
    return true;
  m_active = false;
#ifdef Q_OS_UNIX
  if (!isValidUnixPid(m_pid))
    return true;
  if (::kill(static_cast<pid_t>(m_pid), SIGCONT) != 0 && errno != ESRCH) {
    if (errorOut) {
      *errorOut = QStringLiteral("SIGCONT failed for PID %1: %2")
                      .arg(m_pid)
                      .arg(QString::fromLocal8Bit(std::strerror(errno)));
    }
    return false;
  }
  return true;
#else
  Q_UNUSED(errorOut);
  return false;
#endif
}

bool killHelper(lm::DocumentSession *session, int timeoutMs,
                QString *errorOut) {
  if (!session) {
    if (errorOut)
      *errorOut = QStringLiteral("killHelper() called with null DocumentSession");
    return false;
  }
#ifdef Q_OS_UNIX
  const qint64 pid = session->engineProcessId();
  if (!isValidUnixPid(pid)) {
    if (errorOut) {
      *errorOut =
          QStringLiteral("killHelper() requires active helper PID, got %1")
              .arg(pid);
    }
    return false;
  }
  if (::kill(static_cast<pid_t>(pid), SIGKILL) != 0) {
    if (errorOut) {
      *errorOut = QStringLiteral("SIGKILL failed for PID %1: %2")
                      .arg(pid)
                      .arg(QString::fromLocal8Bit(std::strerror(errno)));
    }
    return false;
  }
  const bool disconnected = waitUntil(timeoutMs, [session] {
    return !session->ready() && session->recoveryRequired();
  });
  if (!disconnected && errorOut) {
    *errorOut = QStringLiteral(
                    "Timed out waiting for disconnect/recoveryRequired after "
                    "SIGKILL (ready=%1, recoveryRequired=%2)")
                    .arg(session->ready())
                    .arg(session->recoveryRequired());
  }
  return disconnected;
#else
  Q_UNUSED(timeoutMs);
  if (errorOut)
    *errorOut = QStringLiteral("SIGKILL fault injection requires Unix");
  return false;
#endif
}

bool assertCleanCloseAndReopen(lm::DocumentSession *session,
                               const QUrl &documentUrl, bool discardChanges,
                               int closeTimeoutMs, int openTimeoutMs,
                               QString *errorOut) {
  if (!session) {
    if (errorOut) {
      *errorOut = QStringLiteral(
          "assertCleanCloseAndReopen() called with null DocumentSession");
    }
    return false;
  }
  session->close(discardChanges);
  if (!waitUntil(closeTimeoutMs, [session] { return !session->ready(); })) {
    if (errorOut) {
      *errorOut = QStringLiteral(
                      "Timed out waiting for clean close (ready=%1, error=%2)")
                      .arg(session->ready())
                      .arg(session->error());
    }
    return false;
  }
  session->open(documentUrl, discardChanges);
  const bool reopened = waitUntil(openTimeoutMs, [session] {
    return session->ready() || !session->error().isEmpty();
  });
  if (!reopened || !session->ready() || session->recoveryRequired() ||
      !session->error().isEmpty()) {
    if (errorOut) {
      *errorOut = QStringLiteral(
                      "Reopen failed after close (ready=%1, recoveryRequired=%2, error=%3)")
                      .arg(session->ready())
                      .arg(session->recoveryRequired())
                      .arg(session->error());
    }
    return false;
  }
  return true;
}

} // namespace lm::test
