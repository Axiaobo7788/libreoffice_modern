// Pure Qt Core admission test. It never loads LibreOfficeKit or calls a tail API.
#include "engine/RuntimeConfig.h"
#include "engine/RuntimeManifest.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <cstdio>

namespace {
QJsonObject readManifest(const QString &root) {
  QFile file(root + "/manifest.json");
  if (!file.open(QIODevice::ReadOnly))
    return {};
  return QJsonDocument::fromJson(file.readAll()).object();
}

bool denied(const QJsonObject &manifest, const char *expected) {
  return lm::RuntimeManifest::validateEngineContract(manifest)
      .contains(QLatin1String(expected));
}
} // namespace

int main(int argc, char **argv) {
  if (argc < 2 || argc > 4)
    return 2;
  const QString exact =
      QFileInfo(QString::fromLocal8Bit(argv[1])).absoluteFilePath();
  QTemporaryDir scratch;
  if (!scratch.isValid())
    return 3;

  lm::RuntimeConfig config;
  config.root = exact;
  config.profile = scratch.filePath("profile");
  config.requireManifest = true;
  const auto exactError = config.validate();
  if (!exactError.isEmpty()) {
    std::fprintf(stderr, "Exact runtime rejected: %s\n",
                 exactError.toLocal8Bit().constData());
    return 4;
  }
  const auto original = readManifest(exact);
  if (original.isEmpty() ||
      !lm::RuntimeManifest::validateEngineContract(original).isEmpty())
    return 5;

  auto changed = original;
  changed.remove("engineContract");
  if (!denied(changed, "required"))
    return 6;

  auto contract = original.value("engineContract").toObject();
  for (const auto &key : {"id", "version", "abi", "baseSourceCommit"}) {
    changed = original;
    auto value = contract;
    value[key] = "foreign";
    changed["engineContract"] = value;
    if (!denied(changed, "identity mismatch"))
      return 7;
  }

  changed = original;
  auto missingCapability = contract;
  auto capabilities = missingCapability.value("capabilities").toArray();
  capabilities.removeLast();
  missingCapability["capabilities"] = capabilities;
  changed["engineContract"] = missingCapability;
  if (!denied(changed, "capabilities are missing"))
    return 8;

  changed = original;
  auto duplicateCapability = contract;
  capabilities = duplicateCapability.value("capabilities").toArray();
  capabilities.append(capabilities.first());
  duplicateCapability["capabilities"] = capabilities;
  changed["engineContract"] = duplicateCapability;
  if (!denied(changed, "metadata is malformed"))
    return 9;

  changed = original;
  auto incompatibleCapability = contract;
  capabilities = incompatibleCapability.value("capabilities").toArray();
  for (qsizetype i = 0; i < capabilities.size(); ++i) {
    auto capability = capabilities.at(i).toObject();
    if (capability.value("id") == QJsonValue("writer.character-state")) {
      capability["version"] = 1;
      capabilities[i] = capability;
    }
  }
  incompatibleCapability["capabilities"] = capabilities;
  changed["engineContract"] = incompatibleCapability;
  if (!denied(changed, "capabilities are missing or incompatible"))
    return 16;

  changed = original;
  incompatibleCapability = contract;
  capabilities = incompatibleCapability.value("capabilities").toArray();
  for (qsizetype i = 0; i < capabilities.size(); ++i) {
    auto capability = capabilities.at(i).toObject();
    if (capability.value("id") ==
        QJsonValue("writer.character-format-transaction")) {
      capability["version"] = 1;
      capabilities[i] = capability;
    }
  }
  incompatibleCapability["capabilities"] = capabilities;
  changed["engineContract"] = incompatibleCapability;
  if (!denied(changed, "capabilities are missing or incompatible"))
    return 20;

  changed = original;
  incompatibleCapability = contract;
  capabilities = incompatibleCapability.value("capabilities").toArray();
  for (qsizetype i = 0; i < capabilities.size(); ++i) {
    auto capability = capabilities.at(i).toObject();
    if (capability.value("id") ==
        QJsonValue("writer.current-field-identity")) {
      capability["binding"] = "foreign";
      capabilities[i] = capability;
    }
  }
  incompatibleCapability["capabilities"] = capabilities;
  changed["engineContract"] = incompatibleCapability;
  if (!denied(changed, "capabilities are missing or incompatible"))
    return 21;

  for (const auto &key : {"core", "scriptCore", "library", "source"}) {
    changed = original;
    auto state = changed.value("characterState").toObject();
    state[key] = QString(64, QLatin1Char('0'));
    changed["characterState"] = state;
    if (!denied(changed, "character-state capability binding mismatch"))
      return 10;
  }

  changed = original;
  changed.remove("characterStateGetter");
  if (!denied(changed, "character-state getter binding mismatch"))
    return 17;
  for (const auto &key : {"core", "source", "header"}) {
    changed = original;
    auto getter = changed.value("characterStateGetter").toObject();
    getter[key] = QString(64, QLatin1Char('0'));
    changed["characterStateGetter"] = getter;
    if (!denied(changed, "character-state getter binding mismatch"))
      return 18;
  }
  for (const auto &key : {"office", "writer", "vcl"}) {
    changed = original;
    auto getter = changed.value("characterStateGetter").toObject();
    auto libraries = getter.value("libraries").toObject();
    libraries[key] = QString(64, QLatin1Char('0'));
    getter["libraries"] = libraries;
    changed["characterStateGetter"] = getter;
    if (!denied(changed, "character-state getter binding mismatch"))
      return 19;
  }

  for (const auto &key : {"core", "receiptCore", "header", "source"}) {
    changed = original;
    auto transaction = changed.value("characterTransaction").toObject();
    transaction[key] = QString(64, QLatin1Char('0'));
    changed["characterTransaction"] = transaction;
    if (!denied(changed, "character-transaction capability binding mismatch"))
      return 11;
  }
  for (const auto &key : {"office", "writer", "vcl", "sfx"}) {
    changed = original;
    auto transaction = changed.value("characterTransaction").toObject();
    auto libraries = transaction.value("libraries").toObject();
    libraries[key] = QString(64, QLatin1Char('0'));
    transaction["libraries"] = libraries;
    changed["characterTransaction"] = transaction;
    if (!denied(changed, "character-transaction capability binding mismatch"))
      return 12;
  }

  changed = original;
  changed.remove("currentFieldIdentity");
  if (!denied(changed, "current-field identity binding mismatch"))
    return 22;
  for (const auto &key : {"core", "source", "header"}) {
    changed = original;
    auto field = changed.value("currentFieldIdentity").toObject();
    field[key] = QString(64, QLatin1Char('0'));
    changed["currentFieldIdentity"] = field;
    if (!denied(changed, "current-field identity binding mismatch"))
      return 23;
  }
  for (const auto &key : {"office", "writer", "vcl"}) {
    changed = original;
    auto field = changed.value("currentFieldIdentity").toObject();
    auto libraries = field.value("libraries").toObject();
    libraries[key] = QString(64, QLatin1Char('0'));
    field["libraries"] = libraries;
    changed["currentFieldIdentity"] = field;
    if (!denied(changed, "current-field identity binding mismatch"))
      return 24;
  }

  changed = original;
  auto headers = changed.value("headers").toObject();
  auto headerFiles = headers.value("files").toArray();
  for (qsizetype i = 0; i < headerFiles.size(); ++i) {
    auto item = headerFiles.at(i).toObject();
    if (item.value("path") == QJsonValue("LibreOfficeKit/LibreOfficeKit.h")) {
      item["sha256"] = QString(64, QLatin1Char('0'));
      headerFiles[i] = item;
    }
  }
  headers["files"] = headerFiles;
  changed["headers"] = headers;
  if (!denied(changed, "character-state getter binding mismatch"))
    return 13;

  for (int i = 2; i < argc; ++i) {
    lm::RuntimeConfig rejected;
    rejected.root =
        QFileInfo(QString::fromLocal8Bit(argv[i])).absoluteFilePath();
    rejected.profile = scratch.filePath(QString("rejected-%1").arg(i));
    rejected.requireManifest = true;
    const auto error = rejected.validate();
    if (error.isEmpty() || !error.contains("manifest pin mismatch")) {
      std::fprintf(stderr, "Negative runtime %d returned: %s\n", i,
                   error.toLocal8Bit().constData());
      return 14;
    }
  }

  const auto wrongAbi = lm::RuntimeManifest::validateVersion(
      R"({"ProductName":"LibreOfficeDev","ProductVersion":"26.8","ProductExtension":".3.1","BuildId":"foreign"})");
  if (!wrongAbi.contains("Unexpected experimental Kit version"))
    return 15;
  std::puts("Verified exact Engine contract admission and fail-closed negative pairs");
  return 0;
}
