#include "DictionaryProfileProvisioner.h"
#include "engine/RuntimeConfig.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QUrl>

namespace lm {
namespace {
constexpr auto expectedSha256 =
    "39ed13f5bd7ea1701836a8f3385ef13b3f628ba6c977b2a7fc2b00ecd48992d8";
constexpr auto extensionIdentifier =
    "org.openoffice.en.hunspell.dictionaries";
constexpr auto extensionVersion = "2025.04.01";

QByteArray boundedOutput(QProcess &process) {
  return process.readAll().left(4096).trimmed();
}

QString runUnopkg(const RuntimeConfig &config, const QStringList &arguments,
                  QByteArray *output) {
  // Call the binary directly. The public shell wrapper invokes javaldx before
  // unopkg and the pinned runtime's bootstraprc points its default profile at
  // $ORIGIN/../user. javaldx can therefore write into the immutable runtime
  // even when unopkg itself receives a private UserInstallation override.
  const auto program = config.root + "/program/unopkg.bin";
  if (!QFileInfo(program).isExecutable())
    return "LibreOffice dictionary installer is unavailable";

  QProcess process;
  auto environment = QProcessEnvironment::systemEnvironment();
  const auto isolated = QDir(config.profile).filePath("provisioning/environment");
  for (const auto &name : {"home", "config", "data", "cache", "runtime"})
    if (!QDir().mkpath(QDir(isolated).filePath(name)))
      return "Cannot create isolated dictionary installer environment";
  environment.insert("HOME", QDir(isolated).filePath("home"));
  environment.insert("XDG_CONFIG_HOME", QDir(isolated).filePath("config"));
  environment.insert("XDG_DATA_HOME", QDir(isolated).filePath("data"));
  environment.insert("XDG_CACHE_HOME", QDir(isolated).filePath("cache"));
  environment.insert("XDG_RUNTIME_DIR", QDir(isolated).filePath("runtime"));
  environment.insert("LANG", "C");
  environment.insert("LC_ALL", "C");
  environment.insert("LD_LIBRARY_PATH", config.root + "/program");
  environment.remove("UNO_PATH");
  environment.remove("URE_BOOTSTRAP");
  environment.remove("LM_LO_PROFILE");
  process.setProcessEnvironment(environment);
  process.setProcessChannelMode(QProcess::MergedChannels);
  process.start(program, arguments);
  if (!process.waitForStarted(3000))
    return "Cannot start LibreOffice dictionary installer";
  if (!process.waitForFinished(15000)) {
    process.kill();
    process.waitForFinished(2000);
    return "LibreOffice dictionary installer timed out";
  }
  *output = boundedOutput(process);
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
    return QString("LibreOffice dictionary installer failed: %1")
        .arg(QString::fromUtf8(*output));
  return {};
}
} // namespace

DictionaryProvisioningResult
DictionaryProfileProvisioner::provision(const RuntimeConfig &config) {
  if (config.dictionaryExtension.isEmpty())
    return {};

  QFile source(config.dictionaryExtension);
  if (!source.open(QIODevice::ReadOnly))
    return {false, "English dictionary extension cannot be read"};
  const auto bytes = source.readAll();
  if (QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex() !=
      QByteArray(expectedSha256))
    return {false, "English dictionary extension changed before provisioning"};

  const auto provisioning = QDir(config.profile).filePath("provisioning");
  if (!QDir().mkpath(provisioning))
    return {false, "Cannot create isolated dictionary profile"};
  const auto snapshot =
      QDir(provisioning).filePath("english-dictionaries-2025.04.01.oxt");
  QSaveFile copy(snapshot);
  if (!copy.open(QIODevice::WriteOnly) || copy.write(bytes) != bytes.size() ||
      !copy.commit())
    return {false, "Cannot snapshot the English dictionary extension"};
  QFile::setPermissions(snapshot, QFileDevice::ReadOwner | QFileDevice::WriteOwner);

  const auto profileUrl =
      QString::fromUtf8(QUrl::fromLocalFile(config.profile).toEncoded());
  const auto profileArgument = "-env:UserInstallation=" + profileUrl;
  QByteArray output;
  auto error = runUnopkg(
      config,
      {profileArgument, "add", "--suppress-license", "--force", snapshot},
      &output);
  if (!error.isEmpty())
    return {false, error};

  error = runUnopkg(config, {profileArgument, "list"}, &output);
  if (!error.isEmpty())
    return {false, error};
  const auto listing = QString::fromUtf8(output);
  if (!listing.contains("Identifier: " + QString(extensionIdentifier)) ||
      !listing.contains("Version: " + QString(extensionVersion)) ||
      !listing.contains("is registered: yes"))
    return {false, "English dictionary registration could not be verified"};
  return {true, {}};
}
} // namespace lm
