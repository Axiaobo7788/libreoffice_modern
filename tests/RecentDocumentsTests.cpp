#include "models/RecentDocuments.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonArray>
#include <QTemporaryDir>
#include <QtTest>

class RecentDocumentsTests : public QObject {
  Q_OBJECT

  static QString createFile(const QString &directory, const QString &name) {
    const auto path = directory + '/' + name;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write("controlled fixture") < 0)
      return {};
    return path;
  }

private slots:
  void canonicalOrderingCapacityAndPersistence() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto storage = temporary.path() + "/config/recent-documents.json";
    lm::RecentDocuments recent(storage);
    QSignalSpy changed(&recent, &lm::RecentDocuments::entriesChanged);
    QStringList paths;
    for (int index = 0; index < 27; ++index) {
      const auto path = createFile(
          temporary.path(), QString("controlled-%1.odt").arg(index, 2, 10,
                                                              QLatin1Char('0')));
      QVERIFY(!path.isEmpty());
      paths.append(path);
      QVERIFY(recent.recordDocument(QUrl::fromLocalFile(path), index == 4));
    }
    QCOMPARE(recent.count(), lm::RecentDocuments::MaximumEntries);
    QCOMPARE(recent.entries().first().toMap().value("displayName").toString(),
             QString("controlled-26.odt"));
    QCOMPARE(recent.entries().last().toMap().value("displayName").toString(),
             QString("controlled-02.odt"));

    QVERIFY(recent.recordDocument(QUrl::fromLocalFile(paths[10]), true));
    QCOMPARE(recent.count(), lm::RecentDocuments::MaximumEntries);
    auto first = recent.entries().first().toMap();
    QCOMPARE(first.value("displayName").toString(),
             QString("controlled-10.odt"));
    QVERIFY(first.value("readOnly").toBool());
    QVERIFY(first.value("available").toBool());
    QVERIFY(QFileInfo(first.value("displayPath").toString()).isAbsolute());
    const auto unchangedSignals = changed.size();
    const auto unchangedMtime = QFileInfo(storage).lastModified();
    QVERIFY(recent.recordDocument(QUrl::fromLocalFile(paths[10]), true));
    QCOMPARE(changed.size(), unchangedSignals);
    QCOMPARE(QFileInfo(storage).lastModified(), unchangedMtime);

#ifdef Q_OS_UNIX
    const auto alias = temporary.path() + "/controlled-alias.odt";
    QVERIFY(QFile::link(paths[10], alias));
    QVERIFY(recent.recordDocument(QUrl::fromLocalFile(alias), false));
    QCOMPARE(recent.count(), lm::RecentDocuments::MaximumEntries);
    QCOMPARE(recent.entries().first().toMap().value("displayName").toString(),
             QString("controlled-10.odt"));
    QVERIFY(!recent.entries().first().toMap().value("readOnly").toBool());
