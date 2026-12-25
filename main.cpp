#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/StressModels.h"
#include "models/RecentDocuments.h"
#include "ui/UiLanguageController.h"
#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSet>
#include <QTimer>
#include <memory>
namespace {
QString classicDesktopStyleHint() {
  const auto platform = QGuiApplication::platformName();
#ifdef Q_OS_WIN
  if (platform == QStringLiteral("windows"))
    return QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
  if (platform == QStringLiteral("cocoa"))
    return QStringLiteral("macos");
#elif defined(Q_OS_LINUX)
  if (platform == QStringLiteral("xcb") || platform.startsWith(QStringLiteral("wayland"))) {
    const auto desktops = qgetenv("XDG_CURRENT_DESKTOP").toLower().split(':');
    const bool kde = desktops.contains("kde") || desktops.contains("plasma");
    const bool gnome = desktops.contains("gnome");
    if (kde != gnome)
      return kde ? QStringLiteral("breeze") : QStringLiteral("adwaita");
    if (!kde && qEnvironmentVariableIsEmpty("XDG_CURRENT_DESKTOP") &&
        qgetenv("QT_QPA_PLATFORMTHEME") == "kde")
      return QStringLiteral("breeze");
  }
#endif
  return QStringLiteral("qt-generic");
}

QString auditBundledQt() {
#ifdef Q_OS_LINUX
  QFile maps("/proc/self/maps");
  if (!maps.open(QIODevice::ReadOnly))
    return "Cannot audit bundled Qt mappings";
  const auto prefix = QFileInfo(QCoreApplication::applicationDirPath() + "/lib")
                          .canonicalFilePath() +
                      '/';
  QSet<QString> loaded;
  for (const auto &line : maps.readAll().split('\n')) {
    const auto slash = line.indexOf('/');
    if (slash < 0)
      continue;
    const auto path = QString::fromUtf8(line.mid(slash)).trimmed();
    if (!QFileInfo(path).fileName().startsWith("libQt6"))
      continue;
    if (!QFileInfo(path).canonicalFilePath().startsWith(prefix))
      return "Qt library outside bundled installation: " + path;
    loaded.insert(path);
  }
  if (loaded.isEmpty())
    return "No bundled Qt mappings found";
  qInfo().noquote() << "Validated Qt mappings:" << loaded.values().join('\n');
  return {};
#else
  return "Native bundled Qt mapping audit is unavailable on this platform";
#endif
}
} // namespace
int main(int argc, char **argv) {
  QQuickStyle::setStyle("Basic");
  QGuiApplication app(argc, argv);
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("ArchitectureLab");
  app.setApplicationDisplayName("LibreOffice Modern");
  app.setApplicationVersion(QStringLiteral(LM_APPLICATION_VERSION));
  QCommandLineParser parser;
  parser.addHelpOption();
  parser.addOption({"runtime", "LibreOffice runtime root", "directory"});
  parser.addOption(
      {"design-lab",
       "Open the explicitly labelled UI fixtures in the same shell"});
  parser.addOption(
      {"allow-system-runtime", "Explicit development-only system fallback"});
  parser.addOption({"smoke-output",
                    "Capture a real rendered frame and exit for validation",
                    "image"});
  parser.addPositionalArgument("document", "Local ODT or DOCX");
  parser.process(app);
  const auto documents = parser.positionalArguments();
  qmlRegisterType<lm::ModernDocumentView>("Lm.Native", 1, 0,
                                          "ModernDocumentView");
  qmlRegisterUncreatableType<lm::DocumentSession>(
      "Lm.Native", 1, 0, "DocumentSession", "C++ owns sessions");
  qmlRegisterUncreatableType<lm::CommandRegistry>(
      "Lm.Native", 1, 0, "CommandRegistry", "C++ owns commands");
  qmlRegisterUncreatableType<lm::Command>("Lm.Native", 1, 0, "Command",
                                          "Registry owns commands");
  lm::DocumentSession session(lm::RuntimeConfig::discover(
      parser.value("runtime"), parser.isSet("allow-system-runtime")));
  lm::CommandRegistry commands(&session);
  lm::CommandSearchModel search(&commands);
  lm::StressTableModel table;
  lm::StressListModel styles("Style", 50000), properties("Property", 100000);
  lm::StressTreeModel navigator;
  lm::RecentDocuments recentDocuments;
  QObject::connect(&session, &lm::DocumentSession::changed, &recentDocuments,
                   [&session, &recentDocuments] {
                     if (session.ready() && session.documentUrl().isLocalFile())
                       recentDocuments.recordDocument(session.documentUrl(),
                                                      session.readOnly());
                   });
  // Context properties must outlive the QML bindings, including on exit.
  std::unique_ptr<lm::UiLanguageController> uiLanguage;
  QQmlApplicationEngine engine;
  uiLanguage = std::make_unique<lm::UiLanguageController>(&engine);
  uiLanguage->restorePreference();
  auto *context = engine.rootContext();
  context->setContextProperty("uiLanguage", uiLanguage.get());
  context->setContextProperty("documentSession", &session);
  context->setContextProperty("commandRegistry", &commands);
  context->setContextProperty("commandSearchModel", &search);
  context->setContextProperty("tableModel", &table);
  context->setContextProperty("stylesModel", &styles);
  context->setContextProperty("propertiesModel", &properties);
  context->setContextProperty("navigatorModel", &navigator);
  context->setContextProperty("recentDocumentsModel", &recentDocuments);
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.setInitialProperties({
      {QStringLiteral("classicDesktopStyleHint"), classicDesktopStyleHint()},
      {QStringLiteral("automaticStartupDocument"),
       documents.isEmpty() && !parser.isSet("design-lab")},
  });
  engine.loadFromModule("LibreOfficeModern", "Main");
  if (engine.rootObjects().isEmpty())
    return 1;
  auto *rootObject = engine.rootObjects().first();
  if (qEnvironmentVariableIntValue("LM_RUNTIME_REQUIRE_MANIFEST") != 0 ||
      QFileInfo::exists(app.applicationDirPath() + "/package-manifest.json")) {
    if (const auto error = auditBundledQt(); !error.isEmpty()) {
      qCritical().noquote() << error;
      return 2;
    }
  }
  if (parser.isSet("design-lab")) {
    rootObject->setProperty("developmentToolsVisible", true);
    rootObject->setProperty("designMode", true);
  }
  if (parser.isSet("smoke-output")) {
    const auto output = parser.value("smoke-output");
    QObject::connect(&session, &lm::DocumentSession::changed, &app, [&] {
      if (!session.error().isEmpty()) {
        qCritical().noquote() << session.error();
        app.exit(2);
      }
    });
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    const bool fixture = parser.isSet("design-lab");
    const QPointer<lm::ModernDocumentView> view =
        rootObject->findChild<lm::ModernDocumentView *>("documentView");
    auto captured = std::make_shared<bool>(false);
    QObject::connect(
        window, &QQuickWindow::frameSwapped, window,
        [&app, &session, window, captured, output, fixture, view] {
          if (*captured)
            return;
          // A single batch may cover only the top of a high-DPI page.
          if (!fixture && (session.firstTileMs() < 0 || !view ||
                           !view->visibleTilesReady()))
            return;
          *captured = true;
          const auto frame = window->grabWindow();
          app.exit(!frame.isNull() && frame.save(output) ? 0 : 3);
        },
        Qt::QueuedConnection);
    QTimer::singleShot(30000, &app, [&] { app.exit(4); });
  }
  if (!documents.isEmpty()) {
    const auto previousEpoch = session.documentEpoch();
    session.open(QUrl::fromLocalFile(
        QFileInfo(documents.first()).absoluteFilePath()));
    if (!parser.isSet("design-lab") && session.documentEpoch() != previousEpoch)
      rootObject->setProperty("pendingDocumentFocusEpoch",
                              static_cast<double>(session.documentEpoch()));
  }
  return app.exec();
}
