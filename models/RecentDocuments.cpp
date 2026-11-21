#include "models/RecentDocuments.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace lm {

RecentDocuments::RecentDocuments(QString storageFile, QObject *parent)
    : QObject(parent),
      m_storageFile(storageFile.isEmpty() ? defaultStorageFile()
                                          : std::move(storageFile)) {
  load();
}

QString RecentDocuments::defaultStorageFile() {
  return QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
      .filePath(QStringLiteral("recent-documents.json"));
}

QString RecentDocuments::canonicalLocalPath(const QUrl &url,
                                            bool requireExisting) {
  if (!url.isValid() || !url.isLocalFile())
    return {};
  QFileInfo info(url.toLocalFile());
  if (!info.isAbsolute() || (requireExisting && (!info.exists() || !info.isFile())))
    return {};
  const auto canonical = info.canonicalFilePath();
  if (!canonical.isEmpty())
    return QDir::cleanPath(canonical);
  if (requireExisting)
    return {};
  return QDir::cleanPath(info.absoluteFilePath());
}

bool RecentDocuments::available(const QString &path) {
  const QFileInfo info(path);
  return info.isAbsolute() && info.exists() && info.isFile() &&
         info.isReadable();
}

QVariantList RecentDocuments::entries() const {
  QVariantList result;
  result.reserve(count());
  for (const auto &entry : m_entries) {
    const QFileInfo info(entry.path);
    result.append(QVariantMap{
        {QStringLiteral("url"), QUrl::fromLocalFile(entry.path)},
        {QStringLiteral("displayName"), info.fileName()},
        {QStringLiteral("displayPath"), QDir::toNativeSeparators(entry.path)},
        {QStringLiteral("available"), entry.available},
        {QStringLiteral("readOnly"), entry.readOnly},
    });
  }
  return result;
}

void RecentDocuments::setStorageError(const QString &error) {
  if (m_storageError == error)
    return;
  m_storageError = error;
  emit storageErrorChanged();
}

bool RecentDocuments::load() {
  QFile file(m_storageFile);
  if (!file.exists())
    return true;
  if (!file.open(QIODevice::ReadOnly)) {
    setStorageError(tr("Recent-document history could not be read"));
    return false;
  }
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isArray()) {
    setStorageError(tr("Recent-document history is invalid"));
    return false;
  }
  const auto array = document.array();
  std::vector<Entry> loaded;
  loaded.reserve(static_cast<std::size_t>(
      std::min<qsizetype>(array.size(), MaximumEntries)));
  for (const auto &value : array) {
    if (!value.isObject() || static_cast<int>(loaded.size()) >= MaximumEntries)
      break;
    const auto object = value.toObject();
    const auto path = canonicalLocalPath(QUrl(object.value(QStringLiteral("url")).toString()),
                                         false);
    if (path.isEmpty())
      continue;
    const auto duplicate = std::find_if(
        loaded.cbegin(), loaded.cend(),
        [&path](const Entry &entry) { return entry.path == path; });
    if (duplicate != loaded.cend())
      continue;
    loaded.push_back(
        {path, object.value(QStringLiteral("readOnly")).toBool(), available(path)});
  }
  m_entries = std::move(loaded);
  setStorageError({});
  return true;
}

bool RecentDocuments::store(const std::vector<Entry> &entries) {
  const QFileInfo target(m_storageFile);
  if (!QDir().mkpath(target.absolutePath())) {
    setStorageError(tr("Recent-document history directory could not be created"));
    return false;
  }
  QJsonArray array;
  for (const auto &entry : entries) {
    array.append(QJsonObject{
        {QStringLiteral("url"),
         QUrl::fromLocalFile(entry.path).toString(QUrl::FullyEncoded)},
        {QStringLiteral("readOnly"), entry.readOnly},
    });
  }
  QSaveFile file(m_storageFile);
  if (!file.open(QIODevice::WriteOnly) ||
      file.write(QJsonDocument(array).toJson(QJsonDocument::Compact)) < 0) {
    file.cancelWriting();
    setStorageError(tr("Recent-document history could not be written"));
    return false;
  }
  file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
  if (!file.commit()) {
    setStorageError(tr("Recent-document history could not be committed"));
    return false;
  }
  setStorageError({});
  return true;
}

bool RecentDocuments::recordDocument(const QUrl &url, bool readOnly) {
  const auto path = canonicalLocalPath(url, true);
  if (path.isEmpty()) {
    setStorageError(tr("Only existing local documents can be added to history"));
    return false;
  }
  if (!m_entries.empty() && m_entries.front().path == path &&
      m_entries.front().readOnly == readOnly && m_entries.front().available) {
    setStorageError({});
    return true;
  }
  std::vector<Entry> next;
  next.reserve(std::min(count() + 1, MaximumEntries));
  next.push_back({path, readOnly, available(path)});
  for (const auto &entry : m_entries) {
    if (entry.path == path)
      continue;
    next.push_back(entry);
    if (static_cast<int>(next.size()) == MaximumEntries)
      break;
  }
  if (!store(next))
    return false;
  const bool changed = next != m_entries;
  m_entries = std::move(next);
  if (changed)
    emit entriesChanged();
  return true;
}

bool RecentDocuments::removeDocument(const QUrl &url) {
  // The row carries its stored identity. Do not resolve it through the
  // filesystem again: an unavailable file or replaced symlink is still
  // the same history row, and this operation must only touch the history.
  if (!url.isLocalFile())
    return false;
  const auto path = url.toLocalFile();
  auto next = m_entries;
  if (std::erase_if(next, [&path](const Entry &entry) { return entry.path == path; }) == 0 ||
      !store(next))
    return false;
  m_entries = std::move(next);
  emit entriesChanged();
  return true;
}

bool RecentDocuments::clear() {
  if (m_entries.empty() && m_storageError.isEmpty())
    return true;
  const std::vector<Entry> empty;
  if (!store(empty))
    return false;
  m_entries.clear();
  emit entriesChanged();
  return true;
}

bool RecentDocuments::clearUnavailable() {
  auto next = m_entries;
  // Recheck the filesystem when the user acts. A recent file may have
  // disappeared or become readable again since the list was shown.
  if (std::erase_if(next, [](const Entry &entry) {
        return !available(entry.path);
      }) == 0) {
    refreshAvailability();
    return true;
  }
  if (!store(next))
    return false;
  for (auto &entry : next)
    entry.available = true;
  m_entries = std::move(next);
  emit entriesChanged();
  return true;
}

void RecentDocuments::refreshAvailability() {
  bool changed = false;
  for (auto &entry : m_entries) {
    const bool current = available(entry.path);
    changed = changed || current != entry.available;
    entry.available = current;
  }
  if (changed)
    emit entriesChanged();
}

} // namespace lm
