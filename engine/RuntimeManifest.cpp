#include "RuntimeManifest.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QSysInfo>
namespace lm {
bool RuntimeManifest::isValidatedBuild(const QString &buildId) {
  return buildId == QLatin1String(validatedBuild) ||
         buildId == QLatin1String(validatedReleaseBuild);
}
QString RuntimeManifest::validateVersion(const QByteArray &version) {
  const auto o = QJsonDocument::fromJson(version).object();
#ifdef LM_STOCK_LOK26
  if (!isValidatedBuild(o.value("BuildId").toString()) ||
      o.value("ProductVersion").toString() != "26.8" ||
      o.value("ProductExtension").toString() != ".3.1")
    return "LOK ABI incompatible: expected TDF 26.8.3.1 / 861effc5";
#else
  if (!isValidatedBuild(o.value("BuildId").toString()) ||
      o.value("ProductVersion").toString() != "25.8")
    return "LOK ABI incompatible: this helper is built for LibreOffice "
           "25.8.3.2 commits 8ca8d55c or f48bd21 only; runtime requires its "
           "matching helper/headers";
#endif
  return {};
}
#ifdef LM_STOCK_LOK26
QString RuntimeManifest::verifyStockInstallation(const QString &root) {
  // Even an explicit development path must be a verified, merged stock
  // installation. Never infer ABI compatibility from the host version.
  if (const auto error = verify(root, true); !error.isEmpty())
    return error;
  QFile file(root + "/manifest.json");
  if (!file.open(QIODevice::ReadOnly))
    return "Stock runtime manifest unreadable";
  const auto manifest = QJsonDocument::fromJson(file.readAll()).object();
  if (manifest.value("version").toString() != "26.8.3.1" ||
      manifest.value("sourceTag").toString() != "libreoffice-26.8.3.1" ||
      !isValidatedBuild(manifest.value("headers").toObject().value("sourceCommit").toString()) ||
      QFileInfo::exists(root + "/program/libsofficeapp.so"))
    return "Stock runtime version, headers or layout mismatch";
  bool pinned = false;
  for (const auto entry : manifest.value("files").toArray()) {
    const auto item = entry.toObject();
    if (item.value("path").toString() == "program/libmergedlo.so")
      pinned = item.value("sha256").toString() ==
          "c26bba443113346b1116cae5db5eebe6552e29799f74bd5f8866b2e3cacfa5d7";
  }
  QFile version(root + "/program/versionrc");
  if (!pinned || !version.open(QIODevice::ReadOnly))
    return "Stock runtime Core or versionrc mismatch";
  bool seen = false;
  bool versionSection = false;
  while (!version.atEnd()) {
    const auto line = version.readLine().trimmed();
    if (line.startsWith('['))
      versionSection = line == "[Version]";
    if (line.toLower().split('=').first().trimmed() != "buildid")
      continue;
    if (!versionSection || seen || line != QByteArray("buildid=") + validatedBuild)
      return "Stock runtime buildid mismatch";
    seen = true;
  }
  return seen ? QString() : QStringLiteral("Stock runtime buildid missing");
}
#endif
QString RuntimeManifest::verify(const QString &root, bool required) {
  const QFileInfo manifestInfo(root + "/manifest.json");
  if (manifestInfo.isSymLink())
    return "Runtime manifest cannot be a symlink";
  if (!manifestInfo.exists())
    return required ? "Bundled runtime manifest is required" : QString();
  if (!manifestInfo.isFile())
    return "Runtime manifest cannot be read";
  QFile f(root + "/manifest.json");
  if (!f.open(QIODevice::ReadOnly))
    return "Runtime manifest cannot be read";
  const auto bytes = f.readAll();
  const auto o = QJsonDocument::fromJson(bytes).object();
  if (o.value("schema").toInt() != 1 ||
      o.value("architecture").toString() !=
          QSysInfo::currentCpuArchitecture() ||
      !isValidatedBuild(o.value("sourceCommit").toString()) ||
      o.value("files").toArray().isEmpty())
    return "Runtime manifest schema/architecture/validated Core commit "
           "mismatch";
  // Hash once per immutable installation per process, before loading native
  // code. Manifest changes invalidate this cache. Writable live-install changes
  // are unsupported; staging verification checks the complete directory again.
  static QHash<QString, QByteArray> verified;
  static QMutex mutex;
  const QMutexLocker lock(&mutex);
  const QFileInfo rootInfo(root);
  const auto canonical =
      rootInfo.isDir() ? rootInfo.canonicalFilePath() : QString();
  if (canonical.isEmpty() || canonical == "/")
    return "Runtime root directory is missing";
  const auto cacheKey =
      canonical + ':' +
      QString::fromLatin1(
          QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
  QCryptographicHash fingerprint(QCryptographicHash::Sha256);
  QSet<QString> listed;
  for (const auto &entry : o.value("files").toArray()) {
    const auto relative = entry.toObject().value("path").toString();
    if (relative.isEmpty() || QDir::isAbsolutePath(relative) ||
        relative.split('/').contains("..") || listed.contains(relative))
      return "Unsafe or duplicate runtime manifest path";
    listed.insert(relative);
    const auto info = QFileInfo(root + '/' + relative);
    if (!info.isFile() || !info.canonicalFilePath().startsWith(canonical + '/'))
      return "Runtime file is missing or escapes installation: " + relative;
    fingerprint.addData(info.canonicalFilePath().toUtf8());
    fingerprint.addData(QByteArray::number(info.size()));
    fingerprint.addData(
        QByteArray::number(info.lastModified().toMSecsSinceEpoch()));
  }
  if (!listed.contains("program/libsofficeapp.so") &&
      !listed.contains("program/libmergedlo.so"))
    return "Runtime manifest missing core LibreOffice library";
  for (const auto *lib :
       {"program/libsofficeapp.so", "program/libmergedlo.so"}) {
    const QFileInfo coreInfo(canonical + '/' + QString::fromLatin1(lib));
    if ((coreInfo.exists() || coreInfo.isSymLink()) &&
        (coreInfo.isSymLink() || !coreInfo.isFile() || coreInfo.isDir() ||
         coreInfo.canonicalFilePath().isEmpty() ||
         !coreInfo.canonicalFilePath().startsWith(canonical + "/program/")))
      return QString("Runtime incomplete: %1").arg(QString::fromLatin1(lib));
  }
  // Check additions and symlink escapes even when the immutable files' hashes
  // are cached. Hidden files participate in the same complete inventory.
  QDirIterator iterator(root,
                        QDir::AllEntries | QDir::Hidden | QDir::System |
                            QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
  while (iterator.hasNext()) {
    const auto path = iterator.next();
    const QFileInfo info(path);
    const auto relative = QDir(root).relativeFilePath(path);
    if (info.isDir()) {
      if (info.isSymLink())
        return "Runtime directory symlink is unsupported: " + relative;
      continue;
    }
    if (relative != "manifest.json" && !listed.contains(relative))
      return "Unmanifested runtime file: " + relative;
  }
  const auto metadata = fingerprint.result();
  if (verified.value(cacheKey) == metadata)
    return {};
  for (const auto &entry : o.value("files").toArray()) {
    const auto item = entry.toObject();
    const auto relative = item.value("path").toString();
    const QFileInfo info(root + '/' + relative);
    QFile file(info.filePath());
    if (!file.open(QIODevice::ReadOnly))
      return "Cannot read runtime file: " + relative;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file) || QString::fromLatin1(hash.result().toHex()) !=
                                    item.value("sha256").toString())
      return "Runtime SHA256 mismatch: " + relative;
  }
  verified.insert(cacheKey, metadata);
  return {};
}
QString RuntimeManifest::validateLoadedLibraryMaps(const QString &root,
                                                   const QByteArray &mapsData,
                                                   QStringList *paths) {
  const QFileInfo rootInfo(root);
  const auto canonicalRoot =
      rootInfo.isDir() ? rootInfo.canonicalFilePath() : QString();
  const QFileInfo programInfo(root + "/program");
  const auto programDir =
      (!canonicalRoot.isEmpty() && canonicalRoot != "/" &&
       !programInfo.isSymLink() && programInfo.isDir())
          ? programInfo.canonicalFilePath()
          : QString();
  if (programDir.isEmpty() || programDir != canonicalRoot + "/program")
    return "Runtime program directory is missing";
  const auto base = programDir + '/';
  QSet<QString> found;
  for (const auto &line : mapsData.split('\n')) {
    const auto slash = line.indexOf('/');
    if (slash < 0)
      continue;
    const auto path = QString::fromUtf8(line.mid(slash)).trimmed();
    const auto name = QFileInfo(path).fileName();
    const bool internal =
        name.contains("lo.so") || name.startsWith("libuno_") ||
        name.startsWith("libsofficeapp") || name.startsWith("libmergedlo") ||
        name.startsWith("libvclplug_");
    if (!internal)
      continue;
    if (!QFileInfo(path).canonicalFilePath().startsWith(base))
      return "Mixed LibreOffice internal library: " + path;
    found.insert(path);
  }
  if (paths)
    *paths = found.values();
  if (found.isEmpty())
    return "No LibreOffice library mapping found";
  return {};
}
QString RuntimeManifest::validateLoadedLibraries(const QString &root,
                                                 QStringList *paths) {
#ifdef Q_OS_LINUX
  QFile maps("/proc/self/maps");
  if (!maps.open(QIODevice::ReadOnly))
    return "Cannot audit actual runtime library mappings";
  return validateLoadedLibraryMaps(root, maps.readAll(), paths);
#else
  Q_UNUSED(root)
  Q_UNUSED(paths)
  // Platform loader audits must be implemented before non-Linux release.
  return {};
#endif
}
} // namespace lm
