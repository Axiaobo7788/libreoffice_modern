#pragma once
#include <QJsonObject>
#include <QStringList>
namespace lm {
class RuntimeManifest {
public:
  static constexpr auto validatedBuild =
      "861effc5289d539f15c4c18d1ba8579ffd78728b";
  static constexpr auto validatedReleaseBuild =
      "8ca8d55c161d602844f5428fa4b58097424e324e";
  static bool isValidatedBuild(const QString &buildId);
  static QString validateEngineContract(const QJsonObject &manifest);
  static QString verify(const QString &root, bool required);
  static QString validateLoadedLibraries(const QString &root,
                                         QStringList *paths = nullptr);
  static QString validateLoadedLibraryMaps(const QString &root,
                                           const QByteArray &mapsData,
                                           QStringList *paths = nullptr);
  static QString validateVersion(const QByteArray &version);
};
} // namespace lm
