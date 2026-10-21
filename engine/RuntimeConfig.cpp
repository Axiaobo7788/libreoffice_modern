#include "RuntimeConfig.h"
#include "RuntimeManifest.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>
namespace lm {
namespace {
constexpr auto expectedDictionarySha256 =
    "39ed13f5bd7ea1701836a8f3385ef13b3f628ba6c977b2a7fc2b00ecd48992d8";
QString resolvedPath(const QString &path) {
  auto current = QDir(path).absolutePath();
  QStringList tail;
  while (!QFileInfo::exists(current)) {
    const auto info = QFileInfo(current);
    tail.prepend(info.fileName());
    const auto parent = info.absolutePath();
    if (parent == current)
      break;
    current = parent;
  }
  const auto canonical = QFileInfo(current).canonicalFilePath();
  return QDir::cleanPath((canonical.isEmpty() ? current : canonical) +
                         (tail.isEmpty() ? QString() : "/" + tail.join('/')));
}
} // namespace
RuntimeConfig RuntimeConfig::discover(const QString &explicitRoot,
                                      bool allowSystem) {
  RuntimeConfig c;
  c.root = explicitRoot.isEmpty() ? qEnvironmentVariable("LM_LO_RUNTIME")
                                  : explicitRoot;
  if (c.root.isEmpty()) {
    c.root = QCoreApplication::applicationDirPath() + "/runtime/libreoffice";
    c.requireManifest = true;
    if (!QFileInfo::exists(c.root) && allowSystem) {
      c.root = "/usr/lib/libreoffice";
      c.systemFallback = true;
      c.requireManifest = false;
    }
  }
  c.root = QDir(c.root).absolutePath();
  c.requireManifest |=
      qEnvironmentVariableIntValue("LM_RUNTIME_REQUIRE_MANIFEST") != 0;
  c.profile = qEnvironmentVariable("LM_LO_PROFILE");
  if (c.profile.isEmpty())
    c.profile =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
        "/lok-profile";
  c.profile = QDir(c.profile).absolutePath();
  c.dictionaryExtension =
      qEnvironmentVariable("LM_LO_DICTIONARY_EXTENSION");
  if (c.dictionaryExtension.isEmpty()) {
    const auto bundled = c.root +
        "/share/extensions/lm-english-dictionaries-2025.04.01.oxt";
    if (QFileInfo::exists(bundled))
      c.dictionaryExtension = bundled;
  }
  if (!c.dictionaryExtension.isEmpty())
    c.dictionaryExtension = QDir::cleanPath(
        QFileInfo(c.dictionaryExtension).absoluteFilePath());
  return c;
}
QString RuntimeConfig::validate() const {
  for (auto file : {"program/libsofficeapp.so", "program/fundamentalrc",
                    "program/bootstraprc", "program/services.rdb",
                    "program/types.rdb", "share"})
    if (!QFileInfo::exists(root + '/' + file))
      return QString("Runtime incomplete: %1").arg(file);
  // A relocated XDG config directory does not make the user's existing
  // default LibreOffice profile safe for an embedded helper to reuse.
  const QStringList personalLocations{
      QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
          "/libreoffice",
      QDir::homePath() + "/.config/libreoffice"};
  const auto target = resolvedPath(profile);
  const auto runtimeRoot = resolvedPath(root);
  for (const auto &personal : personalLocations) {
    const auto personalRoot = resolvedPath(personal);
    if (target == personalRoot || target.startsWith(personalRoot + '/'))
      return "Personal LibreOffice profile is forbidden";
  }
  if (target == runtimeRoot || target.startsWith(runtimeRoot + '/'))
    return "Profile must be outside the runtime";
  if (!dictionaryExtension.isEmpty()) {
    const QFileInfo info(dictionaryExtension);
    if (!info.isFile() || info.isSymLink() || info.size() <= 0 ||
        info.size() > 8 * 1024 * 1024)
      return "English dictionary extension is missing or unsafe";
    QFile file(info.filePath());
    if (!file.open(QIODevice::ReadOnly))
      return "English dictionary extension cannot be read";
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file) ||
        hash.result().toHex() != QByteArray(expectedDictionarySha256))
      return "English dictionary extension SHA256 mismatch";
  }
  return RuntimeManifest::verify(root, requireManifest);
}
void RuntimeConfig::configureEnvironment() const {
  qputenv("URE_BOOTSTRAP",
          QUrl::fromLocalFile(root + "/program/fundamentalrc").toEncoded());
  qputenv("SAL_USE_VCLPLUGIN", "svp");
  qputenv("SAL_DISABLE_OPENCL", "1");
  qputenv("VCL_HIDE_WINDOWS", "1");
  qputenv("OOO_DISABLE_RECOVERY", "1");
  qputenv("SAL_LOK_OPTIONS", "unipoll:compact_fonts");
  qputenv("LC_NUMERIC", "C");
  qunsetenv("LOK_ALLOWLIST_LANGUAGES");
  if (!dictionaryExtension.isEmpty())
    qputenv("LOK_ALLOWLIST_LANGUAGES", "en-US");
}
} // namespace lm
