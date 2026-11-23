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
  Q_PROPERTY(bool simplifiedChinese READ simplifiedChinese NOTIFY localeChanged)

public:
  explicit UiLanguageController(QQmlEngine *engine, QObject *parent = nullptr);
  ~UiLanguageController() override;

  QString locale() const;
  bool simplifiedChinese() const;
  void restorePreference();
  Q_INVOKABLE bool savePreference(const QString &locale);
  Q_INVOKABLE bool setLocale(const QString &requestedLocale);
  Q_INVOKABLE bool toggleLocale();

signals:
  void localeChanged();

private:
  void applyEnglishFallback();

  QPointer<QQmlEngine> engine_;
  std::unique_ptr<QTranslator> translator_;
  QString locale_ = QStringLiteral("en");
};

} // namespace lm
