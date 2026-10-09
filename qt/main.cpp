#include "document/ModernDocumentView.h"
#include "models/StressModels.h"
#include <QCommandLineParser>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
int main(int argc, char **argv) {
  QGuiApplication app(argc, argv);
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("ArchitectureLab");
  QCommandLineParser parser;
  parser.addHelpOption();
  parser.addOption({"runtime", "LibreOffice runtime root", "directory"});
  parser.addOption(
      {"allow-system-runtime", "Explicit development-only system fallback"});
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
  lm::StressTableModel table;
  lm::StressListModel styles("Style", 50000), properties("Property", 100000);
  lm::StressTreeModel navigator;
  QQmlApplicationEngine engine;
  auto *context = engine.rootContext();
  context->setContextProperty("documentSession", &session);
  context->setContextProperty("commandRegistry", &commands);
  context->setContextProperty("tableModel", &table);
  context->setContextProperty("stylesModel", &styles);
  context->setContextProperty("propertiesModel", &properties);
  context->setContextProperty("navigatorModel", &navigator);
  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.loadFromModule("LibreOfficeModern", "Main");
  if (!parser.positionalArguments().isEmpty())
    session.open(QUrl::fromLocalFile(
        QFileInfo(parser.positionalArguments().first()).absoluteFilePath()));
  return app.exec();
}
