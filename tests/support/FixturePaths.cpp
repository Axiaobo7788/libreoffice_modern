#include "tests/support/FixturePaths.h"

#include <QFile>
#include <QFileInfo>
#include <QProcess>

namespace lm::test {

QString testDocumentPath() {
  return qEnvironmentVariable("LM_TEST_DOCUMENT");
}

QString fixtureFilePath(const QString &fileName) {
  const QString baseDoc = testDocumentPath();
  if (baseDoc.isEmpty())
    return {};
  return QFileInfo(baseDoc).dir().filePath(fileName);
}

QString testScriptsDir() {
  const QString envOverride = qEnvironmentVariable("LM_TEST_SCRIPTS");
  if (!envOverride.isEmpty())
    return envOverride;
#ifdef LM_TEST_SCRIPTS
  return QStringLiteral(LM_TEST_SCRIPTS);
#else
  return {};
#endif
}

QString pythonExecutable() {
#ifdef LM_PYTHON_EXECUTABLE
  return QStringLiteral(LM_PYTHON_EXECUTABLE);
#else
  return QStringLiteral("python3");
#endif
}

QString copyFixtureToDir(const QDir &dir, const QString &fixtureName,
                         const QString &destFileName, QString *errorOut) {
  const QString source = fixtureFilePath(fixtureName);
  if (source.isEmpty() || !QFileInfo::exists(source)) {
    if (errorOut) {
      *errorOut = QStringLiteral("Controlled fixture missing: %1 (from LM_TEST_DOCUMENT=%2)")
                      .arg(fixtureName, testDocumentPath());
    }
    return {};
  }
  if (!dir.exists() && !QDir().mkpath(dir.absolutePath())) {
    if (errorOut) {
      *errorOut = QStringLiteral("Failed to create temporary fixture directory: %1")
                      .arg(dir.absolutePath());
    }
    return {};
  }
  const QString dest = dir.filePath(destFileName);
  if (QFile::exists(dest) && !QFile::remove(dest)) {
    if (errorOut) {
      *errorOut = QStringLiteral("Failed to replace owned fixture copy: %1").arg(dest);
    }
    return {};
  }
  if (!QFile::copy(source, dest)) {
    if (errorOut) {
      *errorOut = QStringLiteral("Failed to copy fixture %1 to %2").arg(source, dest);
    }
    return {};
  }
  return dest;
}

QByteArray readFileBytes(const QString &path, QString *errorOut) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    if (errorOut) {
      *errorOut = QStringLiteral("Failed to open %1: %2").arg(path, file.errorString());
    }
    return {};
  }
  return file.readAll();
}

bool runPythonOracle(const QString &scriptName, const QStringList &args,
                     int timeoutMs, QString *errorOut, QString *stdoutOut) {
  if (scriptName.trimmed().isEmpty()) {
    if (errorOut)
      *errorOut = QStringLiteral("Python oracle script name is empty");
    return false;
  }
  const QString scriptsDir = testScriptsDir();
  if (scriptsDir.isEmpty()) {
    if (errorOut)
      *errorOut = QStringLiteral("LM_TEST_SCRIPTS is not configured");
    return false;
  }
  const QString scriptPath = QDir(scriptsDir).filePath(scriptName);
  const QFileInfo scriptInfo(scriptPath);
  if (!scriptInfo.exists() || !scriptInfo.isFile()) {
    if (errorOut) {
      *errorOut = QStringLiteral("Python oracle script not found or not a file: %1")
                      .arg(scriptPath);
    }
    return false;
  }
  QProcess process;
  QStringList fullArgs;
  fullArgs.reserve(args.size() + 1);
  fullArgs.append(scriptPath);
  fullArgs.append(args);
  process.start(pythonExecutable(), fullArgs);
  if (!process.waitForStarted(timeoutMs)) {
    if (errorOut) {
      *errorOut = QStringLiteral("Failed to start python oracle %1: %2")
                      .arg(scriptName, process.errorString());
    }
    return false;
  }
  if (!process.waitForFinished(timeoutMs)) {
    process.kill();
    process.waitForFinished(2000);
    if (errorOut) {
      *errorOut = QStringLiteral("Python oracle %1 timed out after %2ms")
                      .arg(scriptName)
                      .arg(timeoutMs);
    }
    return false;
  }
  const QByteArray stdOut = process.readAllStandardOutput();
  const QByteArray stdErr = process.readAllStandardError();
  if (stdoutOut)
    *stdoutOut = QString::fromUtf8(stdOut);
  if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
    if (errorOut) {
      *errorOut = QStringLiteral("Python oracle %1 exited with code %2: %3")
                      .arg(scriptName)
                      .arg(process.exitCode())
                      .arg(QString::fromUtf8(stdErr.isEmpty() ? stdOut : stdErr));
    }
    return false;
  }
  return true;
}

QString resolveSuiteEvidenceDir(const QString &envVarName,
                                const QString &fallbackSubdir,
                                const QString &suiteFallbackRoot,
                                QString *errorOut) {
  QString target;
  if (!envVarName.isEmpty())
    target = qEnvironmentVariable(envVarName.toUtf8().constData());
  if (target.isEmpty()) {
    const QString testEvidence = qEnvironmentVariable("LM_TEST_EVIDENCE");
    if (!testEvidence.isEmpty()) {
      target = fallbackSubdir.isEmpty()
                   ? testEvidence
                   : QDir(testEvidence).filePath(fallbackSubdir);
    } else if (!suiteFallbackRoot.isEmpty()) {
      target = fallbackSubdir.isEmpty()
                   ? suiteFallbackRoot
                   : QDir(suiteFallbackRoot).filePath(fallbackSubdir);
    }
  }
  if (target.isEmpty()) {
    if (errorOut)
      *errorOut = QStringLiteral("No evidence directory could be resolved");
    return {};
  }
  if (!QDir().mkpath(target)) {
    if (errorOut)
      *errorOut = QStringLiteral("Failed to create evidence directory: %1").arg(target);
    return {};
  }
  return target;
}

} // namespace lm::test
