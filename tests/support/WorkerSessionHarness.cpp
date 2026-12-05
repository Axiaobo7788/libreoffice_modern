#include "tests/support/WorkerSessionHarness.h"

#include "tests/support/FixturePaths.h"

#ifndef LOK_USE_UNSTABLE_API
#define LOK_USE_UNSTABLE_API
#endif
#include <LibreOfficeKit/LibreOfficeKitEnums.h>

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonDocument>
#include <QtTest>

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

QString sanitizePathTag(const QString &raw) {
  QString out;
  out.reserve(raw.size());
  for (const QChar ch : raw) {
    const ushort u = ch.unicode();
    const bool ok = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') ||
                    (u >= '0' && u <= '9') || u == '.' || u == '_' ||
                    u == '-';
    out.append(ok ? ch : QLatin1Char('_'));
  }
  while (out.contains(QStringLiteral("..")))
    out.replace(QStringLiteral(".."), QStringLiteral("_"));
  while (out.startsWith(QLatin1Char('.')))
    out[0] = QLatin1Char('_');
  return out.isEmpty() ? QStringLiteral("case") : out;
}

QString resolveCaseTag(const QString &caseTag) {
  QString tag = caseTag;
  if (tag.isEmpty()) {
    const char *fn = QTest::currentTestFunction();
    tag = fn ? QString::fromLatin1(fn) : QStringLiteral("case");
    if (const char *dt = QTest::currentDataTag(); dt && dt[0] != '\0')
      tag += QStringLiteral("-") + QString::fromLatin1(dt);
  }
  return sanitizePathTag(tag);
}

} // namespace

ExternalUrlCapture::ExternalUrlCapture(QObject *parent) : QObject(parent) {}

void ExternalUrlCapture::capture(const QUrl &url) { urls.append(url); }

ScopedExternalUrlHandler::ScopedExternalUrlHandler(
    const QString &scheme, ExternalUrlCapture *capture)
    : m_scheme(scheme) {
  if (!m_scheme.isEmpty() && capture) {
    QDesktopServices::setUrlHandler(m_scheme, capture, "capture");
    m_active = true;
  }
}

ScopedExternalUrlHandler::~ScopedExternalUrlHandler() {
  if (m_active)
    QDesktopServices::unsetUrlHandler(m_scheme);
}

WorkerSessionHarness::WorkerSessionHarness(QObject *parent) : QObject(parent) {}

WorkerSessionHarness::~WorkerSessionHarness() { reset(); }

bool WorkerSessionHarness::isValid() const { return m_work.isValid(); }

QString WorkerSessionHarness::workPath() const { return m_work.path(); }

QString WorkerSessionHarness::ownedDocumentPath() const {
  return m_ownedDocumentPath;
}

lm::DocumentSession *WorkerSessionHarness::session() const {
  return m_session.get();
}

lm::CommandRegistry *WorkerSessionHarness::commands() const {
  return m_commands.get();
}

const QMap<QString, QString> &WorkerSessionHarness::commandStates() const {
  return m_commandStates;
}

void WorkerSessionHarness::clearCommandStates() { m_commandStates.clear(); }

bool WorkerSessionHarness::createEmptySession(const QString &caseTag,
                                              QString *errorOut) {
  if (!m_work.isValid()) {
    if (errorOut)
      *errorOut = QStringLiteral("WorkerSessionHarness QTemporaryDir is invalid");
    return false;
  }
  reset();
  ++m_sequence;
  const QString tag = resolveCaseTag(caseTag);
  auto config = lm::RuntimeConfig::discover();
  config.profile =
      QDir(m_work.path())
          .filePath(QStringLiteral("profile-%1-%2").arg(tag).arg(m_sequence));
  m_session = std::make_unique<lm::DocumentSession>(config);
  m_commands = std::make_unique<lm::CommandRegistry>(m_session.get());
  m_commandStates.clear();
  connect(m_session.get(), &lm::DocumentSession::changed, this, [this] {
    if (m_session && !m_session->ready())
      m_commandStates.clear();
  });
  connect(m_session.get(), &lm::DocumentSession::commandState, this,
          [this](const QString &uno, const QString &value) {
            m_commandStates[uno] = value;
          });
  return true;
}

