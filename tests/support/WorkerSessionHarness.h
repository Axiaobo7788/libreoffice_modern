#pragma once

#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/RuntimeConfig.h"

#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QObject>
#include <QSignalSpy>
#include <QString>
#include <QTemporaryDir>
#include <QUrl>
#include <memory>

namespace lm::test {

// Captures QDesktopServices external URL invocations in-process during tests.
class ExternalUrlCapture : public QObject {
  Q_OBJECT
public:
  explicit ExternalUrlCapture(QObject *parent = nullptr);
  QList<QUrl> urls;
  Q_INVOKABLE void capture(const QUrl &url);
};

// RAII scope guard for QDesktopServices::setUrlHandler / unsetUrlHandler.
class ScopedExternalUrlHandler {
public:
  ScopedExternalUrlHandler(const QString &scheme, ExternalUrlCapture *capture);
  ~ScopedExternalUrlHandler();
  ScopedExternalUrlHandler(const ScopedExternalUrlHandler &) = delete;
  ScopedExternalUrlHandler &operator=(const ScopedExternalUrlHandler &) = delete;

private:
  QString m_scheme;
  bool m_active = false;
};

// Generic worker/session test harness: private profile under QTemporaryDir,
// DocumentSession + CommandRegistry lifecycle, barrier, key, and JSON receipt
// waiting. Contains no domain-specific semantic assertions.
class WorkerSessionHarness : public QObject {
  Q_OBJECT
public:
  explicit WorkerSessionHarness(QObject *parent = nullptr);
  ~WorkerSessionHarness() override;

  bool isValid() const;
  QString workPath() const;
  QString ownedDocumentPath() const;
  lm::DocumentSession *session() const;
  lm::CommandRegistry *commands() const;
  const QMap<QString, QString> &commandStates() const;
  void clearCommandStates();

  bool createEmptySession(const QString &caseTag = {},
                          QString *errorOut = nullptr);

  bool openOwnedDocument(const QString &fixtureName,
                         const QString &caseTag = {},
                         int timeoutMs = 20000,
                         QString *errorOut = nullptr,
                         const QString &ownedFileName = {});

  bool barrier(int timeoutMs = 10000, QString *errorOut = nullptr);

  bool sendKey(int keyCode, int charCode = 0, bool withKeyUp = false,
               bool runBarrier = true, int barrierTimeoutMs = 10000,
               QString *errorOut = nullptr);

  static bool hasCommandReceipt(const QSignalSpy &commandResults,
                                const QString &commandName, int fromIndex = 0,
                                QJsonObject *matchedObject = nullptr);

  static bool waitForReceipt(QSignalSpy &commandResults,
                             const QString &commandName, int fromIndex = 0,
                             int timeoutMs = 10000,
                             QJsonObject *matchedObject = nullptr);

  void reset();

private:
  QTemporaryDir m_work;
  std::unique_ptr<lm::DocumentSession> m_session;
  std::unique_ptr<lm::CommandRegistry> m_commands;
  QMap<QString, QString> m_commandStates;
  QString m_ownedDocumentPath;
  int m_sequence = 0;
};

} // namespace lm::test
