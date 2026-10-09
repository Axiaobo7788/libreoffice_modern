#include "RuntimeConfig.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
namespace lm {
RuntimeConfig RuntimeConfig::discover(const QString &explicitRoot,
                                      bool allowSystem) {
  RuntimeConfig c;
  c.root = explicitRoot.isEmpty() ? qEnvironmentVariable("LM_LO_RUNTIME")
                                  : explicitRoot;
  if (c.root.isEmpty()) {
    c.root = QCoreApplication::applicationDirPath() + "/runtime/libreoffice";
    if (!QFileInfo::exists(c.root) && allowSystem) {
      c.root = "/usr/lib/libreoffice";
      c.systemFallback = true;
    }
  }
  c.root = QDir(c.root).absolutePath();
  c.profile = qEnvironmentVariable("LM_LO_PROFILE");
  if (c.profile.isEmpty())
    c.profile =
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) +
        "/lok-profile";
  c.profile = QDir(c.profile).absolutePath();
  return c;
}
QString RuntimeConfig::validate() const {
  for (auto file : {"program/libsofficeapp.so", "program/fundamentalrc",
                    "program/bootstraprc", "program/services.rdb",
                    "program/types.rdb", "share"})
    if (!QFileInfo::exists(root + '/' + file))
      return QString("Runtime incomplete: %1").arg(file);
  const QString personal =
      QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
      "/libreoffice";
  const QString canonical = QFileInfo(profile).canonicalFilePath();
  const QString target = canonical.isEmpty() ? profile : canonical;
  if (target == personal || target.startsWith(personal + '/'))
    return "Personal LibreOffice profile is forbidden";
  if (target == root || target.startsWith(root + '/'))
    return "Profile must be outside the runtime";
  return {};
}
void RuntimeConfig::configureEnvironment() const {
  qputenv(
      "URE_BOOTSTRAP",
      ("vnd.sun.star.pathname:" + root + "/program/fundamentalrc").toUtf8());
  qputenv("SAL_USE_VCLPLUGIN", "svp");
  qputenv("VCL_HIDE_WINDOWS", "1");
  qputenv("OOO_DISABLE_RECOVERY", "1");
  qputenv("SAL_LOK_OPTIONS",
          ""); // Standard Kit event loop, not external unipoll.
  qputenv("LC_NUMERIC", "C");
}
} // namespace lm
