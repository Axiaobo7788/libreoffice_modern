#include "RuntimeManifest.h"
#include "KitPairPin.h"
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
namespace {
bool isSha256(const QString &value) {
  if (value.size() != 64)
    return false;
  for (const auto c : value)
    if (!c.isDigit() && (c < QLatin1Char('a') || c > QLatin1Char('f')))
      return false;
  return true;
}
QString fileDigest(const QJsonObject &manifest, const QString &path) {
  QString result;
  for (const auto &entry : manifest.value("files").toArray()) {
    const auto item = entry.toObject();
    if (item.value("path").toString() != path)
      continue;
    if (!result.isEmpty())
      return {};
    result = item.value("sha256").toString();
  }
  return isSha256(result) ? result : QString();
}
QString headerDigest(const QJsonObject &manifest, const QString &path) {
  QString result;
  for (const auto &entry :
       manifest.value("headers").toObject().value("files").toArray()) {
    const auto item = entry.toObject();
    if (item.value("path").toString() != path)
      continue;
    if (!result.isEmpty())
      return {};
    result = item.value("sha256").toString();
  }
  return isSha256(result) ? result : QString();
}
} // namespace
bool RuntimeManifest::isValidatedBuild(const QString &buildId) {
  return buildId == QLatin1String(validatedBuild);
}
QString RuntimeManifest::validateVersion(const QByteArray &version) {
  // The helper verifies the pinned manifest before loading Kit.
  // Tarball builds have a present but empty BuildId, never an upstream Git ID.
  const auto o = QJsonDocument::fromJson(version).object();
  if (o.value("ProductName") != QJsonValue("LibreOfficeDev") ||
      o.value("ProductVersion") != QJsonValue("26.8") ||
      o.value("ProductExtension") != QJsonValue(".3.1") ||
      o.value("BuildId") != QJsonValue(""))
    return "Unexpected Kit version for the pinned Engine";
  return {};
}
QString RuntimeManifest::validateEngineContract(const QJsonObject &manifest) {
  const auto value = manifest.value("engineContract");
  if (!value.isObject())
    return "Engine contract is required";
  const auto contract = value.toObject();
  if (contract.value("schema").toInt() != 1 ||
      contract.value("id").toString() != QLatin1String(kitEngineContractId) ||
      contract.value("version").toString() !=
          QLatin1String(kitEngineContractVersion) ||
      contract.value("abi").toString() != QLatin1String(kitEngineContractAbi) ||
      contract.value("baseSourceCommit").toString() !=
          QLatin1String(validatedBuild))
    return "Engine contract identity mismatch";

  QHash<QString, QPair<int, QString>> capabilities;
  const auto entries = contract.value("capabilities").toArray();
  for (const auto &entry : entries) {
    if (!entry.isObject())
      return "Engine capability metadata is malformed";
    const auto capability = entry.toObject();
    const auto id = capability.value("id").toString();
    const auto version = capability.value("version").toInt();
    const auto binding = capability.value("binding").toString();
    if (id.isEmpty() || version <= 0 || binding.isEmpty() ||
        capabilities.contains(id))
      return "Engine capability metadata is malformed";
    capabilities.insert(id, {version, binding});
  }
  if (entries.size() != 5 || capabilities.size() != 5 ||
      capabilities.value("writer.character-state") !=
          qMakePair(2, QStringLiteral("characterStateGetter")) ||
      capabilities.value("writer.character-format-transaction") !=
          qMakePair(2, QStringLiteral("characterTransaction")) ||
      capabilities.value("writer.current-field-identity") !=
          qMakePair(1, QStringLiteral("currentFieldIdentity")) ||
      capabilities.value("writer.current-field-update") !=
          qMakePair(1, QStringLiteral("currentFieldUpdate")) ||
      capabilities.value("writer.visible-page-geometry") !=
          qMakePair(2, QStringLiteral("visiblePageGeometry")))
    return "Required Engine capabilities are missing or incompatible";

  const auto state = manifest.value("characterState").toObject();
  const auto getter = manifest.value("characterStateGetter").toObject();
  const auto transaction = manifest.value("characterTransaction").toObject();
  const auto stateSource = state.value("source").toString();
  const auto writerDigest = fileDigest(manifest, "program/libswlo.so");
  if (state.isEmpty() || !isSha256(stateSource) || writerDigest.isEmpty() ||
      stateSource != QLatin1String(kitCharacterStateSource) ||
      state.value("core").toString() != QLatin1String(kitCharacterStatePatch) ||
      state.value("scriptCore").toString() !=
          QLatin1String(kitScriptCharacterStatePatch) ||
      state.value("library").toString() != writerDigest)
    return "Writer character-state capability binding mismatch";

  const auto header = headerDigest(
      manifest, "LibreOfficeKit/LibreOfficeKit.h");
  const auto getterLibraries = getter.value("libraries").toObject();
  const QHash<QString, QString> expectedGetterLibraries{
      {"office", fileDigest(manifest, "program/libsofficeapp.so")},
      {"writer", writerDigest},
      {"vcl", fileDigest(manifest, "program/libvcllo.so")}};
  if (getter.isEmpty() || header.isEmpty() ||
      getter.value("core").toString() !=
          QLatin1String(kitCharacterStateGetterPatch) ||
      getter.value("source").toString() != stateSource ||
      getter.value("header").toString() != header ||
      getterLibraries.size() != expectedGetterLibraries.size())
    return "Writer character-state getter binding mismatch";
  for (auto it = expectedGetterLibraries.cbegin();
       it != expectedGetterLibraries.cend(); ++it)
    if (it.value().isEmpty() ||
        getterLibraries.value(it.key()).toString() != it.value())
      return "Writer character-state getter binding mismatch";

  const auto libraries = transaction.value("libraries").toObject();
  const QHash<QString, QString> expectedLibraries{
      {"office", fileDigest(manifest, "program/libsofficeapp.so")},
      {"writer", writerDigest},
      {"vcl", fileDigest(manifest, "program/libvcllo.so")},
      {"sfx", fileDigest(manifest, "program/libsfxlo.so")}};
  if (transaction.isEmpty() || header.isEmpty() ||
      transaction.value("core").toString() !=
          QLatin1String(kitCharacterTransactionPatch) ||
      transaction.value("receiptCore").toString() !=
          QLatin1String(kitCharacterTransactionReceiptPatch) ||
      transaction.value("header").toString() !=
          QLatin1String(kitCharacterTransactionHeader) ||
      transaction.value("header").toString() != header ||
      transaction.value("source").toString() != stateSource ||
      libraries.size() != expectedLibraries.size())
    return "Writer character-transaction capability binding mismatch";
  for (auto it = expectedLibraries.cbegin(); it != expectedLibraries.cend();
       ++it)
    if (it.value().isEmpty() || libraries.value(it.key()).toString() != it.value())
      return "Writer character-transaction capability binding mismatch";

  const auto field = manifest.value("currentFieldIdentity").toObject();
  const auto fieldLibraries = field.value("libraries").toObject();
  if (field.isEmpty() ||
      field.value("core").toString() !=
          QLatin1String(kitCurrentFieldIdentityPatch) ||
      field.value("source").toString() != stateSource ||
      field.value("header").toString() !=
          QLatin1String(kitCurrentFieldIdentityHeader) ||
      field.value("header").toString() != header ||
      fieldLibraries.size() != expectedGetterLibraries.size())
    return "Writer current-field identity binding mismatch";
  for (auto it = expectedGetterLibraries.cbegin();
       it != expectedGetterLibraries.cend(); ++it)
    if (it.value().isEmpty() ||
        fieldLibraries.value(it.key()).toString() != it.value())
      return "Writer current-field identity binding mismatch";

  const auto update = manifest.value("currentFieldUpdate").toObject();
  const auto updateLibraries = update.value("libraries").toObject();
  if (update.isEmpty() ||
      update.value("core").toString() !=
          QLatin1String(kitCurrentFieldUpdatePatch) ||
      update.value("source").toString() != stateSource ||
      update.value("header").toString() !=
          QLatin1String(kitCurrentFieldUpdateHeader) ||
      update.value("header").toString() != header ||
      updateLibraries.size() != expectedGetterLibraries.size())
    return "Writer current-field update binding mismatch";
  for (auto it = expectedGetterLibraries.cbegin();
       it != expectedGetterLibraries.cend(); ++it)
    if (it.value().isEmpty() ||
        updateLibraries.value(it.key()).toString() != it.value())
      return "Writer current-field update binding mismatch";
  if (update.value("identityCore").toString() !=
          QLatin1String(kitCurrentFieldIdentityPatch) ||
      update.value("identityHeader").toString() !=
          QLatin1String(kitCurrentFieldIdentityHeader))
    return "Writer current-field update prerequisite mismatch";

  const auto geometry = manifest.value("visiblePageGeometry").toObject();
  const auto geometryLibraries = geometry.value("libraries").toObject();
  if (geometry.isEmpty() ||
      geometry.value("core").toString() !=
          QLatin1String(kitVisiblePageGeometryPatch) ||
      geometry.value("rulerCore").toString() !=
          QLatin1String(kitVisiblePageRulerPatch) ||
      geometry.value("source").toString() != stateSource ||
      geometry.value("header").toString() !=
          QLatin1String(kitVisiblePageGeometryHeader) ||
      geometry.value("header").toString() != header ||
      geometryLibraries.size() != expectedGetterLibraries.size())
    return "Writer visible-page geometry binding mismatch";
  for (auto it = expectedGetterLibraries.cbegin();
       it != expectedGetterLibraries.cend(); ++it)
    if (it.value().isEmpty() ||
        geometryLibraries.value(it.key()).toString() != it.value())
      return "Writer visible-page geometry binding mismatch";

  return {};
}
QString RuntimeManifest::verify(const QString &root, bool /*required*/) {
  const QFileInfo manifestInfo(root + "/manifest.json");
  if (manifestInfo.isSymLink())
    return "Runtime manifest cannot be a symlink";
  if (!manifestInfo.exists())
    return "Pinned Kit manifest required";
  if (!manifestInfo.isFile())
    return "Runtime manifest cannot be read";
  QFile f(root + "/manifest.json");
  if (!f.open(QIODevice::ReadOnly))
    return "Runtime manifest cannot be read";
  const auto bytes = f.readAll();
  if (QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex() != kitManifestPin)
    return "Kit manifest pin mismatch";
  if (const auto error = validateEngineContract(QJsonDocument::fromJson(bytes).object());
      !error.isEmpty())
    return error;
  return verifyInventory(root, bytes);
}

QString RuntimeManifest::verifyInventory(const QString &root,
                                         const QByteArray &bytes) {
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
