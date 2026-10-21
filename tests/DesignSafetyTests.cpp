#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/RecentDocuments.h"
#include "models/StressModels.h"
#include "ui/UiLanguageController.h"
#include <QFile>
#include <QLibraryInfo>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <csignal>
#include <unistd.h>
#endif
class DesignSafetyTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<lm::CommandRegistry> commands;
  std::unique_ptr<lm::CommandSearchModel> search;
  std::unique_ptr<lm::RecentDocuments> recentDocuments;
  lm::StressTableModel table;
  lm::StressListModel styles{"Style", 50000}, properties{"Property", 100000};
  lm::StressTreeModel navigator;
  std::unique_ptr<QQmlApplicationEngine> engine;
  std::unique_ptr<lm::UiLanguageController> uiLanguage;
  QQuickWindow *window = nullptr;
  QString file;
  QStringList warnings;
  QQuickItem *findItem(const QString &name, QQuickItem *parent = nullptr) {
    if (!parent)
      parent = window->contentItem();
    if (parent->objectName() == name)
      return parent;
    for (auto *child : parent->childItems())
      if (auto *found = findItem(name, child))
        return found;
    return nullptr;
  }
  void click(const QString &name) {
    auto *item = findItem(name);
    QVERIFY2(item, qPrintable(name));
    QVERIFY(item->isEnabled());
    QTest::mouseClick(
        window, Qt::LeftButton, {},
        item->mapToScene(QPointF(item->width() / 2, item->height() / 2))
            .toPoint());
  }
  QObject *dialog() {
    return window->findChild<QObject *>("unsavedDocumentDialog");
  }
  QString selectedText() {
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    return selection.wait(3000) ? selection.first().first().toString()
                                : QString("<timeout>");
  }
