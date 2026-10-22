#include "GuiTestIsolation.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>
#include <unistd.h>

class GuiTestIsolationTests : public QObject {
  Q_OBJECT

  struct ManifestFixture {
    QTemporaryDir root;
    QString token = QStringLiteral("synthetic-test-token");
    QString manifest;

    ManifestFixture() {
      QVERIFY(root.isValid());
      for (const QString &name : {QStringLiteral("runtime"),
                                  QStringLiteral("config"),
                                  QStringLiteral("data"),
                                  QStringLiteral("cache"),
                                  QStringLiteral("home"),
                                  QStringLiteral("profile")})
        QVERIFY(QDir().mkpath(root.filePath(name)));
      manifest = root.filePath(QStringLiteral("isolation-manifest.json"));
    }

    QJsonObject base() const {
      return {{"schema", 2},
              {"mode", QStringLiteral("with-fcitx")},
              {"token", token},
              {"uid", int(getuid())},
              {"runId", QStringLiteral("synthetic-negative-proof")},
              {"ownedRoot", root.path()},
              {"DBUS_SESSION_BUS_ADDRESS",
               QStringLiteral("unix:path=/foreign/session-bus")},
              {"XDG_RUNTIME_DIR", root.filePath("runtime")},
              {"XDG_CONFIG_HOME", root.filePath("config")},
              {"XDG_DATA_HOME", root.filePath("data")},
              {"XDG_CACHE_HOME", root.filePath("cache")},
              {"HOME", root.filePath("home")},
              {"WAYLAND_DISPLAY", QStringLiteral("wayland-test")},
              {"LM_LO_PROFILE", root.filePath("profile")}};
    }

    void write(const QJsonObject &object) const {
      QFile file(manifest);
      QVERIFY(file.open(QIODevice::WriteOnly));
      QCOMPARE(file.write(QJsonDocument(object).toJson()),
               QJsonDocument(object).toJson().size());
    }

    void installEnvironment(const QJsonObject &object) const {
      qputenv("LM_GUI_TEST_ISOLATION_MANIFEST", manifest.toUtf8());
      qputenv("LM_GUI_TEST_ISOLATION_TOKEN", token.toUtf8());
      for (const char *key : {"DBUS_SESSION_BUS_ADDRESS", "XDG_RUNTIME_DIR",
                              "XDG_CONFIG_HOME", "XDG_DATA_HOME",
                              "XDG_CACHE_HOME", "HOME", "WAYLAND_DISPLAY",
                              "LM_LO_PROFILE"})
        qputenv(key, object.value(QLatin1String(key)).toString().toUtf8());
    }
  };

private slots:
  void missingManifestFailsClosed() {
    qunsetenv("LM_GUI_TEST_ISOLATION_MANIFEST");
    qunsetenv("LM_GUI_TEST_ISOLATION_TOKEN");
    const auto proof = lm::test::verifyGuiTestIsolation();
    QVERIFY(!proof.valid);
    QVERIFY(proof.error.contains("absent"));
  }

  void markerAloneFailsClosed() {
    qputenv("LM_GUI_TEST_ISOLATED", "1");
    qunsetenv("LM_GUI_TEST_ISOLATION_MANIFEST");
    qunsetenv("LM_GUI_TEST_ISOLATION_TOKEN");
    const auto proof = lm::test::verifyGuiTestIsolation();
    QVERIFY(!proof.valid);
    QVERIFY(proof.error.contains("manifest"));
  }

  void foreignFcitxPidFailsClosed() {
    QString error;
    QVERIFY(!lm::test::processMatchesIsolation(
        QCoreApplication::applicationPid(), QStringLiteral("fcitx5"), 1,
        QStringLiteral("PATH"), qEnvironmentVariable("PATH"), &error));
    QVERIFY(error.contains("identity") || error.contains("not fcitx5"));
  }

  void foreignRuntimeFailsClosed() {
    ManifestFixture fixture;
    auto manifest = fixture.base();
    fixture.write(manifest);
    fixture.installEnvironment(manifest);
    qputenv("XDG_RUNTIME_DIR", fixture.root.filePath("foreign-runtime").toUtf8());
    const auto proof = lm::test::verifyGuiTestIsolation();
    QVERIFY(!proof.valid);
    QVERIFY(proof.error.contains("XDG_RUNTIME_DIR"));
  }

  void mismatchedBusFailsClosed() {
    ManifestFixture fixture;
    const auto manifest = fixture.base();
    fixture.write(manifest);
    fixture.installEnvironment(manifest);
    const auto proof = lm::test::verifyGuiTestIsolation();
    QVERIFY(!proof.valid);
    QVERIFY(proof.error.contains("session bus socket"));
  }
};

QTEST_GUILESS_MAIN(GuiTestIsolationTests)
#include "GuiTestIsolationTests.moc"
