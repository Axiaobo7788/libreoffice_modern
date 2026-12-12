#pragma once
#include <QJsonObject>
#include <QStringList>
namespace lm {
class RuntimeManifest {
public:
#ifdef LM_STOCK_LOK26
  static constexpr auto validatedBuild =
      "861effc5289d539f15c4c18d1ba8579ffd78728b";
  static constexpr auto validatedReleaseBuild = validatedBuild;
  static QString verifyStockInstallation(const QString &root);
#else
  static constexpr auto validatedBuild =
      "f48bd21eb74b0791477f054da186b072e103d642";
  static constexpr auto validatedReleaseBuild =
      "8ca8d55c161d602844f5428fa4b58097424e324e";
#endif
  static bool isValidatedBuild(const QString &buildId);
  static QString verify(const QString &root, bool required);
  static QString validateLoadedLibraries(const QString &root,
                                         QStringList *paths = nullptr);
  static QString validateLoadedLibraryMaps(const QString &root,
                                           const QByteArray &mapsData,
                                           QStringList *paths = nullptr);
  static QString validateVersion(const QByteArray &version);
};
} // namespace lm
