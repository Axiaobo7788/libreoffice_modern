#include "ui/UiLanguageController.h"

#include <QCoreApplication>
#include <QQmlEngine>
#include <QSettings>

namespace lm {

UiLanguageController::UiLanguageController(QQmlEngine *engine, QObject *parent)
    : QObject(parent), engine_(engine) {
  if (engine_)
    engine_->setUiLanguage(locale_);
}

UiLanguageController::~UiLanguageController() {
  if (translator_)
    QCoreApplication::removeTranslator(translator_.get());
}

QString UiLanguageController::locale() const { return locale_; }

bool UiLanguageController::simplifiedChinese() const {
  return locale_ == QStringLiteral("zh_CN") && translator_;
}

void UiLanguageController::restorePreference() {
  const QSettings settings;
  setLocale(settings.value(QStringLiteral("interface/locale"),
                           QStringLiteral("en")).toString());
}

bool UiLanguageController::savePreference(const QString &locale) {
  if (locale != QStringLiteral("en") && locale != QStringLiteral("zh_CN"))
    return false;
  const auto previous = locale_;
  if (locale != previous && !setLocale(locale))
    return false;
  QSettings settings;
  settings.setValue(QStringLiteral("interface/locale"), locale_);
  settings.sync();
  if (settings.status() == QSettings::NoError)
    return true;
  if (locale_ != previous)
    setLocale(previous);
  return false;
}

void UiLanguageController::applyEnglishFallback() {
  if (translator_)
    QCoreApplication::removeTranslator(translator_.get());
  translator_.reset();
  locale_ = QStringLiteral("en");
  if (engine_) {
    engine_->setUiLanguage(locale_);
    engine_->retranslate();
  }
  emit localeChanged();
}

bool UiLanguageController::setLocale(const QString &requestedLocale) {
  const auto normalized = requestedLocale.trimmed().replace('-', '_');
  if (normalized.compare(QStringLiteral("en"), Qt::CaseInsensitive) == 0 ||
      normalized.compare(QStringLiteral("en_US"), Qt::CaseInsensitive) == 0 ||
      normalized.compare(QStringLiteral("en_GB"), Qt::CaseInsensitive) == 0) {
    if (locale_ == QStringLiteral("en") && !translator_)
      return true;
    applyEnglishFallback();
    return true;
  }

  if (normalized.compare(QStringLiteral("zh"), Qt::CaseInsensitive) != 0 &&
      normalized.compare(QStringLiteral("zh_CN"), Qt::CaseInsensitive) != 0) {
    if (locale_ != QStringLiteral("en") || translator_)
      applyEnglishFallback();
    return false;
  }

  auto candidate = std::make_unique<QTranslator>();
  if (!candidate->load(QStringLiteral(":/i18n/libreoffice_modern_zh_CN.qm"))) {
    applyEnglishFallback();
    return false;
  }
  if (translator_)
    QCoreApplication::removeTranslator(translator_.get());
  translator_ = std::move(candidate);
  if (!QCoreApplication::installTranslator(translator_.get())) {
    applyEnglishFallback();
    return false;
  }
  locale_ = QStringLiteral("zh_CN");
  if (engine_) {
    engine_->setUiLanguage(locale_);
    engine_->retranslate();
  }
  emit localeChanged();
  return true;
}

bool UiLanguageController::toggleLocale() {
  return setLocale(simplifiedChinese() ? QStringLiteral("en")
                                       : QStringLiteral("zh_CN"));
}

} // namespace lm
