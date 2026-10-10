#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/StressModels.h"
#include <QAccessible>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
class DesignLabTests : public QObject {
  Q_OBJECT
  QTemporaryDir temporary;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<lm::CommandRegistry> commands;
  std::unique_ptr<lm::CommandSearchModel> search;
  lm::StressTableModel table;
  lm::StressListModel styles{"Style", 50000}, properties{"Property", 100000};
  lm::StressTreeModel navigator;
  std::unique_ptr<QQmlApplicationEngine> engine;
  std::unique_ptr<QObject> theme;
  QQuickWindow *window = nullptr;
  QString evidence;
  QStringList warnings;
  int captures = 0;
  void capture(const QString &name) {
    window->update();
    QTest::qWait(25);
    const auto image = window->grabWindow();
    QVERIFY2(!image.isNull(), qPrintable(name));
    QVERIFY(image.save(evidence + "/" + name + ".png"));
    ++captures;
  }
  void configure(int skin, int density, bool dark, bool contrast,
                 const QString &language, int mode = 0) {
    QVERIFY(QMetaObject::invokeMethod(
        theme.get(), "configure", Q_ARG(QVariant, skin),
        Q_ARG(QVariant, density), Q_ARG(QVariant, dark),
        Q_ARG(QVariant, contrast), Q_ARG(QVariant, language),
        Q_ARG(QVariant, mode)));
    if (auto *design = window->findChild<QQuickItem *>("designLab"))
      design->setProperty("fixtureColor", theme->property("foreground"));
  }
  QQuickItem *findItem(const QString &name, QQuickItem *parent = nullptr) {
    if (!parent)
      parent = window->contentItem();
    if (parent->objectName() == name)
      return parent;
    for (auto *child : parent->childItems())
      if (auto *match = findItem(name, child))
        return match;
    return nullptr;
  }
  void checkLabels(QQuickItem *parent) {
    if (parent->isVisible() && parent->property("labelClipped").isValid())
      QVERIFY2(!parent->property("labelClipped").toBool(),
               qPrintable(parent->objectName() + ": " +
                          parent->property("text").toString()));
    for (auto *child : parent->childItems())
      checkLabels(child);
  }
  void click(const QString &name) {
    auto *item = findItem(name);
    QVERIFY2(item, qPrintable(name));
    QTest::mouseClick(
        window, Qt::LeftButton, {},
        item->mapToScene(QPointF(item->width() / 2, item->height() / 2))
            .toPoint());
  }
  static double luminance(const QColor &c) {
    auto linear = [](double v) {
      return v <= 0.04045 ? v / 12.92 : std::pow((v + .055) / 1.055, 2.4);
    };
    return .2126 * linear(c.redF()) + .7152 * linear(c.greenF()) +
           .0722 * linear(c.blueF());
  }
  static double ratio(const QColor &a, const QColor &b) {
    auto x = luminance(a), y = luminance(b);
    return (std::max(x, y) + .05) / (std::min(x, y) + .05);
  }
private slots:
  void initTestCase() {
    QVERIFY(temporary.isValid());
    evidence = qEnvironmentVariable(
        "LM_DESIGN_EVIDENCE",
        QStringLiteral(LM_QML_DIR "/../../.local/design-lab"));
    QVERIFY(QDir().mkpath(evidence));
    auto runtime = lm::RuntimeConfig::discover();
    runtime.profile = temporary.path() + "/profile";
    session = std::make_unique<lm::DocumentSession>(runtime);
    commands = std::make_unique<lm::CommandRegistry>(session.get());
    search = std::make_unique<lm::CommandSearchModel>(commands.get());
    qmlRegisterType<lm::ModernDocumentView>("Lm.Native", 1, 0,
                                            "ModernDocumentView");
    qmlRegisterUncreatableType<lm::DocumentSession>(
        "Lm.Native", 1, 0, "DocumentSession", "Owned by C++");
    qmlRegisterUncreatableType<lm::CommandRegistry>(
        "Lm.Native", 1, 0, "CommandRegistry", "Owned by C++");
    qmlRegisterUncreatableType<lm::Command>("Lm.Native", 1, 0, "Command",
                                            "Owned by registry");
    engine = std::make_unique<QQmlApplicationEngine>();
    connect(engine.get(), &QQmlEngine::warnings, this,
            [this](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings.append(e.toString());
            });
    auto *context = engine->rootContext();
    context->setContextProperty("documentSession", session.get());
    context->setContextProperty("commandRegistry", commands.get());
    context->setContextProperty("commandSearchModel", search.get());
    context->setContextProperty("tableModel", &table);
    context->setContextProperty("stylesModel", &styles);
    context->setContextProperty("propertiesModel", &properties);
    context->setContextProperty("navigatorModel", &navigator);
    engine->load(QUrl::fromLocalFile(QStringLiteral(LM_QML_DIR "/Main.qml")));
    QVERIFY2(!engine->rootObjects().isEmpty(), qPrintable(warnings.join('\n')));
    window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
    QVERIFY(window);
    QTRY_VERIFY(window->isVisible());
    window->requestActivate();
    QQmlComponent harness(engine.get());
    harness.setData(
        "import QtQuick; import 'components'; QtObject { property color "
        "foreground: LmTheme.text; property color surface: LmTheme.surface; "
        "property color muted: LmTheme.muted; property color accent: "
        "LmTheme.accent; property color outline: LmTheme.border; property "
        "color selected: LmTheme.selected; property color errorColor: "
        "LmTheme.error; property color warningColor: LmTheme.warning; property "
        "int targetHeight: LmTheme.controlHeight; property bool effectiveDark: "
        "LmTheme.effectiveDark; function configure(s,d,n,h,l,m) { "
        "LmTheme.skin=s; LmTheme.density=d; LmTheme.colorMode=m; "
        "LmTheme.dark=n; LmTheme.highContrast=h; LmTheme.language=l } }",
        QUrl::fromLocalFile(
            QStringLiteral(LM_QML_DIR "/DesignThemeHarness.qml")));
    theme.reset(harness.create());
    QVERIFY2(theme, qPrintable(harness.errorString()));
  }
  void fixtureBoundaryAndStates() {
    QVERIFY(!window->property("inspectorOpen").toBool());
    QVERIFY(!window->property("designMode").toBool());
    QVERIFY(!session->ready());
    auto *bold = window->findChild<QQuickItem *>("tool-writer.bold");
    QVERIFY(bold);
    QVERIFY(!bold->isEnabled());
    click("designLabEntry");
    QTRY_VERIFY(window->property("designMode").toBool());
    auto *fixture = window->findChild<QQuickItem *>("fixtureText");
    QVERIFY(fixture);
    auto *iface = QAccessible::queryAccessibleInterface(fixture);
    QVERIFY(iface);
    QVERIFY(iface->text(QAccessible::Name).contains("fixture"));
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    for (int scenario = 0; scenario < 8; ++scenario) {
      click(QString("scenario-%1").arg(scenario));
      QCOMPARE(window->property("designScenario").toInt(), scenario);
      QVERIFY(!window->property("inspectorOpen").toBool());
      capture(QString("scenario-%1").arg(scenario));
    }
    QCOMPARE(
        triggered.size(),
        0); // fixture changes cannot invoke unimplemented Writer operations
    QCOMPARE(session->engineProcessId(), qint64(0));
    window->setProperty("designScenario", 1);
    QTest::qWait(25);
    click("fixtureSelectionButton");
    QTRY_VERIFY(!fixture->property("selectedText").toString().isEmpty());
    QVERIFY(fixture->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QVERIFY(window->activeFocusItem());
    QVERIFY(window->activeFocusItem() != fixture);
    auto *font = findItem("fixtureFontPicker");
    QVERIFY(font);
    font->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    auto *design = window->findChild<QQuickItem *>("designLab");
    QVERIFY(design);
    QTRY_COMPARE(design->property("fixtureFont").toString(),
                 QString("Liberation Sans"));
    click("fixtureColorPicker");
    QTest::qWait(25);
    click("fixtureColorPicker-color-2");
    QTRY_COMPARE(design->property("fixtureColor").value<QColor>(),
                 QColor("#a32c28"));
    auto *selectionButton = findItem("fixtureSelectionButton");
    QVERIFY(selectionButton);
    const auto point = selectionButton
                           ->mapToScene(QPointF(selectionButton->width() / 2,
                                                selectionButton->height() / 2))
                           .toPoint();
    QTest::mouseMove(window, point);
    QTRY_VERIFY(selectionButton->property("hovered").toBool());
    QTest::mousePress(window, Qt::LeftButton, {}, point);
    QVERIFY(selectionButton->property("down").toBool());
    QTest::mouseRelease(window, Qt::LeftButton, {}, point);
    QVERIFY(!selectionButton->property("down").toBool());
    capture("fixture-selection-font-color");
    window->setProperty("designScenario", 4);
    QTest::qWait(25);
    click("fixtureNavigatorToggle");
    click("fixtureInspectorToggle");
    QVERIFY(design->property("navigatorOpen").toBool());
    QVERIFY(design->property("inspectorOpen").toBool());
    capture("fixture-panels-open");
    auto *inspectorFont = findItem("fixtureInspectorFontPicker");
    QVERIFY(inspectorFont);
    QCOMPARE(inspectorFont->property("currentText").toString(),
             QString("Liberation Sans"));
    QCOMPARE(findItem("fixtureColorPicker")
                 ->property("selectedColor")
                 .value<QColor>(),
             QColor("#a32c28"));
    QCOMPARE(triggered.size(), 0);
    window->setProperty("designScenario", 2);
    QTest::qWait(25);
    QVERIFY(!window->property("inspectorOpen").toBool());
  }
  void themesSizesAndContrast() {
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 7);
    const QList<QSize> sizes{{1440, 900}, {1280, 800}, {800, 800}, {390, 760}};
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true})
          for (const auto &size : sizes)
            for (const auto &language : {QString("en"), QString("zh")}) {
              configure(skin, density, dark, false, language);
              window->resize(size);
              QTest::qWait(10);
              const auto fg = theme->property("foreground").value<QColor>(),
                         bg = theme->property("surface").value<QColor>();
              QVERIFY(ratio(fg, bg) >= 4.5);
              QVERIFY(ratio(theme->property("muted").value<QColor>(), bg) >=
                      4.5);
              QVERIFY(ratio(theme->property("accent").value<QColor>(), bg) >=
                      3);
              QVERIFY(ratio(theme->property("outline").value<QColor>(), bg) >=
                      3);
              QVERIFY(ratio(fg, theme->property("selected").value<QColor>()) >=
                      4.5);
              QVERIFY(ratio(theme->property("errorColor").value<QColor>(),
                            bg) >= 4.5);
              QVERIFY(ratio(theme->property("warningColor").value<QColor>(),
                            bg) >= 4.5);
              if (density == 2)
                QCOMPARE(theme->property("targetHeight").toInt(), 48);
              auto *canvas = window->findChild<QQuickItem *>("fixtureCanvas");
              QVERIFY(canvas);
              QVERIFY(canvas->width() >= 100);
              QVERIFY(canvas->height() >= 150);
              auto *entry = window->findChild<QQuickItem *>("designLabEntry");
              QVERIFY(entry);
              const auto rect = entry->mapRectToScene(
                  QRectF(0, 0, entry->width(), entry->height()));
              QVERIFY(rect.left() >= 0 && rect.right() <= window->width() + 1);
              checkLabels(window->contentItem());
              capture(QString("skin-%1-density-%2-dark-%3-%4x%5-%6")
                          .arg(skin)
                          .arg(density)
                          .arg(dark)
                          .arg(size.width())
                          .arg(size.height())
                          .arg(language));
            }
    for (bool dark : {false, true}) {
      configure(0, 2, dark, true, "zh");
      QVERIFY(ratio(theme->property("foreground").value<QColor>(),
                    theme->property("surface").value<QColor>()) >= 4.5);
      QVERIFY(ratio(theme->property("accent").value<QColor>(),
                    theme->property("surface").value<QColor>()) >= 3);
      capture(QString("high-contrast-%1").arg(dark));
    }
    configure(0, 0, false, false, "en", 2);
    capture("follow-system");
  }
  void popupKeyboardAndFocus() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designScenario", 1);
    QTest::qWait(25);
    auto *colorPicker = findItem("fixtureColorPicker");
    QVERIFY(colorPicker);
    colorPicker->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(window->activeFocusItem() &&
                window->activeFocusItem()->objectName().startsWith(
                    "fixtureColorPicker-color-"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(colorPicker->hasActiveFocus());
    auto *dialog = window->findChild<QObject *>("designSpecimenDialog");
    QVERIFY(dialog);
    QMetaObject::invokeMethod(dialog, "open");
    QTRY_VERIFY(dialog->property("visible").toBool());
    capture("dialog-open");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    auto *palette = window->findChild<QObject *>("commandPalette");
    QVERIFY(palette);
    QMetaObject::invokeMethod(palette, "open");
    QTRY_VERIFY(palette->property("visible").toBool());
    auto *field = window->findChild<QQuickItem *>("paletteSearch");
    QVERIFY(field);
    QTRY_VERIFY(field->hasActiveFocus());
    capture("palette-open");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!palette->property("visible").toBool());
    QVERIFY(!session->ready());
    QVERIFY(!commands->get("writer.bold")->enabled);
  }
  void cleanupTestCase() {
    if (!window) {
      theme.reset();
      engine.reset();
      search.reset();
      commands.reset();
      session.reset();
      return;
    }
    QFile report(evidence + "/report.json");
    QVERIFY(report.open(QIODevice::WriteOnly));
    report.write(
        QJsonDocument(
            QJsonObject{
                {"captures", captures},
                {"dpr", window->devicePixelRatio()},
                {"qmlWarnings", QJsonArray::fromStringList(warnings)},
                {"scope", "Design fixtures and real semantic shell; live LOK "
                          "is covered by architecture-runtime"}})
            .toJson());
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    window->hide();
    theme.reset();
    engine.reset();
    search.reset();
    commands.reset();
    session.reset();
  }
};
int main(int argc, char **argv) {
  QQuickStyle::setStyle("Basic");
  QGuiApplication app(argc, argv);
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("DesignLabTests");
  DesignLabTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "DesignLabTests.moc"
