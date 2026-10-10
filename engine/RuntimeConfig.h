#pragma once
#include <QString>
namespace lm {
struct RuntimeConfig {
  QString root;
  QString profile;
  bool systemFallback = false;
  bool requireManifest = false;
  static RuntimeConfig discover(const QString &explicitRoot = {},
                                bool allowSystem = false);
  QString validate() const;
  void configureEnvironment() const;
};
} // namespace lm
