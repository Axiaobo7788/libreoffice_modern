#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/StressModels.h"
#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
int main(int argc, char **argv) {
  QQuickStyle::setStyle("Basic");
  QGuiApplication app(argc, argv);
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("ArchitectureLab");
  QCommandLineParser parser;
  parser.addHelpOption();
  parser.addOption({"runtime", "LibreOffice runtime root", "directory"});
  parser.addOption(
      {"allow-system-runtime", "Explicit development-only system fallback"});
  parser.addOption({"smoke-output",
                    "Capture a real rendered frame and exit for validation",
                    "image"});
  parser.addPositionalArgument("document", "Local ODT or DOCX");
  parser.process(app);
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
  QQmlApplicationEngine engine;
  auto *context = engine.rootContext();
  context->setContextProperty("documentSession", &session);
  context->setContextProperty("commandRegistry", &commands);
  context->setContextProperty("commandSearchModel", &search);
  context->setContextProperty("tableModel", &table);
  context->setContextProperty("stylesModel", &styles);
  context->setContextProperty("propertiesModel", &properties);
  context->setContextProperty("navigatorModel", &navigator);
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.loadFromModule("LibreOfficeModern", "Main");
  if (engine.rootObjects().isEmpty())
    return 1;
  if (parser.isSet("smoke-output")) {
    const auto output = parser.value("smoke-output");
    QObject::connect(&session, &lm::DocumentSession::changed, &app, [&] {
      if (!session.error().isEmpty()) {
        qCritical().noquote() << session.error();
        app.exit(2);
      }
    });
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    auto captured = std::make_shared<bool>(false);
    QObject::connect(window, &QQuickWindow::frameSwapped, &app,
                     [&, window, captured, output] {
                       if (*captured || session.firstTileMs() < 0)
                         return;
                       *captured = true;
                       QTimer::singleShot(0, &app, [&, window, output] {
                         const auto frame = window->grabWindow();
                         app.exit(!frame.isNull() && frame.save(output) ? 0
                                                                        : 3);
                       });
                     });
    QTimer::singleShot(30000, &app, [&] { app.exit(4); });
  }
  if (!parser.positionalArguments().isEmpty())
    session.open(QUrl::fromLocalFile(
        QFileInfo(parser.positionalArguments().first()).absoluteFilePath()));
  return app.exec();
}
