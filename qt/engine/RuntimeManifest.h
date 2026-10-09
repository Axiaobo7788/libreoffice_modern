#pragma once
#include <QJsonObject>
#include <QStringList>
namespace lm {
class RuntimeManifest {
public:
  static constexpr auto validatedBuild =
      "f48bd21eb74b0791477f054da186b072e103d642";
  static QString verify(const QString &root, bool required);
  static QString validateLoadedLibraries(const QString &root,
                                         QStringList *paths = nullptr);
  static QString validateVersion(const QByteArray &version);
};
} // namespace lm