bool WorkerSessionHarness::openOwnedDocument(const QString &fixtureName,
                                             const QString &caseTag,
                                             int timeoutMs, QString *errorOut,
                                             const QString &ownedFileName) {
  if (!createEmptySession(caseTag, errorOut))
    return false;
  const QString tag = resolveCaseTag(caseTag);
  const QString rawSuffix = QFileInfo(fixtureName).suffix();
  const QString suffix =
      rawSuffix.isEmpty() ? QStringLiteral("odt") : sanitizePathTag(rawSuffix);
  const QString destName =
      ownedFileName.isEmpty()
          ? QStringLiteral("%1-%2.%3").arg(tag).arg(m_sequence).arg(suffix)
          : ownedFileName;
  const QString copied =
      copyFixtureToDir(QDir(m_work.path()), fixtureName, destName, errorOut);
  if (copied.isEmpty())
    return false;
  m_ownedDocumentPath = copied;
  m_session->open(QUrl::fromLocalFile(m_ownedDocumentPath));
  const bool settled = waitUntil(timeoutMs, [this] {
    return m_session && (m_session->ready() || !m_session->error().isEmpty());
  });
  if (!settled || !m_session->ready()) {
    if (errorOut) {
      *errorOut =
          m_session && !m_session->error().isEmpty()
              ? m_session->error()
              : QStringLiteral("Timed out waiting for DocumentSession::ready() on %1")
                    .arg(m_ownedDocumentPath);
    }
    return false;
  }
  return barrier(10000, errorOut);
}

bool WorkerSessionHarness::barrier(int timeoutMs, QString *errorOut) {
  if (!m_session) {
    if (errorOut)
      *errorOut = QStringLiteral("barrier() called with null DocumentSession");
    return false;
  }
  QSignalSpy selected(m_session.get(), &lm::DocumentSession::selectionReady);
  m_session->requestSelection();
  const bool ok = waitUntil(timeoutMs, [&selected] { return !selected.isEmpty(); });
  if (!ok && errorOut)
    *errorOut = QStringLiteral("Timed out waiting for selectionReady barrier");
  return ok;
}

bool WorkerSessionHarness::sendKey(int keyCode, int charCode, bool withKeyUp,
                                   bool runBarrier, int barrierTimeoutMs,
                                   QString *errorOut) {
  if (!m_session) {
    if (errorOut)
      *errorOut = QStringLiteral("sendKey() called with null DocumentSession");
    return false;
  }
  m_session->key(LOK_KEYEVENT_KEYINPUT, charCode, keyCode);
  if (withKeyUp)
    m_session->key(LOK_KEYEVENT_KEYUP, charCode, keyCode);
  if (runBarrier)
    return barrier(barrierTimeoutMs, errorOut);
  return true;
}

bool WorkerSessionHarness::hasCommandReceipt(const QSignalSpy &commandResults,
                                             const QString &commandName,
                                             int fromIndex,
                                             QJsonObject *matchedObject) {
  for (int i = fromIndex; i < commandResults.size(); ++i) {
    const QJsonObject obj =
        QJsonDocument::fromJson(commandResults[i][0].toByteArray()).object();
    if (obj.value(QStringLiteral("commandName")).toString() == commandName) {
      if (matchedObject)
        *matchedObject = obj;
      return true;
    }
  }
  return false;
}

bool WorkerSessionHarness::waitForReceipt(QSignalSpy &commandResults,
                                          const QString &commandName,
                                          int fromIndex, int timeoutMs,
                                          QJsonObject *matchedObject) {
  return waitUntil(timeoutMs, [&] {
    return hasCommandReceipt(commandResults, commandName, fromIndex,
                             matchedObject);
  });
}

void WorkerSessionHarness::reset() {
  m_commands.reset();
  m_session.reset();
  m_commandStates.clear();
  m_ownedDocumentPath.clear();
}

} // namespace lm::test
