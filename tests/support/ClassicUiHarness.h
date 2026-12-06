#pragma once

#include "commands/CommandRegistry.h"
#include "commands/CommandSearchModel.h"
#include "document/DocumentSession.h"
#include "models/RecentDocuments.h"
#include "models/StressModels.h"
#include "ui/UiLanguageController.h"

#include <QColor>
#include <QJsonArray>
#include <QList>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QString>
#include <QStringList>
#include <QTemporaryDir>
#include <QVariant>
#include <QVariantMap>
#include <memory>

namespace lm::test {

// Generic Classic QML shell bootstrap & interaction harness for UI tests.
// Owns Main.qml + DesignThemeHarness.qml + UiLanguageController + stress models
// and provides resetBetweenSlots() so split UI suites never leak state across
// test slots. Contains no domain-specific semantic assertions.
class ClassicUiHarness : public QObject {
  Q_OBJECT
public:
  explicit ClassicUiHarness(QObject *parent = nullptr);
  ~ClassicUiHarness() override;

  bool init(const QString &qmlDir = {},
            const QString &evidenceEnvVar = QStringLiteral("LM_DESIGN_EVIDENCE"),
            const QString &fallbackEvidenceDir = {},
            QString *errorOut = nullptr);

  // Restore clean default shell/window/session/locale state between slots:
  // closes open popups/dialogs, closes open document session, resets window
  // size to 1280x820 (Main.qml default), locale to "en", designMode=false,
  // developmentToolsVisible=true, and default Classic layout flags.
  bool resetBetweenSlots(QString *errorOut = nullptr);

  bool cleanup(bool writeReportOnCleanup = true,
               const QString &sourceCommit = {},
               const QString &scope = {},
               QString *errorOut = nullptr);

  bool configure(int skin, int density, bool dark, bool contrast,
                 const QString &language, int mode = 0,
                 QString *errorOut = nullptr);

  QQuickItem *findItem(const QString &name,
                       QQuickItem *parent = nullptr) const;
  bool clickItem(const QString &name, QString *errorOut = nullptr) const;
  bool pressRenderedButton(QQuickItem *button,
                           QString *errorOut = nullptr) const;
  bool revealToolbarRange(QQuickItem *first, QQuickItem *last,
                          QQuickItem *bar, QString *errorOut = nullptr) const;
  bool revealToolbarButton(QQuickItem *button, QQuickItem *bar,
                           QString *errorOut = nullptr) const;
  QQuickItem *visibleFileNameField(QString *errorOut = nullptr) const;
  bool waitForFilePickerModel(QQuickItem *filename,
                              QString *errorOut = nullptr) const;
  QQuickItem *standardRoleButton(QQuickItem *parent, int role) const;
  bool checkLabels(QQuickItem *parent, QString *errorOut = nullptr) const;

  static QVariant scriptVariant(const QVariant &value);
  static QVariantMap toolbarEntry(QQuickItem *loader);
  static double contrastRatio(const QColor &a, const QColor &b);
  QList<QQuickItem *> toolbarEntries(QQuickItem *bar) const;
  QStringList toolbarSequence(const QString &barObjectName) const;

  bool captureSnapshot(const QString &name, bool preservePointer = false,
                       QQuickWindow *surface = nullptr,
                       QString *errorOut = nullptr);

  bool writeReport(const QString &sourceCommit = {},
                   const QString &scope = {},
                   QString *errorOut = nullptr,
                   qreal dprOverride = 0.0) const;

  QTemporaryDir &temporaryDir();
  lm::DocumentSession *session() const;
  lm::CommandRegistry *commands() const;
  lm::CommandSearchModel *searchModel() const;
  lm::RecentDocuments *recentDocuments() const;
  lm::UiLanguageController *uiLanguage() const;
  QQmlApplicationEngine *qmlEngine() const;
  QObject *theme() const;
  QQuickWindow *window() const;
  QString evidenceDir() const;
  const QStringList &warnings() const;
  void clearWarnings();
  int captureCount() const;
  const QJsonArray &captureMetadata() const;

private:
  void resetMembers();

  QTemporaryDir m_temporary;
  std::unique_ptr<lm::DocumentSession> m_session;
  std::unique_ptr<lm::CommandRegistry> m_commands;
  std::unique_ptr<lm::CommandSearchModel> m_search;
  std::unique_ptr<lm::RecentDocuments> m_recentDocuments;
  lm::StressTableModel m_table;
  lm::StressListModel m_styles{QStringLiteral("Style"), 50000};
  lm::StressListModel m_properties{QStringLiteral("Property"), 100000};
  lm::StressTreeModel m_navigator;
  std::unique_ptr<QQmlApplicationEngine> m_engine;
  std::unique_ptr<lm::UiLanguageController> m_uiLanguage;
  std::unique_ptr<QObject> m_theme;
  QQuickWindow *m_window = nullptr;
  QString m_evidence;
  QStringList m_warnings;
  int m_captures = 0;
  QJsonArray m_captureMetadata;
};

} // namespace lm::test
