#pragma once

#include <QObject>
#include <QUrl>
#include <QVariantList>
#include <vector>

namespace lm {

class RecentDocuments final : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
  Q_PROPERTY(int count READ count NOTIFY entriesChanged)
  Q_PROPERTY(QString storageError READ storageError NOTIFY storageErrorChanged)

public:
  explicit RecentDocuments(QString storageFile = {}, QObject *parent = nullptr);

  QVariantList entries() const;
  int count() const { return static_cast<int>(m_entries.size()); }
  QString storageError() const { return m_storageError; }
  QString storageFile() const { return m_storageFile; }

  Q_INVOKABLE bool recordDocument(const QUrl &url, bool readOnly = false);
  Q_INVOKABLE bool removeDocument(const QUrl &url);
  Q_INVOKABLE bool clear();
  Q_INVOKABLE bool clearUnavailable();
  Q_INVOKABLE void refreshAvailability();

  static constexpr int MaximumEntries = 25;

signals:
  void entriesChanged();
  void storageErrorChanged();

private:
  struct Entry {
    QString path;
    bool readOnly = false;
    bool available = false;
    bool operator==(const Entry &) const = default;
  };

  static QString defaultStorageFile();
  static QString canonicalLocalPath(const QUrl &url, bool requireExisting);
  static bool available(const QString &path);
  bool load();
  bool store(const std::vector<Entry> &entries);
  void setStorageError(const QString &error);

  QString m_storageFile;
  QString m_storageError;
  std::vector<Entry> m_entries;
};

} // namespace lm