#endif

    lm::RecentDocuments restored(storage);
    QCOMPARE(restored.count(), recent.count());
    QCOMPARE(restored.entries().first().toMap().value("displayName").toString(),
             recent.entries().first().toMap().value("displayName").toString());
    const auto permissions = QFileInfo(storage).permissions();
    QVERIFY(permissions.testFlag(QFileDevice::ReadOwner));
    QVERIFY(permissions.testFlag(QFileDevice::WriteOwner));
    QVERIFY(!permissions.testFlag(QFileDevice::ReadGroup));
    QVERIFY(!permissions.testFlag(QFileDevice::ReadOther));
    QVERIFY(changed.size() >= 28);
  }

  void missingRefreshAndClearPersist() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto storage = temporary.path() + "/recent.json";
    const auto path = createFile(temporary.path(), "missing later 中文.odt");
    QVERIFY(!path.isEmpty());
    lm::RecentDocuments recent(storage);
    QVERIFY(recent.recordDocument(QUrl::fromLocalFile(path)));
    QVERIFY(QFile::remove(path));
    QSignalSpy changed(&recent, &lm::RecentDocuments::entriesChanged);
    recent.refreshAvailability();
    QCOMPARE(changed.size(), 1);
    QCOMPARE(recent.count(), 1);
    const auto missing = recent.entries().first().toMap();
    QCOMPARE(missing.value("displayName").toString(),
             QString::fromUtf8("missing later 中文.odt"));
    QVERIFY(!missing.value("available").toBool());

    lm::RecentDocuments restored(storage);
    QCOMPARE(restored.count(), 1);
    QVERIFY(!restored.entries().first().toMap().value("available").toBool());
    QVERIFY(restored.clear());
    QCOMPARE(restored.count(), 0);
    lm::RecentDocuments cleared(storage);
    QCOMPARE(cleared.count(), 0);
  }

  void removeOneExactHistoryEntryWithoutTouchingFiles() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto storage = temporary.path() + "/recent.json";
    const auto secondFolder = temporary.path() + "/second";
    QVERIFY(QDir().mkpath(secondFolder));
    const auto first = createFile(temporary.path(), "same name.odt");
    const auto second = createFile(secondFolder, "same name.odt");
    QVERIFY(!first.isEmpty() && !second.isEmpty());
    const auto firstUrl = QUrl::fromLocalFile(first);
    const auto secondUrl = QUrl::fromLocalFile(second);
    lm::RecentDocuments recent(storage);
    QVERIFY(recent.recordDocument(firstUrl));
    QVERIFY(recent.recordDocument(secondUrl, true));
    QSignalSpy changed(&recent, &lm::RecentDocuments::entriesChanged);
    const auto stored = recent.entries();
    QVERIFY(!recent.removeDocument(QUrl("https://example.invalid/same-name.odt")));
    QCOMPARE(changed.size(), 0);

    // A write failure leaves the visible history intact.
    const auto savedStorage = storage + ".saved";
    QVERIFY(QFile::rename(storage, savedStorage));
    QVERIFY(QDir().mkpath(storage));
    QVERIFY(!recent.removeDocument(firstUrl));
    QVERIFY(!recent.storageError().isEmpty());
    QCOMPARE(recent.entries(), stored);
    QCOMPARE(changed.size(), 0);
    QVERIFY(QDir().rmdir(storage));
    QVERIFY(QFile::rename(savedStorage, storage));

    QVERIFY(recent.removeDocument(firstUrl));
    QVERIFY(recent.storageError().isEmpty());
    QCOMPARE(changed.size(), 1);
    QCOMPARE(recent.entries(), QVariantList{stored.front()});
    QVERIFY(!recent.removeDocument(firstUrl));
    QCOMPARE(changed.size(), 1);
    lm::RecentDocuments reopened(storage);
    QCOMPARE(reopened.entries(), recent.entries());
    for (const auto &path : {first, second}) {
      QFile document(path);
      QVERIFY(document.open(QIODevice::ReadOnly));
      QCOMPARE(document.readAll(), QByteArray("controlled fixture"));
    }

    QVERIFY(QFile::remove(second));
    reopened.refreshAvailability();
    QVERIFY(!reopened.entries().front().toMap().value("available").toBool());
    QVERIFY(reopened.removeDocument(secondUrl));
    QVERIFY(reopened.entries().isEmpty());
    lm::RecentDocuments empty(storage);
    QCOMPARE(empty.count(), 0);
  }

  void clearUnavailableRechecksAndPersistsAtomically() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto storage = temporary.filePath("recent.json");
    const auto first = createFile(temporary.path(), "missing.odt");
    const auto restored = createFile(temporary.path(), "restored.odt");
    const auto latest = createFile(temporary.path(), "latest.odt");
    QVERIFY(!first.isEmpty() && !restored.isEmpty() && !latest.isEmpty());
    lm::RecentDocuments recent(storage);
    QVERIFY(recent.recordDocument(QUrl::fromLocalFile(first)));
    QVERIFY(recent.recordDocument(QUrl::fromLocalFile(restored), true));
    QVERIFY(recent.recordDocument(QUrl::fromLocalFile(latest)));

    const auto savedDocument = temporary.filePath("restore-original.odt");
    QVERIFY(QFile::rename(restored, savedDocument));
    recent.refreshAvailability();
    QVERIFY(!recent.entries().at(1).toMap().value("available").toBool());
    QVERIFY(QFile::rename(savedDocument, restored));
    QVERIFY(QFile::remove(first));
    const auto before = recent.entries();
    QSignalSpy changes(&recent, &lm::RecentDocuments::entriesChanged);

    const auto savedStorage = storage + ".saved";
    QVERIFY(QFile::rename(storage, savedStorage));
    QVERIFY(QDir().mkdir(storage));
    QVERIFY(!recent.clearUnavailable());
    QCOMPARE(recent.entries(), before);
    QCOMPARE(changes.size(), 0);
    QVERIFY(!recent.storageError().isEmpty());
    QVERIFY(QDir().rmdir(storage));
    QVERIFY(QFile::rename(savedStorage, storage));

    QVERIFY(recent.clearUnavailable());
    QCOMPARE(changes.size(), 1);
    QVERIFY(recent.storageError().isEmpty());
    const auto entries = recent.entries();
    QCOMPARE(entries.size(), 2);
    QCOMPARE(entries.at(0).toMap().value("url").toUrl(), QUrl::fromLocalFile(latest));
    QCOMPARE(entries.at(1).toMap().value("url").toUrl(), QUrl::fromLocalFile(restored));
    QVERIFY(entries.at(1).toMap().value("available").toBool());
    QVERIFY(entries.at(1).toMap().value("readOnly").toBool());
    QVERIFY(recent.clearUnavailable());
    QCOMPARE(changes.size(), 1);
    lm::RecentDocuments reopened(storage);
    QCOMPARE(reopened.entries(), entries);
    for (const auto &path : {latest, restored}) {
      QFile document(path);
      QVERIFY(document.open(QIODevice::ReadOnly));
      QCOMPARE(document.readAll(), QByteArray("controlled fixture"));
    }
  }

  void rejectForeignRelativeMissingAndCorruptData() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const auto storage = temporary.path() + "/recent.json";
    lm::RecentDocuments recent(storage);
    QVERIFY(!recent.recordDocument(QUrl("https://example.invalid/private.odt")));
    QVERIFY(!recent.recordDocument(QUrl::fromLocalFile("relative.odt")));
    QVERIFY(!recent.recordDocument(
        QUrl::fromLocalFile(temporary.path() + "/missing.odt")));
    QCOMPARE(recent.count(), 0);
    QVERIFY(!recent.storageError().isEmpty());
    QVERIFY(!QFileInfo::exists(storage));

    QFile corrupt(storage);
    QVERIFY(corrupt.open(QIODevice::WriteOnly));
    QVERIFY(corrupt.write("{not-json") > 0);
    corrupt.close();
    lm::RecentDocuments rejected(storage);
    QCOMPARE(rejected.count(), 0);
    QVERIFY(!rejected.storageError().isEmpty());
    QVERIFY(rejected.clear());
    QVERIFY(rejected.storageError().isEmpty());
    lm::RecentDocuments recovered(storage);
    QCOMPARE(recovered.count(), 0);
    QVERIFY(recovered.storageError().isEmpty());
  }
};

QTEST_GUILESS_MAIN(RecentDocumentsTests)
#include "RecentDocumentsTests.moc"
