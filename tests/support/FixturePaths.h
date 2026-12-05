#pragma once

#include <QByteArray>
#include <QDir>
#include <QString>
#include <QStringList>

namespace lm::test {

// Resolve the controlled document fixture path supplied via LM_TEST_DOCUMENT.
QString testDocumentPath();

// Resolve a named controlled fixture file located alongside LM_TEST_DOCUMENT.
QString fixtureFilePath(const QString &fileName);

// Resolve the directory containing Python verification/fixture scripts.
QString testScriptsDir();

// Resolve the Python interpreter path configured by CMake.
QString pythonExecutable();

// Copy a controlled fixture into an owned per-case temporary directory.
// Returns the destination file path on success, or an empty string on failure.
QString copyFixtureToDir(const QDir &dir, const QString &fixtureName,
                         const QString &destFileName,
                         QString *errorOut = nullptr);

// Read all bytes from a file path. Returns an empty QByteArray on open error.
QByteArray readFileBytes(const QString &path, QString *errorOut = nullptr);

// Execute a Python verifier/oracle script located under testScriptsDir().
// Fails closed on timeout, crash, or non-zero exit code, surfacing stderr.
bool runPythonOracle(const QString &scriptName, const QStringList &args,
                     int timeoutMs = 10000, QString *errorOut = nullptr,
                     QString *stdoutOut = nullptr);

// Resolve and create a deterministic suite-owned evidence directory.
// Precedence: explicit envVarName > LM_TEST_EVIDENCE[/<fallbackSubdir>] >
// suiteFallbackRoot[/<fallbackSubdir>].
QString resolveSuiteEvidenceDir(const QString &envVarName,
                                const QString &fallbackSubdir,
                                const QString &suiteFallbackRoot = {},
                                QString *errorOut = nullptr);

} // namespace lm::test
