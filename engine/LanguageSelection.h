#pragma once
#include <QString>

namespace lm {
inline bool isLanguageScope(const QString &scope) {
  return scope == "Current" || scope == "Paragraph" || scope == "Default";
}

inline QString languageStatusForName(const QString &name) {
  if (name == "English (USA)")
    return "English (USA);en-US";
  if (name == "French (France)")
    return "French (France);fr-FR";
  if (name == "Chinese (simplified)")
    return "Chinese (simplified);zh-CN";
  return {};
}

inline bool isBoundedLanguageName(const QString &name) {
  return !languageStatusForName(name).isEmpty();
}

inline QString languageArgument(const QString &scope, const QString &name) {
  return isLanguageScope(scope) && isBoundedLanguageName(name)
      ? scope + '_' + name
      : QString();
}

inline bool isBoundedLanguageStatus(const QString &status) {
  if (status == "*")
    return true;
  if (status.isEmpty() || status.size() > 128)
    return false;
  for (const auto character : status) {
    const auto code = character.unicode();
    if (code < 0x20 || (code >= 0x7f && code <= 0x9f))
      return false;
  }
  const auto separator = status.lastIndexOf(';');
  return separator > 0 && separator + 1 < status.size();
}
} // namespace lm
