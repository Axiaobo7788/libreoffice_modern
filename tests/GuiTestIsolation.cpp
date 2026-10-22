#include "GuiTestIsolation.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QUrl>
#include <sys/stat.h>
#include <unistd.h>

namespace lm::test {
namespace {

QString procPath(qint64 pid, const QString &name) {
  return QStringLiteral("/proc/%1/%2").arg(pid).arg(name);
}

quint64 processStartTicks(qint64 pid) {
  QFile stat(procPath(pid, QStringLiteral("stat")));
  if (!stat.open(QIODevice::ReadOnly))
    return 0;
  const QByteArray value = stat.readAll();
  const qsizetype close = value.lastIndexOf(')');
  if (close < 0)
    return 0;
  const QList<QByteArray> fields = value.mid(close + 2).simplified().split(' ');
  // fields[0] is the original field 3 (state); starttime is field 22.
  if (fields.size() <= 19)
    return 0;
  bool ok = false;
  const quint64 ticks = fields[19].toULongLong(&ok);
  return ok ? ticks : 0;
}

bool isOwnedDirectory(const QString &root, const QString &path,
                      const QString &label, QString *error) {
  const QFileInfo info(path);
  const QString canonical = info.canonicalFilePath();
  const QString canonicalRoot = QFileInfo(root).canonicalFilePath();
  if (!info.isDir() || info.isSymLink() || canonical.isEmpty() ||
      canonicalRoot.isEmpty() ||
      (canonical != canonicalRoot &&
       !canonical.startsWith(canonicalRoot + QLatin1Char('/'))) ||
      info.ownerId() != getuid()) {
    *error = QStringLiteral("%1 is not an owned directory inside the test root")
                 .arg(label);
    return false;
  }
  return true;
}

bool exactEnvironment(const QJsonObject &manifest, const char *key,
                      QString *error) {
  const QString expected = manifest.value(QLatin1String(key)).toString();
  const QString actual = qEnvironmentVariable(key);
  if (expected.isEmpty() || actual != expected) {
    *error = QStringLiteral("%1 does not match the isolation manifest")
                 .arg(QLatin1String(key));
    return false;
  }
  return true;
}

bool isSocket(const QString &path) {
  struct stat value {};
  return ::lstat(QFile::encodeName(path).constData(), &value) == 0 &&
         S_ISSOCK(value.st_mode);
}

bool compositorMatchesIsolation(qint64 pid, quint64 expectedStartTicks,
                                const QString &waylandDisplay,
                                QString *error) {
  if (pid <= 1 || expectedStartTicks == 0 ||
      processStartTicks(pid) != expectedStartTicks) {
    *error = QStringLiteral("compositor process identity/start time does not match");
    return false;
  }
  QFile status(procPath(pid, QStringLiteral("status")));
  QFile comm(procPath(pid, QStringLiteral("comm")));
  QFile cmdline(procPath(pid, QStringLiteral("cmdline")));
  if (!status.open(QIODevice::ReadOnly) || !comm.open(QIODevice::ReadOnly) ||
      !cmdline.open(QIODevice::ReadOnly)) {
    *error = QStringLiteral("cannot inspect owned compositor process");
    return false;
  }
  const QByteArray statusBytes = status.readAll();
  const QByteArray expectedUid =
      QByteArrayLiteral("Uid:\t") + QByteArray::number(getuid()) + '\t';
  const QList<QByteArray> arguments = cmdline.readAll().split('\0');
  const qsizetype socketArgument = arguments.indexOf(QByteArrayLiteral("--socket"));
  if (comm.readAll().trimmed() != QByteArrayLiteral("kwin_wayland") ||
      !statusBytes.contains(expectedUid) ||
      !arguments.contains(QByteArrayLiteral("--virtual")) ||
      socketArgument < 0 || socketArgument + 1 >= arguments.size() ||
      arguments[socketArgument + 1] != waylandDisplay.toUtf8()) {
    *error = QStringLiteral("compositor PID/command/socket is not harness-owned KWin");
    return false;
  }
  return true;
}

} // namespace

bool processMatchesIsolation(qint64 pid, const QString &expectedExecutable,
                             quint64 expectedStartTicks,
                             const QString &requiredEnvironmentKey,
                             const QString &requiredEnvironmentValue,
                             QString *error) {
  if (pid <= 1 || expectedStartTicks == 0 ||
      processStartTicks(pid) != expectedStartTicks) {
    *error = QStringLiteral("%1 process identity/start time does not match")
                 .arg(expectedExecutable);
    return false;
  }
  const QString executable = QFileInfo(procPath(pid, QStringLiteral("exe")))
                                 .symLinkTarget();
  if (QFileInfo(executable).fileName() != expectedExecutable) {
    *error = QStringLiteral("PID %1 is not %2").arg(pid).arg(expectedExecutable);
    return false;
  }
  QFile environment(procPath(pid, QStringLiteral("environ")));
  if (!environment.open(QIODevice::ReadOnly)) {
    *error = QStringLiteral("cannot inspect %1 environment")
                 .arg(expectedExecutable);
    return false;
  }
  const QByteArray expected = requiredEnvironmentKey.toUtf8() + '=' +
                              requiredEnvironmentValue.toUtf8();
  const QList<QByteArray> entries = environment.readAll().split('\0');
  if (!entries.contains(expected)) {
    *error = QStringLiteral("%1 was not started in the owned environment")
                 .arg(expectedExecutable);
    return false;
  }
  return true;
}

GuiIsolationProof verifyGuiTestIsolation() {
  GuiIsolationProof proof;
  const QString manifestPath =
      qEnvironmentVariable("LM_GUI_TEST_ISOLATION_MANIFEST");
  const QString token = qEnvironmentVariable("LM_GUI_TEST_ISOLATION_TOKEN");
  if (manifestPath.isEmpty() || token.isEmpty()) {
    proof.error = QStringLiteral("native Fcitx isolation manifest is absent");
    return proof;
  }

  QFile file(manifestPath);
  if (!file.open(QIODevice::ReadOnly)) {
    proof.error = QStringLiteral("native Fcitx isolation manifest is unreadable");
    return proof;
  }
  QJsonParseError parseError;
  const QJsonDocument document =
      QJsonDocument::fromJson(file.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
    proof.error = QStringLiteral("native Fcitx isolation manifest is invalid");
    return proof;
  }
  const QJsonObject manifest = document.object();
  if (manifest.value("schema").toInt() != 2 ||
      manifest.value("mode").toString() != QStringLiteral("with-fcitx") ||
      manifest.value("token").toString() != token ||
      manifest.value("uid").toInt(-1) != int(getuid())) {
    proof.error = QStringLiteral("native Fcitx isolation token/owner is invalid");
    return proof;
  }

  proof.ownedRoot = manifest.value("ownedRoot").toString();
  proof.runId = manifest.value("runId").toString();
  const QFileInfo rootInfo(proof.ownedRoot);
  const QFileInfo manifestInfo(manifestPath);
  const QString canonicalRoot = rootInfo.canonicalFilePath();
  const QString canonicalManifest = manifestInfo.canonicalFilePath();
  if (!rootInfo.isDir() || rootInfo.isSymLink() || canonicalRoot.isEmpty() ||
      manifestInfo.isSymLink() || canonicalManifest.isEmpty() ||
      !canonicalManifest.startsWith(canonicalRoot + QLatin1Char('/')) ||
      rootInfo.ownerId() != getuid()) {
    proof.error = QStringLiteral("isolation manifest is outside the owned root");
    return proof;
  }

  for (const char *key : {"DBUS_SESSION_BUS_ADDRESS", "XDG_RUNTIME_DIR",
                          "XDG_CONFIG_HOME", "XDG_DATA_HOME",
                          "XDG_CACHE_HOME", "HOME", "WAYLAND_DISPLAY",
                          "LM_LO_PROFILE"}) {
    if (!exactEnvironment(manifest, key, &proof.error))
      return proof;
  }
  for (const char *key : {"XDG_RUNTIME_DIR", "XDG_CONFIG_HOME",
                          "XDG_DATA_HOME", "XDG_CACHE_HOME", "HOME",
                          "LM_LO_PROFILE"}) {
    if (!isOwnedDirectory(canonicalRoot,
                          manifest.value(QLatin1String(key)).toString(),
                          QLatin1String(key), &proof.error))
      return proof;
  }

  const QString busAddress = manifest.value("DBUS_SESSION_BUS_ADDRESS").toString();
  const QString expectedBusPrefix =
      QStringLiteral("unix:path=%1")
          .arg(QString::fromLatin1(QUrl::toPercentEncoding(
              QDir(manifest.value("XDG_RUNTIME_DIR").toString())
                  .filePath(QStringLiteral("bus")),
              QByteArrayLiteral("/"))));
  const QString busSuffix = busAddress.mid(expectedBusPrefix.size());
  if (!busAddress.startsWith(expectedBusPrefix, Qt::CaseInsensitive) ||
      (!busSuffix.isEmpty() &&
       !QRegularExpression(QStringLiteral("^,guid=[0-9a-fA-F]+$"))
            .match(busSuffix)
            .hasMatch()) ||
      manifest.value("busSocket").toString() !=
          QDir(manifest.value("XDG_RUNTIME_DIR").toString())
              .filePath(QStringLiteral("bus"))) {
    proof.error = QStringLiteral("session bus socket is not inside the owned runtime");
    return proof;
  }
  const QString socketPath = manifest.value("waylandSocket").toString();
  const QString expectedSocket =
      QDir(manifest.value("XDG_RUNTIME_DIR").toString())
          .filePath(manifest.value("WAYLAND_DISPLAY").toString());
  if (socketPath != expectedSocket || !isSocket(socketPath)) {
    proof.error = QStringLiteral("owned Wayland socket is missing or mismatched");
    return proof;
  }

  proof.busPid = manifest.value("busPid").toInteger(-1);
  proof.compositorPid = manifest.value("compositorPid").toInteger(-1);
  proof.fcitxPid = manifest.value("fcitxPid").toInteger(-1);
  QString compositorError;
  const bool compositorMatches = compositorMatchesIsolation(
      proof.compositorPid,
      manifest.value("compositorStartTicks").toVariant().toULongLong(),
      manifest.value("WAYLAND_DISPLAY").toString(), &compositorError);
  QString fcitxWaylandError;
  const bool fcitxWaylandMatches = processMatchesIsolation(
      proof.fcitxPid, QStringLiteral("fcitx5"),
      manifest.value("fcitxStartTicks").toVariant().toULongLong(),
      QStringLiteral("WAYLAND_DISPLAY"),
      manifest.value("WAYLAND_DISPLAY").toString(), &fcitxWaylandError);
  QString fcitxProfileError;
  const bool fcitxProfileMatches =
      processMatchesIsolation(
          proof.fcitxPid, QStringLiteral("fcitx5"),
          manifest.value("fcitxStartTicks").toVariant().toULongLong(),
          QStringLiteral("XDG_CONFIG_HOME"),
          manifest.value("XDG_CONFIG_HOME").toString(), &fcitxProfileError) &&
      processMatchesIsolation(
          proof.fcitxPid, QStringLiteral("fcitx5"),
          manifest.value("fcitxStartTicks").toVariant().toULongLong(),
          QStringLiteral("XDG_DATA_HOME"),
          manifest.value("XDG_DATA_HOME").toString(), &fcitxProfileError) &&
      processMatchesIsolation(
          proof.fcitxPid, QStringLiteral("fcitx5"),
          manifest.value("fcitxStartTicks").toVariant().toULongLong(),
          QStringLiteral("XDG_CACHE_HOME"),
          manifest.value("XDG_CACHE_HOME").toString(), &fcitxProfileError);
  if (!processMatchesIsolation(
          proof.busPid, QStringLiteral("dbus-daemon"),
          manifest.value("busStartTicks").toVariant().toULongLong(),
          QStringLiteral("XDG_RUNTIME_DIR"),
          manifest.value("XDG_RUNTIME_DIR").toString(), &proof.error) ||
      !compositorMatches ||
      !processMatchesIsolation(
          proof.fcitxPid, QStringLiteral("fcitx5"),
          manifest.value("fcitxStartTicks").toVariant().toULongLong(),
          QStringLiteral("DBUS_SESSION_BUS_ADDRESS"), busAddress,
          &proof.error) ||
      !fcitxWaylandMatches || !fcitxProfileMatches)
    {
      if (!compositorMatches)
        proof.error = compositorError;
      else if (!fcitxWaylandMatches)
        proof.error = fcitxWaylandError;
      else if (!fcitxProfileMatches)
        proof.error = fcitxProfileError;
      return proof;
    }

  QDBusConnection bus = QDBusConnection::sessionBus();
  if (!bus.isConnected() || !bus.interface()) {
    proof.error = QStringLiteral("owned session bus is unavailable");
    return proof;
  }
  const QDBusReply<uint> busOwnerPid =
      bus.interface()->servicePid(QStringLiteral("org.freedesktop.DBus"));
  if (!busOwnerPid.isValid() || qint64(busOwnerPid.value()) != proof.busPid) {
    proof.error = QStringLiteral("session D-Bus owner PID is not harness-owned");
    return proof;
  }
  const QDBusReply<QString> kwinOwner =
      bus.interface()->serviceOwner(QStringLiteral("org.kde.KWin"));
  const QDBusReply<uint> kwinOwnerPid =
      kwinOwner.isValid() ? bus.interface()->servicePid(kwinOwner.value())
                          : QDBusReply<uint>();
  if (!kwinOwner.isValid() || kwinOwner.value().isEmpty() ||
      !kwinOwnerPid.isValid() ||
      qint64(kwinOwnerPid.value()) != proof.compositorPid) {
    proof.error = QStringLiteral("KWin D-Bus owner PID is not harness-owned");
    return proof;
  }
  const QDBusReply<QString> owner =
      bus.interface()->serviceOwner(QStringLiteral("org.fcitx.Fcitx5"));
  if (!owner.isValid() || owner.value().isEmpty()) {
    proof.error = QStringLiteral("test-owned Fcitx service has no D-Bus owner");
    return proof;
  }
  const QDBusReply<uint> ownerPid = bus.interface()->servicePid(owner.value());
  if (!ownerPid.isValid() || qint64(ownerPid.value()) != proof.fcitxPid) {
    proof.error = QStringLiteral("Fcitx D-Bus owner PID is not harness-owned");
    return proof;
  }

  proof.valid = true;
  return proof;
}

} // namespace lm::test
