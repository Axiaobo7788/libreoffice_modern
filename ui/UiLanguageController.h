#pragma once

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTranslator>
#include <memory>

class QQmlEngine;

namespace lm {

class UiLanguageController final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString locale READ locale NOTIFY localeChanged)

public:
  explicit UiLanguageController(QQmlEngine *engine, QObject *parent = nullptr);
  ~UiLanguageController() override;

  QString locale() const;
  Q_INVOKABLE bool setLocale(const QString &requestedLocale);

signals:
  void localeChanged();

private:
  void applyEnglishFallback();

  QPointer<QQmlEngine> engine_;
  std::unique_ptr<QTranslator> translator_;
  QString locale_ = QStringLiteral("en");
};

} // namespace lm