private slots:
  void initTestCase() {
    QVERIFY(work.isValid());
    const auto source = qEnvironmentVariable("LM_TEST_DOCUMENT");
    QVERIFY2(QFile::exists(source),
             "LM_TEST_DOCUMENT must point to the generated validation ODT");
    file = work.path() + "/保护 unsaved.odt";
    QVERIFY(QFile::copy(source, file));
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    QVERIFY2(config.validate().isEmpty(), qPrintable(config.validate()));
    session = std::make_unique<lm::DocumentSession>(config);
    commands = std::make_unique<lm::CommandRegistry>(session.get());
    search = std::make_unique<lm::CommandSearchModel>(commands.get());
    recentDocuments = std::make_unique<lm::RecentDocuments>(
        work.path() + "/recent-documents.json");
    connect(session.get(), &lm::DocumentSession::changed,
            recentDocuments.get(), [this] {
              if (session->ready() && session->documentUrl().isLocalFile())
                recentDocuments->recordDocument(session->documentUrl(),
                                                session->readOnly());
            });
    qmlRegisterType<lm::ModernDocumentView>("Lm.Native", 1, 0,
                                            "ModernDocumentView");
    qmlRegisterUncreatableType<lm::DocumentSession>(
        "Lm.Native", 1, 0, "DocumentSession", "Owned by C++");
    qmlRegisterUncreatableType<lm::CommandRegistry>(
        "Lm.Native", 1, 0, "CommandRegistry", "Owned by C++");
    qmlRegisterUncreatableType<lm::Command>("Lm.Native", 1, 0, "Command",
                                            "Owned by registry");
    engine = std::make_unique<QQmlApplicationEngine>();
    uiLanguage = std::make_unique<lm::UiLanguageController>(engine.get());
    connect(engine.get(), &QQmlEngine::warnings, this,
            [this](const QList<QQmlError> &errors) {
              for (const auto &error : errors)
                warnings.append(error.toString());
            });
    auto *context = engine->rootContext();
    context->setContextProperty("uiLanguage", uiLanguage.get());
    context->setContextProperty("documentSession", session.get());
    context->setContextProperty("commandRegistry", commands.get());
    context->setContextProperty("commandSearchModel", search.get());
    context->setContextProperty("tableModel", &table);
    context->setContextProperty("stylesModel", &styles);
    context->setContextProperty("propertiesModel", &properties);
    context->setContextProperty("navigatorModel", &navigator);
    context->setContextProperty("recentDocumentsModel", recentDocuments.get());
    engine->load(QUrl::fromLocalFile(QStringLiteral(LM_QML_DIR "/Main.qml")));
    QVERIFY2(!engine->rootObjects().isEmpty(), qPrintable(warnings.join('\n')));
    window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
    QVERIFY(window);
    window->requestActivate();
    QVERIFY(dialog());
    session->open(QUrl::fromLocalFile(file));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             15000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
  void commandPaletteRanksExactMatches() {
    search->setQuery("Delete Table");
    QCOMPARE(search->rowCount(), 2);
    const auto first =
        search->data(search->index(0, 0), lm::CommandRegistry::CommandRole)
            .value<lm::Command *>();
    const auto second =
        search->data(search->index(1, 0), lm::CommandRegistry::CommandRole)
            .value<lm::Command *>();
    QVERIFY(first && second);
    QCOMPARE(first->id, QString("writer.tableDeleteTable"));
    QCOMPARE(second->id, QString("writer.removeTableOfContents"));
    search->setQuery("");
  }
  void qtLinguistCatalogueRoundTrip() {
    QTemporaryDir catalogue;
    QVERIFY(catalogue.isValid());
    const auto tsPath = catalogue.filePath("weblate-round-trip_zh_CN.ts");
    const auto qmPath = catalogue.filePath("weblate-round-trip_zh_CN.qm");
    QFile ts(tsPath);
    QVERIFY(ts.open(QIODevice::WriteOnly));
    ts.write(R"(<?xml version="1.0" encoding="utf-8"?>
<!DOCTYPE TS>
<TS version="2.1" language="zh_CN" sourcelanguage="en">
<context><name>WeblateRoundTrip</name><message><source>Catalogue round trip</source><translation>目录往返</translation></message></context>
</TS>
)");
    ts.close();
    const auto lrelease = QLibraryInfo::path(QLibraryInfo::BinariesPath) +
                          QStringLiteral("/lrelease");
    QVERIFY2(QFile::exists(lrelease), qPrintable(lrelease));
    QCOMPARE(QProcess::execute(lrelease,
                               {tsPath, QStringLiteral("-qm"), qmPath}),
             0);
    QTranslator translator;
    QVERIFY(translator.load(qmPath));
    QVERIFY(QCoreApplication::installTranslator(&translator));
    auto remove = qScopeGuard(
        [&] { QCoreApplication::removeTranslator(&translator); });
    const QByteArray context("WeblateRoundTrip");
    const QByteArray source("Catalogue round trip");
    QCOMPARE(QCoreApplication::translate(context.constData(),
                                         source.constData()),
             QString::fromUtf8("目录往返"));
  }
  void noOpKeyboardDoesNotOpenProtection() {
    auto *view = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(view);
    view->forceActiveFocus();
    QSignalSpy protection(session.get(), &lm::DocumentSession::protectedAction);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_X, Qt::ControlModifier);
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    QTRY_VERIFY(!session->dirty());
    QVERIFY(!session->dirtyStateUnknown());
    QVERIFY(!dialog()->property("visible").toBool());
    QCOMPARE(protection.count(), 0);
  }
  void cancelAndSaveConfirmation() {
    session->paste("UiProtectedSaveMarker ");
    QVERIFY(session->dirty());
    QFile blocker(work.path() + "/save-parent-is-a-file");
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    blocker.write("blocking parent");
    blocker.close();
    QSignalSpy failed(session.get(), &lm::DocumentSession::saved);
    session->save(QUrl::fromLocalFile(blocker.fileName() + "/failed.odt"));
    QTRY_COMPARE_WITH_TIMEOUT(failed.count(), 1, 10000);
    QVERIFY(!failed.first().first().toBool());
    QVERIFY(session->dirty());
    QVERIFY(!session->error().isEmpty());
    auto *notice = findItem("documentErrorNotice");
    QVERIFY(notice);
    QTRY_VERIFY(notice->isVisible());
    session->close();
    QTRY_VERIFY(dialog()->property("visible").toBool());
    click("protectionCancel");
    QTRY_VERIFY(!dialog()->property("visible").toBool());
    QVERIFY(session->ready());
    QVERIFY(session->dirty());
    session->close();
    QTRY_VERIFY(dialog()->property("visible").toBool());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    click("protectionSave");
    QVERIFY(saved.wait(10000));
    QVERIFY(saved.first().first().toBool());
    QTRY_VERIFY(!dialog()->property("visible").toBool());
    QVERIFY(!session->ready());
    QVERIFY(!session->dirty());
    QVERIFY(!window->property("waitingForSave").toBool());
    QVERIFY(session->error().isEmpty());
    session->open(QUrl::fromLocalFile(file));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    session->command(".uno:SelectAll");
    QTRY_VERIFY_WITH_TIMEOUT(selectedText().contains("UiProtectedSaveMarker"),
                             5000);
  }
  void crashRequiresExplicitDiscard() {
#ifdef Q_OS_UNIX
    session->paste("UiUnsavedCrashMarker ");
    QVERIFY(session->dirty());
    const auto oldPid = session->engineProcessId();
    QVERIFY(oldPid > 0);
    QCOMPARE(::kill(static_cast<pid_t>(oldPid), SIGKILL), 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !session->error().isEmpty(),
                             5000);
    QVERIFY(session->dirty());
    QVERIFY(session->recoveryRequired());
    session->open(QUrl::fromLocalFile(file));
    QTRY_VERIFY(dialog()->property("visible").toBool());
    auto *save = findItem("protectionSave");
    QVERIFY(save);
    QVERIFY(!save->isEnabled());
    click("protectionCancel");
    QTRY_VERIFY(!dialog()->property("visible").toBool());
    QVERIFY(session->dirty());
    QVERIFY(session->recoveryRequired());
    session->open(QUrl::fromLocalFile(file));
    QTRY_VERIFY(dialog()->property("visible").toBool());
    click("protectionDiscard");
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             15000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    QVERIFY(session->engineProcessId() != oldPid);
    QVERIFY(!session->dirty());
    QVERIFY(!session->recoveryRequired());
    session->command(".uno:SelectAll");
    QTRY_VERIFY_WITH_TIMEOUT(selectedText().contains("UiProtectedSaveMarker"),
                             5000);
    QVERIFY(!selectedText().contains("UiUnsavedCrashMarker"));
#else
    QSKIP("Process termination fixture requires a supported platform adapter");
#endif
  }
  void windowCloseCancelAndDiscard() {
    session->paste("UiWindowCloseMarker ");
    QVERIFY(session->dirty());
    window->close();
    QTRY_VERIFY(dialog()->property("visible").toBool());
    QVERIFY(window->isVisible());
    click("protectionCancel");
    QTRY_VERIFY(!dialog()->property("visible").toBool());
    QVERIFY(window->isVisible());
    QVERIFY(session->dirty());
    window->close();
    QTRY_VERIFY(dialog()->property("visible").toBool());
    click("protectionDiscard");
    QTRY_VERIFY(!window->isVisible());
    QVERIFY(!session->dirty());
  }
  void cleanupTestCase() {
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    if (window)
      window->hide();
    engine.reset();
    uiLanguage.reset();
    recentDocuments.reset();
    search.reset();
    commands.reset();
    session.reset();
  }
};
int main(int argc, char **argv) {
  QQuickStyle::setStyle("Basic");
  QGuiApplication app(argc, argv);
  app.setQuitOnLastWindowClosed(false);
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("DesignSafetyTests");
  DesignSafetyTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "DesignSafetyTests.moc"
