#define LOK_USE_UNSTABLE_API
#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/StressModels.h"
#include "models/RecentDocuments.h"
#include "ui/UiLanguageController.h"
#include <QAbstractItemModel>
#include <QAccessible>
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QClipboard>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMetaEnum>
#include <QMimeData>
#include <QPointer>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QWheelEvent>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
#include <QProcess>
#ifdef Q_OS_UNIX
#include <csignal>
#endif
#include <algorithm>
class DesignExternalUrlCapture : public QObject {
  Q_OBJECT
public:
  QList<QUrl> urls;
  Q_INVOKABLE void capture(const QUrl &url) { urls.append(url); }
};
class DesignLabTests : public QObject {
  Q_OBJECT
  QTemporaryDir temporary;
  std::unique_ptr<lm::DocumentSession> session;
  std::unique_ptr<lm::CommandRegistry> commands;
  std::unique_ptr<lm::CommandSearchModel> search;
  std::unique_ptr<lm::RecentDocuments> recentDocuments;
  lm::StressTableModel table;
  lm::StressListModel styles{"Style", 50000}, properties{"Property", 100000};
  lm::StressTreeModel navigator;
  std::unique_ptr<QQmlApplicationEngine> engine;
  std::unique_ptr<lm::UiLanguageController> uiLanguage;
  std::unique_ptr<QObject> theme;
  QQuickWindow *window = nullptr;
  QString evidence;
  QStringList warnings;
  int captures = 0;
  QJsonArray captureMetadata;
  void capture(const QString &name, bool preservePointer = false, QQuickWindow *surface = nullptr) {
    if (!surface) surface = window;
    if (!preservePointer)
      QTest::mouseMove(window, QPoint(15, window->height() - 15));
    surface->update();
    QTest::qWait(25);
    const auto image = surface->grabWindow();
    QVERIFY2(!image.isNull(), qPrintable(name));
    QVERIFY(image.save(evidence + "/" + name + ".png"));
    captureMetadata.append(QJsonObject{
        {"file", name + ".png"},
        {"scenario", name},
        {"layoutMode", (!window->property("designMode").toBool() ||
                        window->property("designScenario").toInt() == 8)
                           ? "classic-reference"
                           : "design-fixture"},
        {"skin", theme->property("skinIndex").toInt() == 0 ? "lo-modern"
                                                           : "material-3"},
        {"density",
         QStringList{"compact", "standard",
                     "touch"}[theme->property("densityIndex").toInt()]},
        {"colorMode",
         theme->property("effectiveDark").toBool() ? "dark" : "light"},
        {"highContrast", theme->property("contrastMode").toBool()},
        {"language", theme->property("languageCode").toString()},
        {"systemLocale", QLocale::system().name()},
        {"surfaceType", surface==window ? "application" : "qt-file-dialog"},
        {"viewportWidth", surface->width()},
        {"viewportHeight", surface->height()},
        {"actualDpr", surface->devicePixelRatio()},
        {"pixelWidth", image.width()},
        {"pixelHeight", image.height()},
        {"standardToolbarEntries", QJsonArray::fromStringList(
             toolbarSequence("classicStandardToolbar"))},
        {"formatToolbarEntries", QJsonArray::fromStringList(
             toolbarSequence("classicFormatToolbar"))},
        {"changesToolbarEntries", QJsonArray::fromStringList(
             toolbarSequence("classicTrackChangesToolbar"))},
        {"documentKind",
         session->ready() ? "controlled-live-writer" : "ui-fixture"},
        {"qtVersion", qVersion()},
        {"platform", QGuiApplication::platformName()},
        {"renderer", qEnvironmentVariable("QT_QUICK_BACKEND", "default")}});
    ++captures;
  }
  QQuickItem *visibleFileNameField() {
      // Reopening a platform dialog can retain hidden QObject-owned controls.
      // Select its currently rendered surface, not the first historical child.
      for (auto *item:window->findChildren<QQuickItem *>("fileNameTextField")) {
        if (!item->isVisible() || !item->window() || !item->window()->isVisible()) continue;
        bool opening=false;
        for (auto *owner=item->parent(); owner && owner!=window; owner=owner->parent())
          if (owner->property("opened").isValid() && !owner->property("opened").toBool()) opening=true;
        if (!opening) { waitForFilePickerModel(item); return item; }
      }
      return nullptr;
  }

  void waitForFilePickerModel(QQuickItem *filename) {
    // Qt's FolderListModel is asynchronous. A visible QObject editor can
    // precede the first frame and filter-model delegate selection. Wait for
    // the actual rendered list before typing, rather than testing input
    // against a model reset that the user has not seen yet.
    auto *surface=filename->window(); QVERIFY(surface);
    QVERIFY(!surface->grabWindow().isNull());
    QQuickItem *list=nullptr;
    for(auto *item:surface->findChildren<QQuickItem *>("fileDialogListView"))
      if(item->isVisible() && item->window()==surface) {list=item;break;}
    QVERIFY(list);
    auto *model=list->property("model").value<QObject *>(); QVERIFY(model);
    const auto index=model->metaObject()->indexOfEnumerator("Status"); QVERIFY(index>=0);
    const auto ready=model->metaObject()->enumerator(index).keyToValue("Ready"); QVERIFY(ready>=0);
    QTRY_COMPARE(model->property("status").toInt(),ready);
    QTRY_COMPARE(list->property("count").toInt(),model->property("count").toInt());
    // A delegate/current-index update queued by Ready must also be delivered
    // before this public editor is used. A rendered frame is the boundary.
    QVERIFY(!surface->grabWindow().isNull());
  }

  QQuickItem *standardRoleButton(QQuickItem *parent, int role) {
      const auto visit = [&](auto &&self, QQuickItem *item) -> QQuickItem * {
        // Read the existing attached object: platform-generated standard
        // buttons do not necessarily have a QML context importing its type.
        // No private Qt header/API or translated button text is required.
        if (item->isVisible() && item->isEnabled())
          for (auto *attached:item->children())
            if (QByteArray(attached->metaObject()->className())=="QQuickDialogButtonBoxAttached" &&
                attached->property("buttonRole").toInt()==role) return item;
        for (auto *child:item->childItems()) if (auto *match=self(self,child)) return match;
        return nullptr;
      };
      return visit(visit,parent);
  }
  void pressRenderedButton(QQuickItem *button) {
      // A freshly opened fallback dialog can expose its QObject buttons
      // before the first frame has laid them out. Click the rendered geometry.
      QVERIFY2(button, "Rendered button must exist before interaction");
      button->ensurePolished();
      auto *surface=button->window();QVERIFY(surface);
      QVERIFY(!surface->grabWindow().isNull());
      QVERIFY(button->window()==surface);
      QVERIFY(button->width()>0 && button->height()>0);
      QTest::mouseClick(surface,Qt::LeftButton,{},
                       button->mapToScene(QPointF(button->width()/2,button->height()/2)).toPoint());
  }

  void configure(int skin, int density, bool dark, bool contrast,
                 const QString &language, int mode = 0) {
    QVERIFY(uiLanguage->setLocale(language == "zh" ? "zh_CN" : "en"));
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
    QQuickItem *first=nullptr,*attached=nullptr,*rendered=nullptr;
    const auto visit=[&](auto &&self,QQuickItem *item)->void {
      if(item->objectName()==name) {
        if(!first)first=item;
        if(item->window() && !attached)attached=item;
        if(item->window() && item->isVisible() && !rendered)rendered=item;
      }
      for(auto *child:item->childItems())self(self,child);
    };
    // Reused ListView delegates can remain detached children with their old
    // objectName. Prefer the currently rendered instance so adjacent menu
    // workflows cannot click a stale delegate whose window is already null.
    visit(visit,parent);
    return rendered ? rendered : attached ? attached : first;
  }
  void revealFormatEntries(QQuickItem *increase, QQuickItem *decrease, QQuickItem *bar) {
    // Product users reach clipped commands through the tested overflow menu.
    // Feature-specific tests still need the original delegate so they can
    // exercise the command itself; move only this private fixture viewport.
    const auto outside = [&] {
      return increase->mapToScene(QPointF()).x() < 0 ||
             decrease->mapToScene(QPointF(decrease->width(), 0)).x() > window->width();
    };
    if (outside()) {
      const double left = increase->mapToScene(QPointF()).x();
      const double right = decrease->mapToScene(QPointF(decrease->width(), 0)).x();
      const double maximum = bar->property("contentWidth").toDouble() - bar->width();
      QVERIFY(maximum > 0 && right-left <= bar->width());
      const double desired = std::clamp(bar->property("contentX").toDouble() +
                                       (left+right-bar->width())/2, 0.0, maximum);
      bar->setProperty("contentX", desired);
      QTRY_VERIFY(!bar->property("moving").toBool());
    }
    QVERIFY2(increase->mapToScene(QPointF()).x() >= 0,
             qPrintable(QString("toolbar left=%1 contentX=%2 viewport=%3")
                 .arg(increase->mapToScene(QPointF()).x()).arg(bar->property("contentX").toDouble()).arg(window->width())));
    QVERIFY(decrease->mapToScene(QPointF(decrease->width(), 0)).x() <= window->width());
  }
  void revealStandardToolbarButton(QQuickItem *button, QQuickItem *bar) {
    const auto outside = [&] {
      return button->mapToScene(QPointF()).x() < 0 ||
          button->mapToScene(QPointF(button->width(), 0)).x() >
              window->width();
    };
    for (int i = 0; i < 50 && outside(); ++i) {
      const auto scene =
          bar->mapToScene(QPointF(bar->width() / 2, bar->height() / 2));
      const int direction =
          button->mapToScene(QPointF()).x() < 0 ? 120 : -120;
      QWheelEvent wheel(scene, window->mapToGlobal(scene.toPoint()), QPoint(),
                        QPoint(direction, 0), Qt::NoButton, Qt::NoModifier,
                        Qt::NoScrollPhase, false);
      QGuiApplication::sendEvent(window, &wheel);
      QTRY_VERIFY(!bar->property("moving").toBool());
    }
    // The wheel path is the product interaction under test. A high-DPR
    // Flickable may stop one animation frame short after repeated data rows;
    // deterministically settle the same bounded viewport before asserting.
    if (outside()) {
      const double maximum = qMax(
          0.0, bar->property("contentWidth").toDouble() - bar->width());
      const double left = button->mapToScene(QPointF()).x();
      const double right =
          button->mapToScene(QPointF(button->width(), 0)).x();
      const double desired = std::clamp(
          bar->property("contentX").toDouble() +
              (left < 0 ? left : right - window->width()),
          0.0, maximum);
      bar->setProperty("contentX", desired);
      QTRY_VERIFY(!bar->property("moving").toBool());
    }
    QVERIFY(button->mapToScene(QPointF()).x() >= 0 &&
            button->mapToScene(QPointF(button->width(), 0)).x() <=
                window->width());
  }
  void checkLabels(QQuickItem *parent) {
    if (parent->isVisible() && parent->property("labelClipped").isValid())
      QVERIFY2(!parent->property("labelClipped").toBool(),
               qPrintable(parent->objectName() + ": " +
                          parent->property("text").toString()));
    for (auto *child : parent->childItems())
      checkLabels(child);
  }
  QList<QQuickItem *> toolbarEntries(QQuickItem *bar) {
    QList<QQuickItem *> entries;
    if (!bar)
      return entries;
    const auto collect = [&](auto &&self, QQuickItem *item) -> void {
      // Inspect the real Loader delegates, not a separate normalization model.
      if (item->property("entry").isValid() &&
          item->property("sourceComponent").isValid()) {
        entries.append(item);
        return;
      }
      for (auto *child : item->childItems())
        self(self, child);
    };
    collect(collect, bar);
    return entries;
  }
  static QVariant scriptVariant(const QVariant &value) {
    return value.metaType() == QMetaType::fromType<QJSValue>()
               ? value.value<QJSValue>().toVariant() : value;
  }
  QVariantMap toolbarEntry(QQuickItem *loader) {
    return scriptVariant(loader->property("entry")).toMap();
  }
  QStringList toolbarSequence(const QString &name) {
    QStringList result;
    for (auto *loader : toolbarEntries(findItem(name))) {
      const auto entry = toolbarEntry(loader);
      result.append(entry.value("separator").toBool()
                        ? "|" : entry.value("uno").toString());
    }
    return result;
  }
  void checkToolbarGroups(const QString &name, const QStringList &after) {
    auto *bar = findItem(name);
    QVERIFY(bar && bar->isVisible());
    const auto entries = toolbarEntries(bar);
    int separators = 0;
    for (auto *loader : entries)
      separators += toolbarEntry(loader).value("separator").toBool();
    QCOMPARE(separators, after.size());
    const auto raw = scriptVariant(bar->property("modelData")).toList();
    QVariantList expectedCommands, actualCommands;
    for (const auto &value : raw) {
      auto entry = value.toMap();
      if (entry.value("visible").toBool() &&
          !entry.value("separator").toBool()) {
        // registryId and children are presentation-layer wiring added by
        // resolveEntry(). The source identity assertion covers the immutable
        // official metadata/order; concrete registry bindings are exercised
        // through enabled/checked state and the feature workflows below.
        entry.remove("registryId");
        entry.remove("children");
        expectedCommands.append(entry);
      }
    }
    QStringList actualAfter;
    QString previousCommand;
    bool previousSeparator = true;
    for (auto *loader : entries) {
      QCOMPARE(loader->property("status").toInt(), 1); // Loader.Ready
      auto *item = loader->property("item").value<QQuickItem *>();
      QVERIFY(item);
      // The production ToolBox overflow path keeps every official entry
      // instantiated, but removes clipped entries from the direct toolbar
      // focus/accessibility surface. They remain available in the overflow
      // menu in the same source order.
      QVERIFY(item->isVisible() || loader->property("clipped").toBool());
      const auto entry = toolbarEntry(loader);
      if (entry.value("separator").toBool()) {
        QVERIFY(!previousSeparator); // No leading or adjacent separator.
        actualAfter.append(previousCommand);
        QCOMPARE(item->width(), 8.);
        QVERIFY(item->height() > 0);
      } else {
        // A composite toolbar entry may attach a verified runtime submenu to
        // an otherwise unchanged official reference item. Compare the source
        // identity/order without treating that presentation-only child model
        // as a mutation of the generated reference data.
        auto identity = entry;
        const bool composite = !identity.value("children").toList().isEmpty();
        identity.remove("children");
        identity.remove("registryId");
        actualCommands.append(identity);
        previousCommand = entry.value("uno").toString();
        const auto registryId = entry.value("registryId").toString();
        const auto *command = commands->get(registryId.isEmpty()
            ? previousCommand == ".uno:FontHeight" ? "writer.fontSize"
              : previousCommand == ".uno:CharFontName" ? "writer.fontName"
              : previousCommand == ".uno:StyleApply" ? "writer.paragraphStyle" : ""
            : registryId);
        const bool renderedCommandEnabled =
            item->property("commandEnabled").isValid()
                ? item->property("commandEnabled").toBool()
                : item->isEnabled();
        const bool lineSpacingAvailable =
            previousCommand == ".uno:LineSpacing" &&
            (commands->get("writer.lineSpacing1")->enabled ||
             commands->get("writer.lineSpacing15")->enabled ||
             commands->get("writer.lineSpacing2")->enabled);
        QCOMPARE(renderedCommandEnabled, command ? command->enabled
                   : previousCommand == ".uno:LineSpacing"
                     ? lineSpacingAvailable
                   : previousCommand == ".uno:TrackChangesBar"
                     ? true
                   : composite || previousCommand == ".uno:AddDirect"
                     || previousCommand == ".uno:OpenFromWriter");
        QCOMPARE(item->property("checked").toBool(),
                 command ? command->checked
                 : previousCommand == ".uno:TrackChangesBar"
                   ? findItem("classicChrome")
                         ->property("trackChangesToolbarVisible").toBool()
                   : false);
      }
      previousSeparator = entry.value("separator").toBool();
    }
    QVERIFY(entries.isEmpty() || !previousSeparator);
    QCOMPARE(actualCommands, expectedCommands); // All metadata/order unchanged.
    QCOMPARE(actualAfter, after); // Preserve each real group boundary.
  }
  void checkOfficialToolbarGroups() {
    checkToolbarGroups("classicStandardToolbar",
        {".uno:Save", ".uno:PrintPreview", ".uno:Paste",
         ".uno:FormatPaintbrush", ".uno:Redo", ".uno:ControlCodes",
         ".uno:DrawText", ".uno:CharmapControl", ".uno:InsertReferenceField",
         ".uno:TrackChangesBar"});
    checkToolbarGroups("classicFormatToolbar",
        {".uno:StyleNewByExample", ".uno:CharFontName", ".uno:FontHeight",
         ".uno:Strikeout", ".uno:SubScript", ".uno:ResetAttributes",
         ".uno:CharBackColor", ".uno:JustifyPara", ".uno:SetOutline",
         ".uno:DecrementIndent", ".uno:ParaspaceDecrease"});
  }
  void checkToolbarIcons(const QString &toolbar, const QString &inventory,
                         int expectedRendered,
                         int expectedInventory = -1) {
    auto *bar = findItem(toolbar);
    QVERIFY(bar);
    if (expectedInventory < 0)
      expectedInventory = expectedRendered;
    const auto mode = theme->property("effectiveDark").toBool() ? "dark" : "light";
    QFile sources(QStringLiteral(LM_QML_DIR "/../docs/ui/") + inventory);
    QVERIFY(sources.open(QIODevice::ReadOnly));
    QMap<QString, QString> hashes, identities;
    for (const auto &value : QJsonDocument::fromJson(sources.readAll()).object()
                                 .value("icons").toArray()) {
      const auto record = value.toObject();
      if (record.value("mode").toString() == mode) {
        const auto assetPath =
            QStringLiteral(LM_QML_DIR "/../") +
            record.value("asset").toString();
        QFile asset(assetPath);
        QVERIFY2(asset.open(QIODevice::ReadOnly), qPrintable(assetPath));
        const auto hash = QString::fromLatin1(QCryptographicHash::hash(
            asset.readAll(), QCryptographicHash::Sha256).toHex());
        QCOMPARE(hash, record.value("sha256").toString());
        hashes.insert(QFileInfo(assetPath).fileName(), hash);
        identities.insert(record.value("uno").toString(),
                          QFileInfo(assetPath).fileName());
      }
    }
    int count = 0;
    QList<QQuickItem *> icons;
    const auto collect = [&](auto &&self, QQuickItem *item) -> void {
      if (item->objectName() == "buttonIcon" && !item->property("source").toUrl().isEmpty())
        icons.append(item);
      for (auto *child : item->childItems())
        self(self, child);
    };
    // Loader-owned delegates follow visual ancestry, not QObject ownership.
    collect(collect, bar);
    for (auto *icon : icons) {
      ++count;
      QTRY_COMPARE(icon->property("status").toInt(), 1); // Image.Ready
      const auto source = icon->property("source").toUrl();
      QVERIFY(source.path().contains(QString("/colibre/%1/").arg(mode)));
      QFile asset(source.toLocalFile());
      QVERIFY(asset.open(QIODevice::ReadOnly));
      QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(
                   asset.readAll(), QCryptographicHash::Sha256).toHex()),
               hashes.value(QFileInfo(source.toLocalFile()).fileName()));
      QCOMPARE(icon->width(), 16.);
      QCOMPARE(icon->height(), 16.);
      QVERIFY(icon->property("sourceSize").toSize().width() >=
              std::ceil(16 * window->devicePixelRatio()));
      auto *button = icon->parentItem()->parentItem();
      QVERIFY(button);
      const auto entry = scriptVariant(button->property("entry")).toMap();
      QCOMPARE(QFileInfo(source.toLocalFile()).fileName(),
               identities.value(entry.value("uno").toString()));
      QVERIFY(icon->x() >= 0 && icon->y() >= 0);
      QVERIFY(icon->x() + icon->width() <= icon->parentItem()->width());
      QVERIFY(icon->y() + icon->height() <= icon->parentItem()->height());
      QCOMPARE(icon->opacity(), button->isEnabled() ? 1. : .4);
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    }
    QCOMPARE(count, expectedRendered);
    QCOMPARE(hashes.size(), expectedInventory);
  }
  void checkStandardIcons() {
    // SpellOnline is an official default-hidden Standard item. Its Colibre
    // asset remains packaged and provenance-checked while the 32 default
    // visible entries keep their unchanged official toolbar sequence.
    checkToolbarIcons("classicStandardToolbar", "classic-icon-sources.json",
                      32, 33);
  }
  void checkFormattingIcons() {
    checkToolbarIcons("classicFormatToolbar", "classic-format-icon-sources.json", 25);
    for (const auto &uno : {".uno:StyleApply", ".uno:CharFontName", ".uno:FontHeight"}) {
      auto *field = findItem(QString("classic-reference-") + uno);
      QVERIFY(field && !field->isEnabled());
      const auto entry = scriptVariant(field->property("entry")).toMap();
      QVERIFY(entry.value("registryId").toString().isEmpty());
      QVERIFY(field->property("editable").toBool());
      QVERIFY(field->property("editText").toString().isEmpty());
      QVERIFY(!field->findChild<QQuickItem *>("buttonIcon"));
    }
  }
  void checkChangesIcons() {
    checkToolbarIcons("classicTrackChangesToolbar",
                      "classic-changes-icon-sources.json", 16);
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
    recentDocuments = std::make_unique<lm::RecentDocuments>(
        temporary.path() + "/recent-documents.json");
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
              for (const auto &e : errors)
                warnings.append(e.toString());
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
    window->setProperty("developmentToolsVisible", true);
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
        "int targetHeight: LmTheme.controlHeight; property int skinIndex: "
        "LmTheme.skin; property int densityIndex: LmTheme.density; property "
        "bool contrastMode: LmTheme.highContrast; property string "
        "languageCode: uiLanguage.locale; property bool effectiveDark: "
        "LmTheme.effectiveDark; function configure(s,d,n,h,l,m) { "
        "LmTheme.skin=s; LmTheme.density=d; LmTheme.colorMode=m; "
        "LmTheme.dark=n; LmTheme.highContrast=h } }",
        QUrl::fromLocalFile(
            QStringLiteral(LM_QML_DIR "/DesignThemeHarness.qml")));
    theme.reset(harness.create());
    QVERIFY2(theme, qPrintable(harness.errorString()));
  }
  void fixtureBoundaryAndStates() {
    QVERIFY(!window->property("inspectorOpen").toBool());
    QVERIFY(!window->property("designMode").toBool());
    QVERIFY(!session->ready());
    auto *header = findItem("developmentHeader");
    auto *tabs = findItem("developmentDocumentTabs");
    auto *navigation = findItem("developmentNavigation");
    auto *chrome = findItem("classicChrome");
    QVERIFY(header && tabs && navigation && chrome);
    window->setProperty("developmentToolsVisible", false);
    QTRY_VERIFY(!header->isVisible());
    QTRY_VERIFY(!tabs->isVisible());
    QTRY_VERIFY(!navigation->isVisible());
    QTRY_COMPARE(chrome->mapToScene(QPointF()).y(), 0.0);
    capture("classic-production-shell");
    window->setProperty("developmentToolsVisible", true);
    QTRY_VERIFY(header->isVisible());
    QTRY_VERIFY(tabs->isVisible());
    QTRY_VERIFY(navigation->isVisible());
    auto *bold = findItem("tool-writer.bold");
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
    capture("fixture-hover", true);
    QTest::mousePress(window, Qt::LeftButton, {}, point);
    QVERIFY(selectionButton->property("down").toBool());
    capture("fixture-pressed", true);
    QTest::mouseRelease(window, Qt::LeftButton, {}, point);
    QVERIFY(!selectionButton->property("down").toBool());
    selectionButton->forceActiveFocus();
    capture("fixture-focus");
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
  void classicCollapsedSidebarRail() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    auto cleanup = qScopeGuard([&] {
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *rail = findItem("classicSidebarRail");
    auto *canvas = findItem("documentCanvas");
    auto *ruler = findItem("classicHorizontalRuler");
    auto *properties = findItem("classicSidebarRail-PropertyDeck");
    auto *styles = findItem("classicSidebarRail-StyleListDeck");
    auto *gallery = findItem("classicSidebarRail-GalleryDeck");
    auto *navigator = findItem("classicSidebarRail-NavigatorDeck");
    auto *page = findItem("classicSidebarRail-WriterPageDeck");
    auto *inspector = findItem("classicSidebarRail-InspectorDeck");
    auto *changes = findItem("classicSidebarRail-SwManageChangesDeck");
    auto *comments = findItem("classicSidebarRail-CommentsDeck");
    auto *accessibility = findItem("classicSidebarRail-A11yCheckDeck");
    auto *find = findItem("classicSidebarRail-FindDeck");
    auto *settings = findItem("classicSidebarRail-Menu");
    QVERIFY(rail && canvas && ruler && properties && styles && gallery && navigator &&
            page && inspector && changes && comments && accessibility && find && settings);
    QTRY_VERIFY(rail->isVisible());
    QTRY_VERIFY(ruler->isVisible());
    QCOMPARE(rail->width(), 60.);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 1220.);
    QTRY_COMPARE(canvas->width(), 1220.);
    QTRY_COMPARE(ruler->width(), 1220.);
    QCOMPARE(ruler->height(), 22.);
    QVERIFY(!ruler->property("stateAvailable").toBool());
    auto *rulerAccessible = QAccessible::queryAccessibleInterface(ruler);
    QVERIFY(rulerAccessible);
    QCOMPARE(rulerAccessible->text(QAccessible::Name),
             QString("Horizontal ruler"));
    QVERIFY(properties->isEnabled() && styles->isEnabled() &&
            navigator->isEnabled() && changes->isEnabled() &&
            comments->isEnabled());
    QVERIFY(!gallery->isEnabled() &&
            !page->isEnabled() && !inspector->isEnabled() &&
            !accessibility->isEnabled() && !find->isEnabled() &&
            !settings->isEnabled());
    auto *stylesAccessible = QAccessible::queryAccessibleInterface(styles);
    auto *galleryAccessible = QAccessible::queryAccessibleInterface(gallery);
    auto *navigatorAccessible =
        QAccessible::queryAccessibleInterface(navigator);
    QVERIFY(stylesAccessible && galleryAccessible && navigatorAccessible);
    QCOMPARE(stylesAccessible->text(QAccessible::Name), QString("Styles"));
    QCOMPARE(navigatorAccessible->text(QAccessible::Name),
             QString("Navigator"));
    QVERIFY(!navigatorAccessible->state().disabled);
    QVERIFY(navigatorAccessible->text(QAccessible::Description)
                .contains("Open Navigator"));
    QVERIFY(galleryAccessible->state().disabled);
    QVERIFY(galleryAccessible->text(QAccessible::Description)
                .contains("not implemented"));
    capture("classic-sidebar-collapsed");

    pressRenderedButton(styles);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *sidebar = findItem("classicSidebar");
    QVERIFY(sidebar && sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(), 1);
    QTRY_COMPARE(canvas->width(), 960.);
    QTRY_COMPARE(ruler->width(), 960.);
    QTRY_COMPARE(sidebar->mapToScene(QPointF()).x(), 960.);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 1220.);
    auto *titleBar = findItem("classicSidebarTitleBar");
    auto *title = findItem("classicSidebarDeckTitle");
    auto *close = findItem("classicSidebarClose");
    QVERIFY(titleBar && title && close && titleBar->isVisible() &&
            title->isVisible() && close->isVisible());
    QTRY_COMPARE(sidebar->mapToScene(QPointF()).y(),
                 canvas->mapToScene(QPointF()).y());
    QTRY_COMPARE(sidebar->height(), canvas->height());
    QTRY_COMPARE(titleBar->mapToScene(QPointF()).y(),
                 sidebar->mapToScene(QPointF()).y());
    QCOMPARE(title->property("text").toString(), QString("Styles"));
    QCOMPARE(findItem("classicSidebarDeck-1"), nullptr);
    auto *titleAccessible = QAccessible::queryAccessibleInterface(title);
    auto *closeAccessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(titleAccessible && closeAccessible &&
            !closeAccessible->state().disabled);
    QCOMPARE(titleAccessible->text(QAccessible::Name), QString("Styles"));
    QCOMPARE(closeAccessible->text(QAccessible::Name),
             QString("Close Sidebar Deck"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(title->property("text").toString(),
                 QString::fromUtf8("样式"));
    titleAccessible = QAccessible::queryAccessibleInterface(title);
    closeAccessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(titleAccessible && closeAccessible);
    QCOMPARE(titleAccessible->text(QAccessible::Name),
             QString::fromUtf8("样式"));
    QCOMPARE(closeAccessible->text(QAccessible::Name),
             QString::fromUtf8("关闭侧边栏面板"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(title->property("text").toString(), QString("Styles"));
    const QStringList familyIds{"Paragraph", "Character", "Frame",
                                "Page", "List", "Table"};
    const QStringList familyNames{"Paragraph Styles", "Character Styles",
                                  "Frame Styles", "Page Styles",
                                  "List Styles", "Table Styles"};
    QList<QQuickItem *> familyButtons;
    qreal previousFamilyX = -1;
    for (int index = 0; index < familyIds.size(); ++index) {
      auto *button = findItem("classicStylesFamily-" + familyIds[index]);
      QVERIFY(button && button->isVisible());
      familyButtons.append(button);
      const auto x = button->mapToScene(QPointF()).x();
      QVERIFY(x > previousFamilyX);
      previousFamilyX = x;
      QCOMPARE(button->isEnabled(), index == 0);
      QCOMPARE(button->property("checked").toBool(), index == 0);
      QVERIFY(button->property("iconSource").toString()
                  .endsWith("/light/style-family-" +
                            familyIds[index].toLower() + ".svg"));
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QCOMPARE(accessible->state().disabled, index != 0);
      QCOMPARE(accessible->state().checked, index == 0);
      QCOMPARE(accessible->text(QAccessible::Name),
               index == 0 ? familyNames[index]
                          : familyNames[index] + " — not implemented");
    }
    QCOMPARE(findItem("classicStylesParagraphFamily"), nullptr);
    capture("classic-sidebar-styles-open");

    configure(0, 0, true, false, "en");
    QTRY_VERIFY(familyButtons[0]->property("iconSource").toString()
                    .endsWith("/dark/style-family-paragraph.svg"));
    capture("classic-sidebar-styles-open-dark");
    configure(0, 0, false, false, "en");

    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1220.);
    QTRY_VERIFY(styles->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 960.);
    QTRY_COMPARE(title->property("text").toString(), QString("Styles"));
    QTRY_VERIFY(styles->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1220.);

    pressRenderedButton(comments);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 960.);
    QCOMPARE(sidebar->property("deck").toInt(), 4);
    QTRY_COMPARE(title->property("text").toString(), QString("Comments"));
    auto *commentList = findItem("classicCommentsList");
    QVERIFY(commentList && commentList->isVisible());
    capture("classic-sidebar-comments-open");
    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1220.);

    pressRenderedButton(properties);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 960.);
    QCOMPARE(sidebar->property("deck").toInt(), 0);
    QTRY_COMPARE(title->property("text").toString(), QString("Properties"));
    QTRY_COMPARE(titleBar->mapToScene(QPointF()).y(),
                 sidebar->mapToScene(QPointF()).y());
    const QStringList propertyItems{
        "classicSidebarFontFamily", "classicSidebarFontSize",
        "classicSidebar-writer.bold",
        "classicSidebar-writer.italic", "classicSidebar-writer.underline",
        "classicSidebar-writer.strikeout",
        "classicSidebar-writer.alignLeft", "classicSidebar-writer.alignCenter",
        "classicSidebar-writer.alignRight", "classicSidebar-writer.alignJustify",
        "classicSidebar-writer.bullets", "classicSidebar-writer.numbering"};
    for (const auto &name : propertyItems) {
      auto *item = findItem(name);
      QVERIFY2(item && item->isVisible(), qPrintable(name));
      QVERIFY2(!item->isEnabled(), qPrintable(name));
      auto *accessible = QAccessible::queryAccessibleInterface(item);
      QVERIFY2(accessible && !accessible->text(QAccessible::Name).isEmpty(),
               qPrintable(name));
      QVERIFY2(accessible->state().disabled, qPrintable(name));
    }
    for (const auto &headerName : {"classicSidebarCharacterHeader",
                                   "classicSidebarParagraphHeader"}) {
      auto *header = findItem(headerName);
      QVERIFY(header && header->isVisible());
      auto *accessible = QAccessible::queryAccessibleInterface(header);
      QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    }
    QCOMPARE(findItem("classicSidebarCharacterHeader")
                 ->property("title").toString(), QString("Character"));
    QCOMPARE(findItem("classicSidebarParagraphHeader")
                 ->property("title").toString(), QString("Paragraph"));
    QCOMPARE(findItem("classicSidebar-writer.bold")
                 ->property("text").toString(), QString());
    capture("classic-sidebar-properties-open");
    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 1220.);

    // The official 25.8.3.2 reference was captured at 1024 logical px and
    // still retains the desktop ruler and collapsed Sidebar icon strip.
    // This boundary is Classic-specific; narrower tablet layouts stay hidden.
    window->resize(1024, 800);
    QTRY_VERIFY(rail->isVisible());
    QTRY_VERIFY(ruler->isVisible());
    QCOMPARE(window->property("classicDesktopSurface").toBool(), true);
    QCOMPARE(window->property("desktopSidebarAvailable").toBool(), true);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 964.);
    QTRY_COMPARE(canvas->width(), 964.);
    QTRY_COMPARE(ruler->width(), 964.);
    capture("classic-sidebar-collapsed-1024");

    pressRenderedButton(styles);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_VERIFY(sidebar->isVisible());
    QTRY_COMPARE(canvas->width(), 704.);
    QTRY_COMPARE(sidebar->mapToScene(QPointF()).x(), 704.);
    QTRY_COMPARE(rail->mapToScene(QPointF()).x(), 964.);
    capture("classic-sidebar-styles-open-1024");
    pressRenderedButton(close);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QTRY_COMPARE(canvas->width(), 964.);

    window->resize(800, 800);
    QTRY_VERIFY(!rail->isVisible());
    QTRY_VERIFY(!ruler->isVisible());
    QCOMPARE(window->property("classicDesktopSurface").toBool(), false);
    QCOMPARE(window->property("desktopSidebarAvailable").toBool(), false);
  }
  void classicPropertiesSidebarWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/Properties Sidebar UI.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("blank validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-properties-sidebar-failure");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *properties = findItem("classicSidebarRail-PropertyDeck");
    QVERIFY(document && properties && properties->isEnabled());
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    for (char ch : QByteArray("Sidebar formatting"))
      QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.fontName")->stateObserved &&
                commands->get("writer.fontSize")->stateObserved);

    pressRenderedButton(properties);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *family = findItem("classicSidebarFontFamily");
    auto *size = findItem("classicSidebarFontSize");
    auto *bold = findItem("classicSidebar-writer.bold");
    auto *center = findItem("classicSidebar-writer.alignCenter");
    auto *bullets = findItem("classicSidebar-writer.bullets");
    QVERIFY(family && size && bold && center && bullets);
    QTRY_VERIFY(family->isVisible() && family->isEnabled() &&
                size->isVisible() && size->isEnabled() &&
                bold->isVisible() && bold->isEnabled() &&
                center->isVisible() && center->isEnabled() &&
                bullets->isVisible() && bullets->isEnabled());
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    auto *boldAccessible = QAccessible::queryAccessibleInterface(bold);
    auto *familyAccessible = QAccessible::queryAccessibleInterface(family);
    auto *sizeAccessible = QAccessible::queryAccessibleInterface(size);
    QVERIFY(boldAccessible && familyAccessible && sizeAccessible);
    QCOMPARE(boldAccessible->text(QAccessible::Name), QString("Bold"));
    QCOMPARE(familyAccessible->text(QAccessible::Name), QString("Font family"));
    QCOMPARE(sizeAccessible->text(QAccessible::Name), QString("Font size"));
    QVERIFY(boldAccessible->state().checkable &&
            !boldAccessible->state().checked);
    capture("classic-properties-sidebar-ready");

    auto *sidebar = findItem("classicSidebar");
    auto *characterHeader = findItem("classicSidebarCharacterHeader");
    auto *paragraphHeader = findItem("classicSidebarParagraphHeader");
    QVERIFY(sidebar && characterHeader && paragraphHeader);
    const auto assertInsideSidebar = [&](QQuickItem *item) {
      QVERIFY(item->mapToScene(QPointF()).x() >=
              sidebar->mapToScene(QPointF()).x());
      QVERIFY(item->mapToScene(QPointF(item->width(), 0)).x() <=
              sidebar->mapToScene(QPointF(sidebar->width(), 0)).x());
      QVERIFY(item->mapToScene(QPointF()).y() >=
              characterHeader->mapToScene(QPointF()).y());
    };
    const QList<QQuickItem *> responsiveItems{
        family, size, bold, center, bullets,
        findItem("classicSidebar-writer.italic"),
        findItem("classicSidebar-writer.underline"),
        findItem("classicSidebar-writer.strikeout"),
        findItem("classicSidebar-writer.alignLeft"),
        findItem("classicSidebar-writer.alignRight"),
        findItem("classicSidebar-writer.alignJustify"),
        findItem("classicSidebar-writer.numbering")};
    QVERIFY(std::all_of(responsiveItems.cbegin(), responsiveItems.cend(),
                        [](QQuickItem *item) { return item != nullptr; }));
    for (int skin = 0; skin < 2; ++skin) {
      for (int density = 0; density < 3; ++density) {
        for (bool dark : {false, true}) {
          configure(skin, density, dark, false, "en");
          QTest::qWait(10);
          for (auto *item : responsiveItems) {
            QVERIFY(item->isVisible());
            assertInsideSidebar(item);
          }
          QVERIFY(characterHeader->isVisible() && paragraphHeader->isVisible());
          QVERIFY(findItem("classicSidebar-writer.bold")
                      ->property("iconSource").toString()
                      .endsWith(dark ? "/dark/bold.svg"
                                     : "/light/bold.svg"));
        }
      }
    }
    configure(0, 0, true, false, "en");
    capture("classic-properties-sidebar-dark");
    configure(0, 2, false, false, "zh");
    QTRY_COMPARE(characterHeader->property("title").toString(),
                 QString::fromUtf8("字符"));
    QTRY_COMPARE(paragraphHeader->property("title").toString(),
                 QString::fromUtf8("段落"));
    auto *styleSelector = findItem("classic-reference-.uno:StyleApply");
    auto *styleEditor =
        findItem("fontSelectorEditor-writer.paragraphStyle");
    QVERIFY(styleSelector && styleEditor);
    QVERIFY(!commands->get("writer.paragraphStyle")->value.isEmpty());
    QTRY_COMPARE(styleSelector->property("editText").toString(),
                 commands->get("writer.paragraphStyle")->value);
    QTRY_COMPARE(styleEditor->property("text").toString(),
                 commands->get("writer.paragraphStyle")->value);
    QTRY_COMPARE(styleEditor->property("cursorPosition").toInt(), 0);
    capture("classic-properties-sidebar-touch-zh");
    configure(0, 0, false, false, "en");
    QTRY_COMPARE(characterHeader->property("title").toString(),
                 QString("Character"));

    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    pressRenderedButton(bold);
    QTRY_COMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    center->forceActiveFocus();
    QTRY_VERIFY(center->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE(dispatched.size(), 2);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.alignCenter"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.alignCenter")->checked,
                             10000);
    QTRY_VERIFY(document->hasActiveFocus());

    auto *sizeEditor =
        findItem("classicSidebar-fontSelectorEditor-writer.fontSize");
    QVERIFY(sizeEditor);
    click("classicSidebar-fontSelectorEditor-writer.fontSize");
    QTRY_VERIFY(sizeEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("18.5"))
      QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(dispatched.size(), 3);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.fontSize"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-properties-sidebar-formatted");

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTRY_VERIFY(commands->get("writer.alignCenter")->checked);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());
    capture("classic-properties-sidebar-reopened");

    session->close(true);
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    for (auto *item : {family, size, bold, center, bullets}) {
      QTRY_VERIFY(!item->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(item);
      QVERIFY(accessible && accessible->state().disabled);
    }
    const auto dispatchCount = dispatched.size();
    pressRenderedButton(bold);
    auto *boldActions = boldAccessible->actionInterface();
    QVERIFY(boldActions);
    boldActions->doAction(
        QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(), dispatchCount);
    QVERIFY(!session->dirty());
    capture("classic-properties-sidebar-readonly");
  }
  void classicStylesMenuEntry_data() {
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("mouse") << false;
    QTest::newRow("keyboard") << true;
  }
  void classicStylesMenuEntry() {
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto epochBefore = session->documentEpoch();
    const bool dirtyBefore = session->dirty();
    auto cleanup = qScopeGuard([&] {
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    QTRY_VERIFY(chrome->isVisible());
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    QQuickItem *viewMenu = nullptr;
    QTRY_VERIFY((viewMenu = findItem("classic-menu-2")) &&
                viewMenu->isVisible() && viewMenu->isEnabled());
    QSignalSpy requested(chrome, SIGNAL(stylesRequested()));
    pressRenderedButton(viewMenu);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    QQuickItem *stylesEntry = nullptr;
    int stylesIndex = -1;
    for (int index = 0; index < menuList->property("count").toInt(); ++index) {
      menuList->setProperty("currentIndex", index);
      QCoreApplication::processEvents();
      auto *candidate = menuList->property("currentItem").value<QQuickItem *>();
      if (candidate && candidate->objectName() ==
                           "classic-menu-entry-.uno:ViewSidebarStyles") {
        stylesEntry = candidate;
        stylesIndex = index;
        break;
      }
    }
    QVERIFY2(stylesEntry, "missing official View > Styles entry");
    QVERIFY(stylesEntry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(stylesEntry);
    QVERIFY(entryAccessible);
    QCOMPARE(entryAccessible->text(QAccessible::Name), QString("Styles"));
    QVERIFY(!entryAccessible->state().disabled);

    if (keyboard) {
      menuList->forceActiveFocus();
      QTRY_VERIFY(menuList->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      QVERIFY(QMetaObject::invokeMethod(
          menuList, "positionViewAtIndex", Q_ARG(int, stylesIndex),
          Q_ARG(int, 0)));
      QTRY_VERIFY(stylesEntry->isVisible());
      pressRenderedButton(stylesEntry);
    }

    QTRY_COMPARE(requested.size(), 1);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *sidebar = findItem("classicSidebar");
    auto *styleList = findItem("classicParagraphStyleList");
    auto *railEntry = findItem("classicSidebarRail-StyleListDeck");
    QVERIFY(sidebar && sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(), 1);
    QVERIFY(styleList && styleList->isVisible());
    QVERIFY(railEntry && railEntry->property("checked").toBool());
    auto *listAccessible = QAccessible::queryAccessibleInterface(styleList);
    QVERIFY(listAccessible);
    QCOMPARE(listAccessible->text(QAccessible::Name), QString("Style List"));
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);
    capture(QString("classic-view-styles-%1")
                .arg(keyboard ? "keyboard" : "mouse"));
  }
  void classicSidebarMenuToggle_data() {
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("mouse") << false;
    QTest::newRow("keyboard") << true;
  }
  void classicSidebarMenuToggle() {
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto epochBefore = session->documentEpoch();
    const bool dirtyBefore = session->dirty();
    auto cleanup = qScopeGuard([&] {
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    auto *chrome = findItem("classicChrome");
    auto *sidebar = findItem("classicSidebar");
    auto *canvas = findItem("documentCanvas");
    QVERIFY(chrome && sidebar && canvas);
    sidebar->setProperty("deck", 3);
    QTRY_VERIFY(chrome->isVisible());
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    QVERIFY(chrome->property("sidebarAvailable").toBool());

    auto openSidebarEntry = [&](QQuickItem *&entry, int &entryIndex) {
      QQuickItem *viewMenu = nullptr;
      QTRY_VERIFY((viewMenu = findItem("classic-menu-2")) &&
                  viewMenu->isVisible() && viewMenu->isEnabled());
      pressRenderedButton(viewMenu);
      auto *menuList = findItem("classicMenuEntries");
      QTRY_VERIFY(menuList && menuList->isVisible());
      entry = nullptr;
      entryIndex = -1;
      for (int index = 0; index < menuList->property("count").toInt(); ++index) {
        menuList->setProperty("currentIndex", index);
        QCoreApplication::processEvents();
        auto *candidate = menuList->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-.uno:Sidebar") {
          entry = candidate;
          entryIndex = index;
          break;
        }
      }
      QVERIFY(entry);
      QVERIFY(QMetaObject::invokeMethod(
          menuList, "positionViewAtIndex", Q_ARG(int, entryIndex),
          Q_ARG(int, 0)));
      menuList->setProperty("currentIndex", entryIndex);
      QTRY_VERIFY((entry = menuList->property("currentItem")
                              .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-.uno:Sidebar");
    };
    auto activate = [&](QQuickItem *entry) {
      QVERIFY(entry);
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(menuList);
      if (keyboard) {
        menuList->forceActiveFocus();
        QTRY_VERIFY(menuList->hasActiveFocus());
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        QTRY_VERIFY(entry->isVisible());
        pressRenderedButton(entry);
      }
    };

    QQuickItem *entry = nullptr;
    int entryIndex = -1;
    openSidebarEntry(entry, entryIndex);
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Sidebar"));
    QVERIFY(accessible->state().checkable && !accessible->state().checked &&
            !accessible->state().disabled);
    activate(entry);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    QTRY_VERIFY(sidebar->isVisible());
    QQuickItem *viewMenu = nullptr;
    QTRY_VERIFY((viewMenu = findItem("classic-menu-2")) &&
                viewMenu->hasActiveFocus());
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QTRY_COMPARE(canvas->width(), 960.);
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);
    capture(QString("classic-view-sidebar-open-%1")
                .arg(keyboard ? "keyboard" : "mouse"));

    openSidebarEntry(entry, entryIndex);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable &&
            accessible->state().checked);
    capture(QString("classic-view-sidebar-checked-%1")
                .arg(keyboard ? "keyboard" : "mouse"));
    activate(entry);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QTRY_COMPARE(canvas->width(), 1220.);
    QCOMPARE(session->documentEpoch(), epochBefore);
    QCOMPARE(session->dirty(), dirtyBefore);

    openSidebarEntry(entry, entryIndex);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable &&
            !accessible->state().checked);
    capture(QString("classic-view-sidebar-closed-%1")
                .arg(keyboard ? "keyboard" : "mouse"));
    QTest::keyClick(window, Qt::Key_Escape);
  }
  void classicNavigatorPageAndBookmarkWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("inspectorOpen", false);
    window->setProperty("developmentToolsVisible", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("bookmark range navigation.odt");
    const auto source = temporary.path() +
                        "/Navigator page and bookmark 中文.odt";
    QVERIFY2(QFile::copy(fixture, source), qPrintable(fixture));
    QFile originalFile(source);
    QVERIFY(originalFile.open(QIODevice::ReadOnly));
    const auto original = originalFile.readAll();
    originalFile.close();
    QVERIFY(!original.isEmpty());
    QSignalSpy pageFinished(session.get(),
                            &lm::DocumentSession::pageNavigationFinished);
    QSignalSpy bookmarkFinished(
        session.get(), &lm::DocumentSession::bookmarkNavigationFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-navigator-workflow-failure");
      window->setProperty("inspectorOpen", false);
      window->setProperty("developmentToolsVisible", true);
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->physicalPageCount(), 8, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->pageNavigationAvailable());
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    // Use the original Writer View > Navigator entry. The Sidebar rail is
    // verified separately and remains the direct icon entry for the same deck.
    auto *railButton = findItem("classicSidebarRail-NavigatorDeck");
    QVERIFY(railButton && railButton->isEnabled());
    auto *viewMenu = findItem("classic-menu-2");
    QVERIFY(viewMenu && viewMenu->isEnabled());
    pressRenderedButton(viewMenu);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    QQuickItem *navigatorEntry = nullptr;
    for (int index = 0; index < menuList->property("count").toInt(); ++index) {
      menuList->setProperty("currentIndex", index);
      QCoreApplication::processEvents();
      auto *candidate =
          menuList->property("currentItem").value<QQuickItem *>();
      if (candidate &&
          candidate->objectName() == "classic-menu-entry-.uno:Navigator") {
        navigatorEntry = candidate;
        break;
      }
    }
    QVERIFY2(navigatorEntry, "missing official View > Navigator entry");
    QVERIFY(navigatorEntry->isEnabled());
    auto *navigatorEntryAccessible =
        QAccessible::queryAccessibleInterface(navigatorEntry);
    QVERIFY(navigatorEntryAccessible);
    QCOMPARE(navigatorEntryAccessible->text(QAccessible::Name),
             QString("Navigator"));
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *sidebar = findItem("classicSidebar");
    auto *navigator = findItem("classicNavigator");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *pageNumber = findItem("classicNavigatorPageNumber");
    auto *goToPage = findItem("classicNavigatorGoToPage");
    auto *tree = findItem("classicNavigatorContentTree");
    QQuickItem *headings = nullptr;
    QQuickItem *bookmarks = nullptr;
    QVERIFY2(sidebar, "missing Classic Sidebar");
    QVERIFY2(navigator, "missing Navigator panel");
    QVERIFY2(document, "missing production Writer document view");
    QVERIFY2(pageNumber, "missing Navigator page control");
    QVERIFY2(goToPage, "missing Navigator Go button");
    QVERIFY2(tree, "missing Navigator content tree");
    QCOMPARE(sidebar->property("deck").toInt(), 3);
    QVERIFY(navigator->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(
        (headings = findItem("classicNavigatorCategory-headings")), 3000);
    QTRY_VERIFY_WITH_TIMEOUT(
        (bookmarks = findItem("classicNavigatorCategory-bookmarks")), 3000);
    QCOMPARE(pageNumber->property("value").toInt(), 1);
    QCOMPARE(pageNumber->property("to").toInt(), 8);
    QVERIFY(goToPage->isEnabled());
    QVERIFY(!headings->isEnabled() && bookmarks->isEnabled());
    auto *treeAccessible = QAccessible::queryAccessibleInterface(tree);
    auto *headingsAccessible =
        QAccessible::queryAccessibleInterface(headings);
    auto *bookmarksAccessible =
        QAccessible::queryAccessibleInterface(bookmarks);
    QVERIFY(treeAccessible && headingsAccessible && bookmarksAccessible);
    QCOMPARE(treeAccessible->text(QAccessible::Name),
             QString("Document contents"));
    QVERIFY(headingsAccessible->state().disabled);
    QVERIFY(headingsAccessible->text(QAccessible::Description)
                .contains("not available"));
    QVERIFY(!bookmarksAccessible->state().disabled);
    QTRY_COMPARE(tree->property("count").toInt(), 18);

    // Exercise the visible page control while preserving navigation-only
    // dirty/history behavior.
    QVERIFY(navigator->setProperty("targetPage", 8));
    pressRenderedButton(goToPage);
    QTRY_COMPARE_WITH_TIMEOUT(pageFinished.size(), 1, 12000);
    QVERIFY2(pageFinished.last()[4].toString().isEmpty(),
             qPrintable(pageFinished.last()[4].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    auto *notice = findItem("classicNavigatorNotice");
    QVERIFY(notice);
    QTRY_VERIFY(notice->isVisible());
    QVERIFY(notice->property("text").toString().contains("page 8"));

    auto *first = findItem("classicNavigatorBookmark-0");
    auto *last = findItem("classicNavigatorBookmark-2");
    QVERIFY(first && last && first->isVisible() && last->isVisible());
    const auto firstName = session->bookmarks().at(0);
    QCOMPARE(firstName, QStringLiteral("LM First α"));
    QCOMPARE(first->property("text").toString(),
             firstName);
    auto *firstAccessible = QAccessible::queryAccessibleInterface(first);
    QVERIFY(firstAccessible);
    QCOMPARE(firstAccessible->text(QAccessible::Name),
             firstName);
    QVERIFY(firstAccessible->text(QAccessible::Description)
                .contains("Double-click"));
    const auto firstPoint = first->mapToScene(
        QPointF(first->width() / 2., first->height() / 2.)).toPoint();
    QTest::mouseDClick(window, Qt::LeftButton, {}, firstPoint);
    QTRY_COMPARE_WITH_TIMEOUT(bookmarkFinished.size(), 1, 12000);
    QCOMPARE(bookmarkFinished.last()[2].toString(),
             firstName);
    QCOMPARE(bookmarkFinished.last()[5].toInt(), 1);
    QVERIFY2(bookmarkFinished.last()[7].toString().isEmpty(),
             qPrintable(bookmarkFinished.last()[7].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    capture("classic-navigator-bookmark-page");

    // The same live row is keyboard navigable. Navigation must not add an
    // Undo/Redo entry or alter the document bytes.
    last->forceActiveFocus();
    QTRY_VERIFY(last->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(bookmarkFinished.size(), 2, 12000);
    QCOMPARE(bookmarkFinished.last()[2].toString(),
             QStringLiteral("LM Last % mark"));
    QCOMPARE(bookmarkFinished.last()[5].toInt(), 8);
    QVERIFY2(bookmarkFinished.last()[7].toString().isEmpty(),
             qPrintable(bookmarkFinished.last()[7].toString()));
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled);
    QFile unchanged(source);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), original);

    // Escape from the rail retains the existing Classic collapse behavior.
    railButton->forceActiveFocus();
    QTRY_VERIFY(railButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!window->property("inspectorOpen").toBool());

    // Navigation remains a read-only operation. Exercise the same production
    // panel against an owned read-only fixture and retain the file oracle.
    session->close(true);
    const auto readonlyFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir()
            .filePath("readonly bookmark point navigation.odt");
    const auto readonlySource = temporary.path() +
        "/Navigator readonly bookmark 中文.odt";
    QVERIFY2(QFile::copy(readonlyFixture, readonlySource),
             qPrintable(readonlyFixture));
    QFile readonlyFile(readonlySource);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyOriginal = readonlyFile.readAll();
    readonlyFile.close();
    QVERIFY(!readonlyOriginal.isEmpty());
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->readOnly());
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->pageNavigationAvailable());
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    pressRenderedButton(railButton);
    QTRY_VERIFY(window->property("inspectorOpen").toBool());
    auto *readonlyLast = findItem("classicNavigatorBookmark-2");
    QVERIFY(readonlyLast);
    QTRY_VERIFY(readonlyLast->isEnabled());
    readonlyLast->forceActiveFocus();
    QTRY_VERIFY(readonlyLast->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(bookmarkFinished.size(), 3, 12000);
    QCOMPARE(bookmarkFinished.last()[2].toString(),
             QStringLiteral("LM Last % mark"));
    QCOMPARE(bookmarkFinished.last()[5].toInt(), 8);
    QVERIFY(bookmarkFinished.last()[7].toString().isEmpty());
    QTRY_COMPARE(session->currentPhysicalPage(), 8);
    QTRY_VERIFY_WITH_TIMEOUT(
        document->boundingRect().contains(
            document->caretItemRectangle().center()), 3000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled);
    QFile readonlyUnchanged(readonlySource);
    QVERIFY(readonlyUnchanged.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyUnchanged.readAll(), readonlyOriginal);
    capture("classic-navigator-readonly");
  }
  void runtimeQtTranslationWorkflow() {
    QVERIFY(uiLanguage->setLocale("en"));
    configure(0, 0, false, false, "en");
    window->resize(1280, 820);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    auto cleanup = qScopeGuard([&] {
      if (auto *dialog = window->findChild<QObject *>("appearanceDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      QVERIFY(uiLanguage->setLocale("en"));
      configure(0, 0, false, false, "en");
    });

    auto *about = findItem("aboutButton");
    auto *appearanceButton = findItem("appearanceButton");
    auto *status = findItem("statusBarState");
    QQuickItem *classicFile = nullptr;
    auto *boldCommand = commands->get("writer.bold");
    const auto translatedBold = [&] {
      const auto source = boldCommand->label.toUtf8();
      return QCoreApplication::translate("CommandLabels", source.constData());
    };
    auto *appearance = window->findChild<QObject *>("appearanceDialog");
    QVERIFY2(about, "aboutButton must remain instantiated between UI tests");
    QVERIFY2(appearanceButton,
             "appearanceButton must remain instantiated between UI tests");
    QVERIFY2(status, "statusBarState must remain instantiated between UI tests");
    QTRY_VERIFY2((classicFile = findItem("classic-menu-0")),
                 "Classic File menu item must settle after a responsive resize");
    QVERIFY2(boldCommand, "writer.bold must remain registered");
    QVERIFY2(appearance,
             "appearanceDialog must remain instantiated between UI tests");
    QCOMPARE(window->title(), QString("LibreOffice Modern Writer"));
    QCOMPARE(about->property("text").toString(), QString("About"));
    QCOMPARE(status->property("text").toString(),
             QString("Foundation validation"));
    auto *accessible = QAccessible::queryAccessibleInterface(appearanceButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Appearance"));
    QCOMPARE(classicFile->property("text").toString(), QString("File"));
    QCOMPARE(translatedBold(), QString("Bold"));
    pressRenderedButton(appearanceButton);
    QTRY_VERIFY(appearance->property("visible").toBool());
    auto *languageButton = findItem("uiLanguageButton");
    auto *accept = findItem("appearanceAccept");
    QVERIFY(languageButton && accept);
    QCOMPARE(appearance->property("title").toString(), QString("Appearance"));
    QCOMPARE(languageButton->property("text").toString(),
             QString("Language: English"));
    QCOMPARE(accept->property("text").toString(), QString("OK"));
    capture("i18n-en-dialog");

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(theme->property("languageCode").toString(), QString("zh_CN"));
    QTRY_COMPARE(window->title(), QString("LibreOffice Modern Writer"));
    QTRY_COMPARE(about->property("text").toString(), QString::fromUtf8("关于"));
    QTRY_COMPARE(status->property("text").toString(),
                 QString::fromUtf8("基础验证"));
    QTRY_COMPARE(appearance->property("title").toString(),
                 QString::fromUtf8("外观"));
    QTRY_COMPARE(languageButton->property("text").toString(),
                 QString::fromUtf8("语言：中文"));
    QTRY_COMPARE(accept->property("text").toString(),
                 QString::fromUtf8("确定"));
    QCOMPARE(accessible->text(QAccessible::Name), QString::fromUtf8("外观"));
    QCOMPARE(classicFile->property("text").toString(), QString::fromUtf8("文件"));
    QCOMPARE(translatedBold(), QString::fromUtf8("加粗"));
    QVERIFY(appearance->property("visible").toBool());
    capture("i18n-zh-dialog");

    QVERIFY(!uiLanguage->setLocale("unsupported_TEST"));
    QTRY_COMPARE(uiLanguage->locale(), QString("en"));
    QTRY_COMPARE(window->title(), QString("LibreOffice Modern Writer"));
    QTRY_COMPARE(about->property("text").toString(), QString("About"));
    QTRY_COMPARE(appearance->property("title").toString(),
                 QString("Appearance"));
    QTRY_COMPARE(accept->property("text").toString(), QString("OK"));
    QCOMPARE(classicFile->property("text").toString(), QString("File"));
    QCOMPARE(translatedBold(), QString("Bold"));
    QMetaObject::invokeMethod(appearance, "close");

    auto *replaceDialog = window->findChild<QObject *>("literalReplaceDialog");
    QVERIFY(replaceDialog);
    QVERIFY(QMetaObject::invokeMethod(replaceDialog, "open"));
    QTRY_VERIFY(replaceDialog->property("visible").toBool());
    auto *replaceFindText = findItem("replaceFindText");
    auto *replaceClose = findItem("replaceClose");
    QTRY_VERIFY(replaceFindText && replaceClose);
    QCOMPARE(replaceDialog->property("title").toString(),
             QString("Find and Replace"));
    QCOMPARE(replaceClose->property("text").toString(), QString("Close"));
    auto *replaceAccessible =
        QAccessible::queryAccessibleInterface(replaceFindText);
    QVERIFY(replaceAccessible);
    QCOMPARE(replaceAccessible->text(QAccessible::Name), QString("Find"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(replaceDialog->property("title").toString(),
                 QString::fromUtf8("查找与替换"));
    QTRY_COMPARE(replaceClose->property("text").toString(),
                 QString::fromUtf8("关闭"));
    QCOMPARE(replaceAccessible->text(QAccessible::Name),
             QString::fromUtf8("查找"));
    capture("i18n-zh-replace-dialog");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(replaceDialog->property("title").toString(),
                 QString("Find and Replace"));
    QMetaObject::invokeMethod(replaceDialog, "close");

    const auto source = temporary.path() + "/i18n content owned.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("mixed script formatting.odt"), source));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             30000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(!session->surroundingText().isEmpty());
    const auto documentText = session->surroundingText();
    const auto documentEpoch = session->documentEpoch();
    const auto textContextGeneration = session->textContextGeneration();
    const auto undoEnabled = commands->get("edit.undo")->enabled;
    const auto redoEnabled = commands->get("edit.redo")->enabled;
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(about->property("text").toString(), QString::fromUtf8("关于"));
    QCOMPARE(session->surroundingText(), documentText);
    QCOMPARE(session->documentEpoch(), documentEpoch);
    QCOMPARE(session->textContextGeneration(), textContextGeneration);
    QCOMPARE(commands->get("edit.undo")->enabled, undoEnabled);
    QCOMPARE(commands->get("edit.redo")->enabled, redoEnabled);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->formatPaintbrushKnown(), 10000);
    QVERIFY(session->documentEpoch() > 0);
    QVERIFY(!session->setFormatPaintbrushActive(
        true, false, session->documentEpoch() - 1));
    QCOMPARE(session->error(),
             QString::fromUtf8("格式刷需要当前可写的原生状态"));
    QVERIFY(!session->insertDocument(QUrl::fromLocalFile(source),
                                     session->documentEpoch() - 1));
    QCOMPARE(session->documentInsertionError(),
             QString::fromUtf8("“文件中的文本”需要当前可写的文本光标。"));
    QVERIFY(!session->updateTableOfContents(
        session->documentEpoch() - 1, session->textContextGeneration()));
    QCOMPARE(session->tableOfContentsUpdateError(),
             QString::fromUtf8(
                 "目录更新需要当前可写的目录光标；请重新选择此操作"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
  }
  void classicViewportZoomWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/Viewport zoom owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascadePopup = window->findChild<QObject *>("classicCascadeMenu");
    auto *chrome = findItem("classicChrome");
    QVERIFY(document && popup && cascadePopup && chrome);
    document->setZoom(1.0);
    document->forceActiveFocus();
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    const auto openZoomMenu = [&] {
      pressRenderedButton(findItem("classic-menu-2"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto viewItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int zoomIndex = -1;
      for (int i = 0; i < viewItems.size(); ++i)
        if (viewItems[i].toMap().value("uno").toString() ==
            QStringLiteral(".uno:ZoomMenu"))
          zoomIndex = i;
      QVERIFY(zoomIndex >= 0);
      list->setProperty("currentIndex", zoomIndex);
      QVERIFY(QMetaObject::invokeMethod(
          list, "positionViewAtIndex", Q_ARG(int, zoomIndex), Q_ARG(int, 0)));
      list->forceActiveFocus();
      QQuickItem *zoomMenu = nullptr;
      QTRY_VERIFY((zoomMenu = list->property("currentItem")
                                 .value<QQuickItem *>()) &&
                  zoomMenu->objectName() ==
                      "classic-menu-entry-.uno:ZoomMenu" &&
                  zoomMenu->isVisible() && zoomMenu->isEnabled());
      pressRenderedButton(zoomMenu);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Zoom"));
    };
    openZoomMenu();
    auto *menuFooter = findItem("classicMenuFooter");
    QVERIFY(menuFooter && !menuFooter->isVisible());
    QVERIFY2(cascadePopup->property("height").toReal() < 430.0,
             "The Zoom submenu must size to its official command rows");
    auto *page = findItem("classic-menu-entry-.uno:ZoomPage");
    auto *pageWidth = findItem("classic-menu-entry-.uno:ZoomPageWidth");
    auto *optimal = findItem("classic-menu-entry-.uno:ZoomOptimal");
    auto *percent50 = findItem("classic-menu-entry-.uno:Zoom50Percent");
    auto *percent75 = findItem("classic-menu-entry-.uno:Zoom75Percent");
    auto *percent100 = findItem("classic-menu-entry-.uno:Zoom100Percent");
    auto *percent150 = findItem("classic-menu-entry-.uno:Zoom150Percent");
    auto *percent200 = findItem("classic-menu-entry-.uno:Zoom200Percent");
    auto *zoomDialog = findItem("classic-menu-entry-.uno:Zoom");
    QVERIFY(page && pageWidth && optimal && percent50 && percent75 &&
            percent100 && percent150 && percent200 && zoomDialog);
    QVERIFY(!page->isEnabled() && pageWidth->isEnabled() &&
            !optimal->isEnabled() && !zoomDialog->isEnabled());
    for (auto *entry : {percent50, percent75, percent100, percent150,
                        percent200}) {
      QVERIFY(entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().checkable &&
              !accessible->state().disabled);
    }
    QVERIFY(QAccessible::queryAccessibleInterface(percent100)->state().checked);
    QVERIFY(!QAccessible::queryAccessibleInterface(percent150)->state().checked);
    capture("classic-viewport-zoom-menu");
    pressRenderedButton(percent150);
    QTRY_COMPARE(document->zoom(), 1.5);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openZoomMenu();
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    const auto items = scriptVariant(chrome->property("currentItems")).toList();
    int index75 = -1;
    for (int i = 0; i < items.size(); ++i)
      if (items[i].toMap().value("uno").toString() ==
          QStringLiteral(".uno:Zoom75Percent"))
        index75 = i;
    QVERIFY(index75 >= 0);
    list->setProperty("currentIndex", index75);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(document->zoom(), 0.75);
    QTRY_VERIFY(document->hasActiveFocus());

    openZoomMenu();
    pageWidth = findItem("classic-menu-entry-.uno:ZoomPageWidth");
    QVERIFY(pageWidth && pageWidth->isEnabled());
    pressRenderedButton(pageWidth);
    const auto expectedPageWidth = std::clamp(
        (document->width() - 32.0) * 15.0 /
            session->documentSize().width(),
        0.25, 3.0);
    QTRY_VERIFY(std::abs(document->zoom() - expectedPageWidth) < 0.001);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    auto *slider = findItem("statusZoomSlider");
    auto *zoomOut = findItem("statusZoomOut");
    auto *zoomIn = findItem("statusZoomIn");
    auto *zoomValue = findItem("statusZoomValue");
    QVERIFY(slider && slider->isVisible() && zoomOut && zoomIn && zoomValue);
    QVERIFY(zoomOut->property("flatWhenIdle").toBool());
    QVERIFY(zoomIn->property("flatWhenIdle").toBool());
    QTRY_VERIFY(std::abs(slider->property("value").toDouble() -
                         document->zoom()) < 0.001);
    auto *sliderAccessible = QAccessible::queryAccessibleInterface(slider);
    QVERIFY(sliderAccessible);
    QCOMPARE(sliderAccessible->text(QAccessible::Name), QString("Zoom"));
    const auto beforeOut = document->zoom();
    pressRenderedButton(zoomOut);
    QTRY_VERIFY(document->zoom() < beforeOut);
    pressRenderedButton(zoomIn);
    QTRY_VERIFY(std::abs(document->zoom() - beforeOut) < 0.001);
    slider->forceActiveFocus();
    QTRY_VERIFY(slider->hasActiveFocus());
    const auto beforeKey = document->zoom();
    const auto beforeKeyPaintedTiles = session->paintedTiles();
    QSignalSpy zoomFrames(document, &lm::ModernDocumentView::frameChanged);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(document->zoom() > beforeKey);
    QTRY_COMPARE(zoomValue->property("text").toString(),
                 QString::number(qRound(document->zoom() * 100)) + "%");
    QTRY_VERIFY_WITH_TIMEOUT(session->paintedTiles() > beforeKeyPaintedTiles,
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0 &&
                                 zoomFrames.size() >= 2 &&
                                 document->visibleTileCount() > 0,
                             10000);

    openZoomMenu();
    percent100 = findItem("classic-menu-entry-.uno:Zoom100Percent");
    QVERIFY(percent100 && percent100->isEnabled());
    pressRenderedButton(percent100);
    QTRY_COMPARE(document->zoom(), 1.0);
    QTRY_VERIFY(std::abs(slider->property("value").toDouble() - 1.0) < 0.001);
    zoomFrames.clear();
    const auto beforeCapturePaintedTiles = session->paintedTiles();
    slider->forceActiveFocus();
    QTRY_VERIFY(slider->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(document->zoom() > 1.0);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->paintedTiles() > beforeCapturePaintedTiles, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0 &&
                                 zoomFrames.size() >= 2 &&
                                 document->visibleTileCount() > 0,
                             10000);
    capture("classic-statusbar-viewport-zoom");

    session->close(true);
    const auto readonlySource =
        temporary.path() + "/Viewport zoom readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonlySource));
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->setZoom(1.0);
    openZoomMenu();
    percent200 = findItem("classic-menu-entry-.uno:Zoom200Percent");
    QVERIFY(percent200 && percent200->isEnabled());
    pressRenderedButton(percent200);
    QTRY_COMPARE(document->zoom(), 2.0);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(slider)
                     ->text(QAccessible::Name),
                 QString::fromUtf8("缩放"));
    QCOMPARE(QAccessible::queryAccessibleInterface(slider)
                 ->text(QAccessible::Description),
             QString::fromUtf8("调整文档缩放"));
    auto *fitPageWidth = findItem("statusZoomPageWidth");
    QVERIFY(fitPageWidth);
    QVERIFY(fitPageWidth->property("flatWhenIdle").toBool());
    QCOMPARE(QAccessible::queryAccessibleInterface(fitPageWidth)
                 ->text(QAccessible::Name),
             QString::fromUtf8("适合页宽"));
  }
  void classicViewVisibilityWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("classicStatusBarVisible", true);
    window->setProperty("classicHorizontalRulerVisible", true);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/View controls owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      window->setProperty("classicStatusBarVisible", true);
      window->setProperty("classicHorizontalRulerVisible", true);
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *chrome = findItem("classicChrome");
    auto *statusBar = findItem("statusBar");
    auto *ruler = findItem("classicHorizontalRuler");
    auto *canvas = findItem("documentCanvas");
    QVERIFY(document && popup && chrome && statusBar && ruler && canvas);
    document->forceActiveFocus();
    QTRY_VERIFY(statusBar->isVisible() && ruler->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    const auto initialCanvasHeight = canvas->height();
    const auto initialDocumentHeight = document->height();
    capture("classic-view-controls-default");

    auto selectCurrentEntry = [&](const QString &uno, QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("uno").toString() == uno)
          index = i;
      QVERIFY2(index >= 0, qPrintable("missing Classic menu entry " + uno));
      list->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(
          list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 0)));
      QTRY_VERIFY((entry = list->property("currentItem")
                              .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + uno &&
                  entry->isVisible());
    };
    auto openViewEntry = [&](const QString &uno, QQuickItem *&entry) {
      pressRenderedButton(findItem("classic-menu-2"));
      QTRY_VERIFY(popup->property("visible").toBool());
      selectCurrentEntry(uno, entry);
    };
    auto openRulerEntry = [&](QQuickItem *&entry) {
      QQuickItem *submenu = nullptr;
      openViewEntry(QStringLiteral(".uno:RulerMenu"), submenu);
      QVERIFY(submenu && submenu->isEnabled());
      pressRenderedButton(submenu);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Rulers"));
      selectCurrentEntry(QStringLiteral(".uno:Ruler"), entry);
    };
    auto verifyViewEntry = [&](QQuickItem *entry, const QString &name,
                               bool checked) {
      QVERIFY(entry && entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), name);
      QVERIFY(accessible->state().checkable);
      QCOMPARE(accessible->state().checked, checked);
      QVERIFY(!accessible->state().disabled);
    };

    QQuickItem *statusEntry = nullptr;
    openViewEntry(QStringLiteral(".uno:StatusBarVisible"), statusEntry);
    verifyViewEntry(statusEntry, QString("Status Bar"), true);
    capture("classic-view-statusbar-menu");
    pressRenderedButton(statusEntry);
    QTRY_VERIFY(!statusBar->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(canvas->height() > initialCanvasHeight);
    const auto statusHiddenDocumentHeight = document->height();

    QQuickItem *rulerEntry = nullptr;
    openRulerEntry(rulerEntry);
    verifyViewEntry(rulerEntry, QString("Rulers"), true);
    capture("classic-view-rulers-menu");
    pressRenderedButton(rulerEntry);
    QTRY_VERIFY(!ruler->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(document->height() > statusHiddenDocumentHeight);
    capture("classic-view-controls-hidden");
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openViewEntry(QStringLiteral(".uno:StatusBarVisible"), statusEntry);
    verifyViewEntry(statusEntry, QString("Status Bar"), false);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(statusBar->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());

    openRulerEntry(rulerEntry);
    verifyViewEntry(rulerEntry, QString("Rulers"), false);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(ruler->isVisible());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(std::abs(canvas->height() - initialCanvasHeight) < 0.5);
    QTRY_VERIFY(std::abs(document->height() - initialDocumentHeight) < 0.5);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    session->close(true);
    const auto readonlySource =
        temporary.path() + "/View controls readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonlySource));
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    openViewEntry(QStringLiteral(".uno:StatusBarVisible"), statusEntry);
    verifyViewEntry(statusEntry, QString("Status Bar"), true);
    pressRenderedButton(statusEntry);
    QTRY_VERIFY(!statusBar->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
  }
  void classicStatusBarUsesNativeDocumentState() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Status count owned.odt";
    const auto readonly = temporary.path() + "/Status count readonly.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("mixed script formatting.odt"), source));
    QVERIFY(QFile::copy(source, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->wordCountStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->pageStatus().isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pageStyleNameObserved(), 10000);
    QCOMPARE(session->pageStyleName(), QString("Default Page Style"));
    auto *page = window->findChild<QQuickItem *>("statusBarPageDetail");
    auto *detail = window->findChild<QQuickItem *>("statusBarDetail");
    auto *pageStyle = window->findChild<QQuickItem *>("statusBarPageStyle");
    auto *statusBar = window->findChild<QQuickItem *>("statusBar");
    auto *modified = window->findChild<QQuickItem *>("statusBarModifiedStatus");
    auto *modifiedIcon = window->findChild<QQuickItem *>("statusBarModifiedIcon");
    auto *viewLayout = findItem("statusViewLayout");
    auto *singleView = findItem("statusViewLayout-single");
    auto *automaticView = findItem("statusViewLayout-automatic");
    auto *bookView = findItem("statusViewLayout-book");
    auto *document = window->findChild<QQuickItem *>("documentView");
    QVERIFY(page && page->isVisible() && detail && detail->isVisible() &&
            pageStyle && pageStyle->isVisible() && statusBar && modified &&
            modifiedIcon && document);
    QVERIFY2(viewLayout, "status view-layout slot is missing");
    QVERIFY2(singleView, "single-page status control is missing");
    QVERIFY2(automaticView, "automatic status control is missing");
    QVERIFY2(bookView, "book status control is missing");
    QVERIFY(modified->isVisible() && modified->isEnabled());
    QVERIFY(statusBar->height() >= 28.0 && statusBar->height() <= 30.0);
    QVERIFY(viewLayout->isVisible());
    QCOMPARE(qRound(viewLayout->width()), 74);
    QCOMPARE(qRound(singleView->width()), 18);
    QCOMPARE(qRound(automaticView->width()), 31);
    QCOMPARE(qRound(bookView->width()), 25);
    QTRY_VERIFY(session->viewLayoutKnown() &&
                session->viewLayoutAvailable());
    QCOMPARE(session->viewLayoutMode(), QString("automatic"));
    auto *singleAccessible = QAccessible::queryAccessibleInterface(singleView);
    auto *automaticAccessible =
        QAccessible::queryAccessibleInterface(automaticView);
    auto *bookAccessible = QAccessible::queryAccessibleInterface(bookView);
    QVERIFY(singleAccessible && automaticAccessible && bookAccessible);
    QCOMPARE(singleAccessible->text(QAccessible::Name),
             QString("Single-page view"));
    QCOMPARE(automaticAccessible->text(QAccessible::Name),
             QString("Multiple-page view"));
    QCOMPARE(bookAccessible->text(QAccessible::Name), QString("Book view"));
    QVERIFY(!singleAccessible->state().checked);
    QVERIFY(automaticAccessible->state().checked);
    QVERIFY(!bookAccessible->state().checked);

    pressRenderedButton(bookView);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("book"),
                              15000);
    QTRY_VERIFY(bookAccessible->state().checked);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    capture("classic-status-view-layout-book");
    singleView->forceActiveFocus();
    QTRY_VERIFY(singleView->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("single"),
                              15000);
    QTRY_VERIFY(singleAccessible->state().checked);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    pressRenderedButton(automaticView);
    QTRY_COMPARE_WITH_TIMEOUT(session->viewLayoutMode(), QString("automatic"),
                              15000);
    QTRY_VERIFY(automaticAccessible->state().checked);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(statusBar->property("modifiedIconState").toString(),
             QString("no"));
    QVERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/light/doc_modified_no.svg"));
    configure(0, 1, true, false, "en");
    QTRY_VERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/dark/doc_modified_no.svg"));
    configure(0, 1, false, false, "en");
    QTRY_VERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/light/doc_modified_no.svg"));
    QTRY_COMPARE(page->property("text").toString(), session->pageStatus());
    QTRY_COMPARE(detail->property("text").toString(),
                 session->wordCountStatus());
    QTRY_COMPARE(pageStyle->property("text").toString(),
                 session->pageStyleName());
    QVERIFY(!detail->property("text").toString().contains("KiB"));
    auto *accessible = QAccessible::queryAccessibleInterface(detail);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             session->wordCountStatus());
    accessible = QAccessible::queryAccessibleInterface(page);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), session->pageStatus());
    accessible = QAccessible::queryAccessibleInterface(pageStyle);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Page Style: Default Page Style"));
    QCOMPARE(accessible->text(QAccessible::Description),
             QString("Current Writer page style"));
    auto *modifiedAccessible = QAccessible::queryAccessibleInterface(modified);
    QVERIFY(modifiedAccessible);
    QCOMPARE(modifiedAccessible->text(QAccessible::Name),
             QString("Document not modified"));
    QCOMPARE(modifiedAccessible->text(QAccessible::Description),
             QString("No changes need saving"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    pressRenderedButton(modified);
    QTest::qWait(50);
    QCOMPARE(saved.size(), 0);
    QVERIFY(!session->savePending());
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("页面样式：Default Page Style"));
    QTRY_COMPARE(accessible->text(QAccessible::Description),
                 QString::fromUtf8("当前 Writer 页面样式"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Name),
                 QString::fromUtf8("文档未修改"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Description),
                 QString::fromUtf8("没有需要保存的更改"));
    QCOMPARE(pageStyle->property("text").toString(),
             QString("Default Page Style"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString("Page Style: Default Page Style"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Name),
                 QString("Document not modified"));

    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->wordCountStatus().startsWith("Selected:"), 10000);
    QTRY_COMPARE(detail->property("text").toString(),
                 session->wordCountStatus());
    QVERIFY(!session->dirty());
    capture("classic-status-bar-native-state");

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Q);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() &&
                                 !session->dirtyStateUnknown(),
                             10000);
    QTRY_COMPARE(statusBar->property("modifiedIconState").toString(),
                 QString("yes"));
    QVERIFY(modifiedIcon->property("source").toUrl().path().endsWith(
        "/light/doc_modified_yes.svg"));
    QTRY_COMPARE(modifiedAccessible->text(QAccessible::Name),
                 QString("Document modified"));
    QCOMPARE(modifiedAccessible->text(QAccessible::Description),
             QString("Activate to save the document"));
    capture("classic-status-bar-modified");
    modified->forceActiveFocus();
    QTRY_VERIFY(modified->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE(statusBar->property("modifiedIconState").toString(),
                 QString("no"));
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-status-bar-saved");

    session->close(false);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText().endsWith("q"), 10000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->pageStyleNameObserved(), 10000);
    QTRY_COMPARE(pageStyle->property("text").toString(),
                 QString("Default Page Style"));
    QVERIFY(pageStyle->isVisible());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(statusBar->property("modifiedIconState").toString(),
             QString("no"));
    QVERIFY(!commands->get("file.save")->enabled);
    QTRY_VERIFY(session->viewLayoutAvailable());
    // The translated Repeater model legitimately recreates its delegates.
    // Reacquire the visual item after the en/zh_CN/en round trip rather than
    // retaining a stale QQuickItem pointer across that QML lifecycle.
    bookView = findItem("statusViewLayout-book");
    QVERIFY(bookView);
    QVERIFY(bookView->isEnabled());
    capture("classic-status-bar-page-style-readonly");

    window->resize(800, 800);
    QTRY_VERIFY(!pageStyle->isVisible());
    QTRY_VERIFY(!viewLayout->isVisible());
    auto *zoomValue = findItem("statusZoomValue");
    QVERIFY(zoomValue && zoomValue->isVisible());
    const auto tabletBounds = zoomValue->mapRectToItem(
        window->contentItem(), zoomValue->boundingRect());
    QVERIFY(tabletBounds.left() >= 0.0 &&
            tabletBounds.right() <= window->width());
    capture("classic-status-bar-page-style-tablet");
    window->resize(390, 760);
    QTRY_VERIFY(!pageStyle->isVisible());
    QVERIFY(statusBar->height() >= 28.0 && statusBar->height() <= 30.0);
    capture("classic-status-bar-page-style-phone");
  }
  void classicSelectionModeWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("layoutMode", 0);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("classicStatusBarVisible", true);
    const auto source = temporary.path() + "/Selection mode owned.odt";
    const auto readonly = temporary.path() + "/Selection mode readonly.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    QVERIFY(QFile::copy(source, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>(
              "statusSelectionModePopup"))
        QMetaObject::invokeMethod(popup, "close");
      if (auto *popup = window->findChild<QObject *>(
              "classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown() &&
                                 session->selectionModeAvailable(),
                             10000);
    QCOMPARE(session->selectionMode(), 0);
    auto *document = findItem("documentView");
    auto *control = findItem("statusSelectionMode");
    auto *icon = findItem("statusSelectionModeIcon");
    auto *popup = window->findChild<QObject *>("statusSelectionModePopup");
    auto *classicPopup =
        window->findChild<QObject *>("classicReferenceMenu");
    auto *chrome = findItem("classicChrome");
    QVERIFY(document && control && icon && popup && classicPopup && chrome);
    QVERIFY(control->isVisible() && control->isEnabled());
    QTRY_COMPARE(qRound(control->width()), 32);
    QVERIFY(icon->property("source").toUrl().path().endsWith(
        "/light/selection-mode-standard-selection.png"));
    auto *controlAccessible = QAccessible::queryAccessibleInterface(control);
    QVERIFY(controlAccessible);
    QCOMPARE(controlAccessible->role(), QAccessible::Button);
    QCOMPARE(controlAccessible->text(QAccessible::Name),
             QString("Standard selection"));

    pressRenderedButton(control);
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *standard = findItem("statusSelectionModeStandard");
    auto *extending = findItem("statusSelectionModeExtending");
    auto *adding = findItem("statusSelectionModeAdding");
    auto *block = findItem("statusSelectionModeBlock");
    QVERIFY(standard && extending && adding && block);
    for (auto *choice : {standard, extending, adding, block}) {
      QVERIFY(choice->isVisible() && choice->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(choice);
      QVERIFY(accessible);
      QCOMPARE(accessible->role(), QAccessible::RadioButton);
      QVERIFY(accessible->state().checkable);
    }
    QVERIFY(QAccessible::queryAccessibleInterface(standard)->state().checked);
    QVERIFY(!QAccessible::queryAccessibleInterface(block)->state().checked);
    capture("classic-selection-mode-status-popup");

    pressRenderedButton(block);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 3, 15000);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(icon->property("source").toUrl().path().endsWith(
        "/light/selection-mode-block-selection.png"));
    QTRY_COMPARE(controlAccessible->text(QAccessible::Name),
                 QString("Block selection"));

    control->forceActiveFocus();
    QTRY_VERIFY(control->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(popup->property("visible").toBool());
    standard = findItem("statusSelectionModeStandard");
    QVERIFY(standard && standard->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 0, 15000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto selectCurrentEntry = [&](const QString &uno,
                                        QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("uno").toString() == uno)
          index = i;
      QVERIFY2(index >= 0, qPrintable("missing Classic menu entry " + uno));
      list->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(
          list, "positionViewAtIndex", Q_ARG(int, index), Q_ARG(int, 0)));
      QTRY_VERIFY((entry = list->property("currentItem")
                               .value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + uno &&
                  entry->isVisible());
    };
    pressRenderedButton(findItem("classic-menu-1"));
    QTRY_VERIFY(classicPopup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Edit"));
    QQuickItem *selectionMenu = nullptr;
    selectCurrentEntry(QStringLiteral(".uno:SelectionModeMenu"),
                       selectionMenu);
    QVERIFY(selectionMenu->isEnabled());
    pressRenderedButton(selectionMenu);
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Selection Mode"));
    QQuickItem *blockEntry = nullptr;
    selectCurrentEntry(QStringLiteral(".uno:SelectionModeBlock"),
                       blockEntry);
    auto *blockAccessible = QAccessible::queryAccessibleInterface(blockEntry);
    QVERIFY(blockAccessible);
    QCOMPARE(blockAccessible->text(QAccessible::Name), QString("Block Area"));
    QVERIFY(blockAccessible->state().checkable);
    QVERIFY(!blockAccessible->state().checked);
    capture("classic-selection-mode-edit-menu");
    pressRenderedButton(blockEntry);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 3, 15000);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->selectionModeKnown() &&
                                 session->selectionModeAvailable(),
                             10000);
    QCOMPARE(session->selectionMode(), 0);
    control = findItem("statusSelectionMode");
    QVERIFY(control && control->isVisible() && control->isEnabled());
    pressRenderedButton(control);
    QTRY_VERIFY(popup->property("visible").toBool());
    adding = findItem("statusSelectionModeAdding");
    QVERIFY(adding && adding->isEnabled());
    pressRenderedButton(adding);
    QTRY_COMPARE_WITH_TIMEOUT(session->selectionMode(), 2, 15000);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    capture("classic-selection-mode-readonly");

    QVERIFY(uiLanguage->setLocale("zh_CN"));
    control = findItem("statusSelectionMode");
    QVERIFY(control);
    controlAccessible = QAccessible::queryAccessibleInterface(control);
    QVERIFY(controlAccessible);
    QTRY_COMPARE(controlAccessible->text(QAccessible::Name),
                 QString::fromUtf8("追加选择"));
    pressRenderedButton(control);
    QTRY_VERIFY(popup->property("visible").toBool());
    standard = findItem("statusSelectionModeStandard");
    adding = findItem("statusSelectionModeAdding");
    QVERIFY(standard && adding);
    QTRY_COMPARE(standard->property("text").toString(),
                 QString::fromUtf8("标准选择"));
    QTRY_COMPARE(adding->property("text").toString(),
                 QString::fromUtf8("追加选择"));
    QVERIFY(QAccessible::queryAccessibleInterface(adding)->state().checked);
    capture("classic-selection-mode-zh-cn");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(controlAccessible->text(QAccessible::Name),
                 QString("Adding selection"));

    window->resize(800, 800);
    QTRY_VERIFY(!control->isVisible());
    capture("classic-selection-mode-tablet");
  }
  void classicLanguageStatusWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/Language status owned.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("language selection.odt"), source));
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("statusLanguagePopup"))
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *language = findItem("statusBarLanguage");
    QVERIFY(document && language);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int i = 0; i < 5; ++i)
      QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(language->isVisible() && language->isEnabled());
    QCOMPARE(language->property("text").toString(), QString("English (USA)"));
    QVERIFY(language->property("flatWhenIdle").toBool());
    QVERIFY(!language->property("labelClipped").toBool());
    auto *accessible = QAccessible::queryAccessibleInterface(language);
    QVERIFY(accessible);
    QVERIFY(accessible->text(QAccessible::Name).contains("English (USA)"));
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::languageSelectionFinished);
    auto *popup = window->findChild<QObject *>("statusLanguagePopup");
    QVERIFY(popup && !popup->property("visible").toBool());
    language->forceActiveFocus();
    QTRY_VERIFY(language->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    pressRenderedButton(language);
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    auto *french = findItem("statusLanguage-French-France");
    QVERIFY(french && french->isVisible() && french->isEnabled());
    pressRenderedButton(french);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_COMPARE(session->languageStatus(), QString("French (France);fr-FR"));
    QTRY_COMPARE(language->property("text").toString(),
                 QString("French (France)"));
    QVERIFY(session->dirty() && document->hasActiveFocus());
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(!session->dirty());
    capture("classic-language-status");

    // Exercise the original Tools > Language > For Selection hierarchy.  The
    // parent menus are activated by mouse, then the bounded native language is
    // chosen through the ListView keyboard path.
    pressRenderedButton(findItem("classic-menu-8"));
    auto *classicPopup =
        window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(classicPopup && classicPopup->property("visible").toBool());
    QQuickItem *languageMenu = nullptr;
    QTRY_VERIFY((languageMenu = findItem(
                     "classic-menu-entry-.uno:LanguageMenu")) &&
                languageMenu->isVisible());
    pressRenderedButton(languageMenu);
    QQuickItem *selectionMenu = nullptr;
    QTRY_VERIFY((selectionMenu = findItem(
                     "classic-menu-entry-.uno:SetLanguageSelectionMenu")) &&
                selectionMenu->isVisible());
    pressRenderedButton(selectionMenu);
    auto *entries = findItem("classicMenuEntries");
    auto *englishEntry =
        findItem("classic-menu-entry-language-Current-English-USA");
    auto *frenchEntry =
        findItem("classic-menu-entry-language-Current-French-France");
    QVERIFY(entries && englishEntry && frenchEntry && frenchEntry->isEnabled());
    auto *englishAccessible =
        QAccessible::queryAccessibleInterface(englishEntry);
    auto *frenchAccessible = QAccessible::queryAccessibleInterface(frenchEntry);
    QVERIFY(englishAccessible && frenchAccessible);
    QVERIFY(englishAccessible->state().checkable &&
            englishAccessible->state().checked &&
            frenchAccessible->state().checkable &&
            !frenchAccessible->state().checked);
    QCOMPARE(frenchAccessible->text(QAccessible::Name),
             QString("French (France)"));
    capture("classic-language-selection-menu");
    const auto items = scriptVariant(
        findItem("classicChrome")->property("currentItems")).toList();
    int frenchIndex = -1;
    for (int i = 0; i < items.size(); ++i)
      if (items[i].toMap().value("languageName").toString() ==
          "French (France)")
        frenchIndex = i;
    QVERIFY(frenchIndex >= 0);
    entries->setProperty("currentIndex", frenchIndex);
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_COMPARE(session->languageStatus(), QString("French (France);fr-FR"));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(session->languageStatus(), QString("English (USA);en-US"));
    QTRY_VERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("readonly language selection.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->languageSelectionAvailable());
    QTRY_VERIFY(!language->isEnabled());
    capture("classic-language-status-readonly");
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
  void classicCompactToolbarGeometry() {
    const bool previousDevelopmentTools =
        window->property("developmentToolsVisible").toBool();
    const bool previousDesignMode = window->property("designMode").toBool();
    const bool previousScaleMode = window->property("scaleMode").toBool();
    auto restore = qScopeGuard([&] {
      if (session->ready())
        session->close(true);
      window->setProperty("developmentToolsVisible", previousDevelopmentTools);
      window->setProperty("designMode", previousDesignMode);
      window->setProperty("scaleMode", previousScaleMode);
    });
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("scaleMode", false);
    window->setProperty("designMode", false);
    window->setProperty("developmentToolsVisible", false);
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    auto *menubar = findItem("classicMenubar", chrome);
    auto *standard = findItem("classicStandardToolbar", chrome);
    auto *format = findItem("classicFormatToolbar", chrome);
    auto *canvas = findItem("documentCanvas");
    auto *ruler = findItem("classicHorizontalRuler");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(menubar && standard && format && canvas && ruler && document);
    QTRY_VERIFY(chrome->isVisible() && menubar->isVisible() &&
                standard->isVisible() && format->isVisible() &&
                canvas->isVisible() && ruler->isVisible());
    QCOMPARE(document->documentTopMargin(), 0.0);
    QCOMPARE(document->documentToItem(QPointF(0, 0)).y(), 0.0);
    window->setProperty("layoutMode", 1);
    QTRY_COMPARE(document->documentTopMargin(), 16.0);
    QCOMPARE(document->documentToItem(QPointF(0, 0)).y(), 16.0);
    window->setProperty("layoutMode", 0);
    QTRY_COMPARE(document->documentTopMargin(), 0.0);
    QCOMPARE(document->documentToItem(QPointF(0, 0)).y(), 0.0);
    QTRY_COMPARE(chrome->height(), 96.0);
    QCOMPARE(chrome->property("bandPadding").toInt(), 2);
    QCOMPARE(chrome->property("bandHeight").toInt(), 32);
    QCOMPARE(menubar->height(), 32.0);
    QCOMPARE(standard->height(), 32.0);
    QCOMPARE(format->height(), 32.0);
    QTRY_COMPARE(menubar->mapToScene(QPointF()).y(), 0.0);
    QCOMPARE(canvas->mapToScene(QPointF()).y(), 96.0);
    QCOMPARE(ruler->height(), 22.0); // Ruler fidelity remains independent.
    QCOMPARE(document->mapToScene(QPointF()).y(), 118.0);

    for (auto *bar : {standard, format}) {
      for (auto *loader : toolbarEntries(bar)) {
        auto *item = loader->property("item").value<QQuickItem *>();
        QVERIFY(item);
        QCOMPARE(item->height(), 30.0);
        const auto top = item->mapToItem(bar, QPointF()).y();
        QVERIFY(top >= 0.0 && top + item->height() <= bar->height());
      }
    }
    auto *style = findItem("classic-reference-.uno:StyleApply", format);
    auto *font = findItem("classic-reference-.uno:CharFontName", format);
    auto *size = findItem("classic-reference-.uno:FontHeight", format);
    QVERIFY(style && font && size);
    QCOMPARE(chrome->property("paragraphStyleSelectorWidth").toInt(), 194);
    QCOMPARE(chrome->property("fontFamilySelectorWidth").toInt(), 214);
    QCOMPARE(chrome->property("fontSizeSelectorWidth").toInt(), 89);
    QCOMPARE(style->height(), 30.0);
    QCOMPARE(font->height(), 30.0);
    QCOMPARE(size->height(), 30.0);
    QCOMPARE(style->width(), 194.0);
    QCOMPARE(font->width(), 214.0);
    QCOMPARE(size->width(), 89.0);

    const auto owned = temporary.path() + "/compact toolbar geometry.odt";
    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("formatting validation.odt");
    QVERIFY(QFile::copy(source, owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    QTRY_VERIFY(style->isEnabled() && font->isEnabled() && size->isEnabled());
    QTRY_VERIFY(!style->property("editText").toString().isEmpty());
    QTRY_COMPARE(font->property("editText").toString(),
                 QString("Liberation Serif"));
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-compact-toolbar-geometry");
    // The official reference was captured at 1280 physical px on a 1.25
    // output (1024 logical px). At that comparable allocation all three
    // selectors remain directly usable while later commands use overflow.
    window->resize(1024, 800);
    QTRY_VERIFY(style->isVisible() && font->isVisible() && size->isVisible());
    QTRY_VERIFY(!chrome->property("narrow").toBool());
    QVERIFY(chrome->property("fullMenuRequiredWidth").toInt() <= 1024);
    for (int index = 0; index < 11; ++index) {
      auto *menu = findItem(QString("classic-menu-%1").arg(index));
      QVERIFY(menu && menu->isVisible());
      QVERIFY(!menu->property("labelClipped").toBool());
    }
    auto *collapsedMenu = findItem("classicCollapsedMenu");
    QVERIFY(collapsedMenu && !collapsedMenu->isVisible());
    for (auto *selector : {style, font, size}) {
      const auto left = selector->mapToItem(format, QPointF()).x();
      const auto right = selector->mapToItem(
          format, QPointF(selector->width(), 0)).x();
      QVERIFY(left >= 0.0);
      QVERIFY(right <= format->width());
    }
    auto *overflow = findItem("classicFormatOverflow");
    QVERIFY(overflow && overflow->isVisible());
    capture("classic-selector-allocation-1024");
    checkLabels(window->contentItem());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }

  void classicReferenceStructureAndSizes() {
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *chrome = window->findChild<QQuickItem *>("classicChrome");
    QVERIFY(chrome);
    const auto menus =
        chrome->property("menus").value<QJSValue>().toVariant().toList();
    QCOMPARE(menus.size(), 11);
    const QStringList officialMenus{
        ".uno:PickList",   ".uno:EditMenu",       ".uno:ViewMenu",
        ".uno:InsertMenu", ".uno:FormatMenu",     ".uno:FormatStylesMenu",
        ".uno:TableMenu",  ".uno:FormatFormMenu", ".uno:ToolsMenu",
        ".uno:WindowList", ".uno:HelpMenu"};
    for (int i = 0; i < menus.size(); ++i)
      QCOMPARE(menus[i].toMap().value("uno").toString(), officialMenus[i]);
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true})
          for (const auto size : {QSize(1440, 900), QSize(1280, 800),
                                  QSize(800, 800), QSize(390, 760)})
            for (const auto language : {QString("en"), QString("zh")}) {
              configure(skin, density, dark, false, language);
              window->resize(size);
              QTest::qWait(15);
              auto *menubar = findItem("classicMenubar");
              auto *standard = findItem("classicStandardToolbar");
              auto *format = findItem("classicFormatToolbar");
              auto *canvas = window->findChild<QQuickItem *>("fixtureCanvas");
              QVERIFY(menubar && standard && format && canvas);
              QVERIFY(standard->isVisible() && format->isVisible());
              QVERIFY(format->mapToScene(QPointF()).y() >=
                      standard->mapToScene(QPointF()).y() + standard->height());
              QVERIFY(canvas->mapToScene(QPointF()).y() >=
                      format->mapToScene(QPointF()).y() + format->height());
              QVERIFY(canvas->width() >= 100 && canvas->height() >= 150);
              QQuickItem *scroll = nullptr, *footer = nullptr;
              for (auto *item : canvas->childItems())
                if (item->property("availableHeight").isValid())
                  scroll = item;
              for (auto *item : canvas->findChildren<QQuickItem *>()) {
                const auto text = item->property("text").toString();
                if (text.startsWith("LIVE COMMANDS:") ||
                    text.startsWith(QString::fromUtf8("真实命令：")))
                  footer = item;
              }
              QVERIFY(scroll && footer);
              auto *flick = scroll->property("contentItem").value<QQuickItem *>();
              QVERIFY(flick);
              const auto bottom = qMax(
                  0., scroll->property("contentHeight").toDouble() -
                          scroll->property("availableHeight").toDouble());
              // Long explanatory text may scroll, but every line must be
              // reachable on tablet/phone at every density and language.
              flick->setProperty("contentY", bottom);
              QTest::qWait(1);
              QVERIFY(footer->mapToItem(canvas, QPointF()).y() >= 0);
              QVERIFY(footer->mapToItem(canvas, QPointF(0, footer->height()))
                          .y() <= canvas->height());
              flick->setProperty("contentY", 0.);
              const bool narrow = chrome->property("narrow").toBool();
              const int required =
                  chrome->property("fullMenuRequiredWidth").toInt();
              QCOMPARE(narrow, size.width() < required);
              auto *collapsedMenu = findItem("classicCollapsedMenu");
              QVERIFY(collapsedMenu && collapsedMenu->isVisible() == narrow);
              if (!narrow) {
                auto *lastMenu = findItem("classic-menu-10");
                QVERIFY(lastMenu && lastMenu->isVisible());
                QVERIFY(!lastMenu->property("labelClipped").toBool());
                QVERIFY(lastMenu->mapToItem(
                                     menubar,
                                     QPointF(lastMenu->width(), 0)).x()
                        <= menubar->width());
              }
              checkLabels(window->contentItem());
              checkStandardIcons();
              checkFormattingIcons();
              checkOfficialToolbarGroups();
              capture(QString("classic-skin-%1-density-%2-dark-%3-%4x%5-%6")
                          .arg(skin)
                          .arg(density)
                          .arg(dark)
                          .arg(size.width())
                          .arg(size.height())
                          .arg(language));
            }
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    QTest::qWait(30);
    click("classic-menu-1");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("visible").toBool());
    QVERIFY(menu->property("x").toReal() >= 0 &&
            menu->property("y").toReal() >= 0);
    QVERIFY(menu->property("x").toReal() + menu->property("width").toReal() <=
            window->width());
    QVERIFY(menu->property("y").toReal() + menu->property("height").toReal() <=
            window->height());
    capture("classic-menu-open");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    window->setProperty("inspectorOpen", true);
    capture("classic-inspector");
    auto *sidebar = window->findChild<QQuickItem *>(
        "classicSidebar", Qt::FindChildrenRecursively);
    // The live and fixture panels are distinct objects; select the visible one.
    for (auto *candidate : window->findChildren<QQuickItem *>("classicSidebar"))
      if (candidate->isVisible())
        sidebar = candidate;
    QVERIFY(sidebar && sidebar->isVisible());
    auto *canvas = findItem("fixtureCanvas");
    QVERIFY(sidebar->mapToScene(QPointF()).x() >=
            canvas->mapToScene(QPointF(canvas->width(), 0)).x());
    QVERIFY(sidebar->mapToScene(QPointF(sidebar->width(), 0)).x() <=
            window->width());
    sidebar->setProperty("deck", 3);
    capture("classic-navigator");
    window->setProperty("inspectorOpen", false);
  }
  void classicOfficialTextContextMenu() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("mixed script formatting.odt");
    const auto owned = temporary.path() + "/official text context.odt";
    QVERIFY(QFile::copy(source, owned));
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *list = window->findChild<QQuickItem *>("classicMenuEntries");
    auto *header = window->findChild<QQuickItem *>("classicMenuHeader");
    QVERIFY(document && chrome && popup && list && header);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(popup, "close");
      if (session->ready())
        session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->textContextValid());
    QTRY_VERIFY(!session->textSelectionValid());
    QGuiApplication::clipboard()->setText(
        QStringLiteral("Official context clipboard text"));
    QTRY_VERIFY(commands->get("edit.paste")->enabled);
    QTRY_VERIFY(commands->get("edit.pasteUnformatted")->enabled);
    QTRY_VERIFY(commands->get("writer.insertComment")->enabled &&
                session->commentInsertionAvailable());
    QTRY_VERIFY(!commands->get("edit.cut")->enabled &&
                !commands->get("edit.copy")->enabled);
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(!header->isVisible());
    QVERIFY(popup->property("x").toReal() >= 12 &&
            popup->property("y").toReal() >= 12);
    QVERIFY(popup->property("x").toReal() +
                popup->property("width").toReal() <=
            window->width() - 12);
    QVERIFY(popup->property("y").toReal() +
                popup->property("height").toReal() <=
            window->height() - 12);

    const auto sequence = [&] {
      QStringList result;
      for (const auto &value :
           scriptVariant(chrome->property("currentItems")).toList()) {
        const auto entry = value.toMap();
        result.append(entry.value("separator").toBool()
                          ? "|" : entry.value("uno").toString());
      }
      return result;
    };
    QCOMPARE(sequence(),
             QStringList({".uno:Paste", ".uno:PasteSpecialMenu", "|",
                          ".uno:FormatPaintbrush", ".uno:ResetAttributes",
                          ".uno:CharacterMenu", ".uno:ParagraphMenu",
                          ".uno:NumberingMenu", "|", ".uno:InsertAnnotation",
                          "|", ".uno:PageDialog"}));
    QCOMPARE(list->property("count").toInt(), 12);
    QVERIFY(!findItem("classic-menu-entry-edit.cut") ||
            !findItem("classic-menu-entry-edit.cut")->isVisible());
    QVERIFY(!findItem("classic-menu-entry-edit.copy") ||
            !findItem("classic-menu-entry-edit.copy")->isVisible());
    QVERIFY(!findItem("classic-menu-entry-writer.updateTableOfContents") ||
            !findItem("classic-menu-entry-writer.updateTableOfContents")
                 ->isVisible());
    auto *paste = findItem("classic-menu-entry-edit.paste");
    auto *pasteSpecial = findItem("classic-menu-entry-.uno:PasteSpecialMenu");
    auto *comment = findItem("classic-menu-entry-writer.insertComment");
    auto *pageStyle = findItem("classic-menu-entry-.uno:PageDialog");
    QVERIFY(paste && paste->isVisible() && paste->isEnabled());
    QVERIFY(pasteSpecial && pasteSpecial->isVisible() &&
            pasteSpecial->isEnabled());
    QVERIFY(comment && comment->isVisible() && comment->isEnabled());
    auto *commentAccessible = QAccessible::queryAccessibleInterface(comment);
    QVERIFY(commentAccessible && !commentAccessible->state().disabled);
    QCOMPARE(commentAccessible->text(QAccessible::Name),
             QString("Insert Comment"));
    QVERIFY(pageStyle && pageStyle->isVisible() && !pageStyle->isEnabled());
    auto *pageAccessible = QAccessible::queryAccessibleInterface(pageStyle);
    QVERIFY(pageAccessible && pageAccessible->state().disabled);
    QCOMPARE(pageAccessible->text(QAccessible::Name),
             QString("Page Style... — not implemented"));
    capture("classic-text-context-empty-light");

    pressRenderedButton(pasteSpecial);
    QTRY_VERIFY(popup->property("visible").toBool() && header->isVisible());
    QCOMPARE(sequence(),
             QStringList({".uno:PasteUnformatted", ".uno:PasteSpecial"}));
    auto *plain = findItem("classic-menu-entry-edit.pasteUnformatted");
    auto *generic = findItem("classic-menu-entry-.uno:PasteSpecial");
    QVERIFY(plain && plain->isVisible() && plain->isEnabled());
    QVERIFY(generic && generic->isVisible() && !generic->isEnabled());
    capture("classic-text-context-paste-special");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    for (char ch : QByteArray("Selected context text"))
      QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("edit.cut")->enabled &&
                commands->get("edit.copy")->enabled);
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    const auto selectedSequence = sequence();
    QCOMPARE(selectedSequence.value(0), QString(".uno:Cut"));
    QCOMPARE(selectedSequence.value(1), QString(".uno:Copy"));
    QCOMPARE(selectedSequence.value(2), QString(".uno:Paste"));
    capture("classic-text-context-selection");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());

    configure(1, 2, true, false, "en");
    window->resize(390, 760);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("x").toReal() >= 12 &&
            popup->property("x").toReal() +
                popup->property("width").toReal() <=
                window->width() - 12);
    QVERIFY(popup->property("y").toReal() >= 12 &&
            popup->property("y").toReal() +
                popup->property("height").toReal() <=
                window->height() - 12);
    capture("classic-text-context-phone-dark");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicDesktopMenubarRootChrome() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("developmentToolsVisible", false);
    const auto source = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir()
                            .filePath("mixed script formatting.odt");
    const auto owned = temporary.path() + "/classic cascade.odt";
    QVERIFY(QFile::copy(source, owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *chrome = findItem("classicChrome");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QQuickItem *format = nullptr;
    QVERIFY(popup && chrome && document);
    QTRY_VERIFY((format = findItem("classic-menu-4")) && format->isVisible());
    auto cleanup = qScopeGuard([&] {
      if (popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (session->ready())
        session->close(true);
      window->setProperty("developmentToolsVisible", true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    pressRenderedButton(format);
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *header = findItem("classicMenuHeader");
    auto *list = findItem("classicMenuEntries");
    QVERIFY(header && list);
    QVERIFY(!header->isVisible());
    QVERIFY(popup->property("menuHeaderVisible").isValid());
    QVERIFY(!popup->property("menuHeaderVisible").toBool());
    QTRY_VERIFY(list->height() > 0 && list->property("contentHeight").toReal() > 0);
    QVERIFY2(list->property("contentHeight").toReal() <= list->height() + 1.0,
             "The official Format root must fit without title-chrome scrolling");
    const auto items = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(items.size(), 33);
    QCOMPARE(items.constLast().toMap().value("uno").toString(),
             QString(".uno:GroupMenu"));
    capture("classic-format-menubar-root");

    auto *text = findItem("classic-menu-entry-.uno:FormatTextMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(text && cascade);
    auto *textAccessible = QAccessible::queryAccessibleInterface(text);
    QVERIFY(textAccessible && !textAccessible->state().disabled);
    QCOMPARE(textAccessible->text(QAccessible::Name), QString("Text"));
    pressRenderedButton(text);
    QTRY_VERIFY(cascade->property("visible").toBool());
    auto *cascadeHeader = findItem("classicCascadeMenuHeader");
    QVERIFY(cascadeHeader);
    QVERIFY(!header->isVisible());
    QVERIFY(!cascadeHeader->isVisible());
    QVERIFY(!popup->property("menuHeaderVisible").toBool());
    QVERIFY(cascade->property("x").toReal()
            >= popup->property("x").toReal()
               + popup->property("width").toReal() - 4.0);
    QVERIFY(cascade->property("x").toReal()
                + cascade->property("width").toReal()
            <= window->width() - 12.0);
    auto *cascadeList = findItem("classicMenuEntries");
    QVERIFY(cascadeList && cascadeList != list);
    QTRY_VERIFY(cascadeList->hasActiveFocus());
    const auto textItems = scriptVariant(chrome->property("currentItems")).toList();
    QVERIFY(!textItems.isEmpty());
    QCOMPARE(textItems.constFirst().toMap().value("uno").toString(),
             QString(".uno:Bold"));
    capture("classic-format-menubar-nested");

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QVERIFY(popup->property("visible").toBool());
    QQuickItem *restoredText = nullptr;
    QTRY_VERIFY((restoredText = findItem("classic-menu-entry-.uno:FormatTextMenu"))
                && restoredText->hasActiveFocus());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    cascadeList = findItem("classicMenuEntries");
    QVERIFY(cascadeList && cascadeList != list);
    QTRY_VERIFY(cascadeList->hasActiveFocus());
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                      QPoint(window->width() - 24, window->height() - 48));
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(format->hasActiveFocus());

    pressRenderedButton(format);
    QTRY_VERIFY(popup->property("visible").toBool());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    QQuickItem *bold = nullptr;
    QTRY_VERIFY((bold = findItem("classic-menu-entry-writer.bold"))
                && bold->isEnabled());
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    pressRenderedButton(bold);
    QTRY_COMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched.constFirst().constFirst().toString(),
             QString("writer.bold"));
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty());

    pressRenderedButton(format);
    QTRY_VERIFY(popup->property("visible").toBool());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(cascade->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!cascade->property("visible").toBool());
    QVERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(format->hasActiveFocus());

    window->resize(390, 760);
    auto *collapsed = findItem("classicCollapsedMenu");
    QTRY_VERIFY(collapsed && collapsed->isVisible());
    pressRenderedButton(collapsed);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_VERIFY(header->isVisible());
    QVERIFY(popup->property("menuHeaderVisible").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Writer menus"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(collapsed->hasActiveFocus());
  }
  void classicStandardIconStates() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *open = findItem("classic-reference-.uno:OpenFromWriter");
    auto *save = findItem("tool-file.save");
    auto *print = findItem("classic-reference-.uno:Print");
    auto *fontColor = findItem("classic-reference-.uno:Color");
    QVERIFY(open && save && print && fontColor);
    QVERIFY(open->isEnabled());
    QVERIFY(!save->isEnabled() && !print->isEnabled());
    QQuickItem *fileMenu = nullptr;
    // The preceding status-bar workflow performs a real en/zh_CN/en
    // retranslation. Menu delegates are therefore recreated on the next
    // polish cycle; require the current rendered delegate rather than
    // assuming that the old Repeater instance survived translation.
    QTRY_VERIFY((fileMenu = findItem("classic-menu-0")) &&
                fileMenu->isVisible());
    for (auto *button : {open, save, print, fontColor, fileMenu}) {
      QVERIFY(button->property("flatWhenIdle").toBool());
      QVERIFY(!button->property("chromeEmphasized").toBool());
      QCOMPARE(QQmlProperty(button, "background.color").read().value<QColor>(),
               QColor(Qt::transparent));
      QCOMPARE(QQmlProperty(button, "background.border.width").read().toInt(),
               0);
    }
    checkStandardIcons();
    checkFormattingIcons();
    open->forceActiveFocus();
    QTRY_VERIFY(open->hasActiveFocus());
    QVERIFY(open->property("chromeEmphasized").toBool());
    QVERIFY(QQmlProperty(open, "background.border.color")
                .read().value<QColor>().alpha() > 0);
    QVERIFY(QQmlProperty(open, "background.border.width").read().toInt() > 0);
    capture("classic-icon-focus");
    const auto center = open->mapToScene(QPointF(open->width()/2, open->height()/2)).toPoint();
    QTest::mouseMove(window, center);
    QTRY_VERIFY(open->property("hovered").toBool());
    const auto hoverColor = QQmlProperty(open, "background.color")
                                .read().value<QColor>();
    QVERIFY(hoverColor.alpha() > 0);
    capture("classic-icon-hover", true);
    QTest::mousePress(window, Qt::LeftButton, {}, center);
    QTRY_VERIFY(open->property("down").toBool());
    const auto pressedColor = QQmlProperty(open, "background.color")
                                  .read().value<QColor>();
    QVERIFY(pressedColor.alpha() > 0);
    QVERIFY(pressedColor != hoverColor);
    capture("classic-icon-pressed", true);
    // Release outside the trigger to avoid opening the file chooser.
    QTest::mouseRelease(window, Qt::LeftButton, {}, QPoint(15, 740));
    QTRY_VERIFY(!open->property("down").toBool());
    for (bool dark : {false, true}) {
      configure(0, 0, dark, true, "en");
      checkStandardIcons();
      checkFormattingIcons();
      capture(QString("classic-icon-high-contrast-%1").arg(dark));
    }
    configure(0, 0, false, false, "en");
  }
  void classicToolbarSplitControllers() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *chrome = findItem("classicChrome");
    auto *toolbar = findItem("classicStandardToolbar");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && toolbar && popup);
    // The Open split-button empty state is part of this fixture.  Other
    // Design Lab tests may legitimately record documents in the same private
    // model, so establish the state explicitly instead of depending on order.
    QVERIFY(recentDocuments->clear());
    auto cleanup = qScopeGuard([&] {
      if (popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (auto *dialog = window->property("saveCopyDialog").value<QObject *>())
        QMetaObject::invokeMethod(dialog, "close");
      if (QTest::currentTestFailed())
        capture("classic-toolbar-split-failure");
      session->close(true);
      recentDocuments->clear();
      window->setProperty("designMode", true);
      window->setProperty("designScenario", 8);
      configure(0, 0, false, false, "en");
    });

    QQuickItem *open = nullptr;
    QQuickItem *create = nullptr;
    QQuickItem *save = nullptr;
    QQuickItem *paste = nullptr;
    QTRY_VERIFY((create = findItem("classic-dropdown-.uno:AddDirect")) &&
                (open = findItem("classic-dropdown-.uno:OpenFromWriter")) &&
                (save = findItem("classic-dropdown-.uno:Save")) &&
                (paste = findItem("classic-dropdown-.uno:Paste")) &&
                create->isVisible() && create->isEnabled() &&
                open->isVisible() && open->isEnabled() &&
                save->isVisible() && !save->isEnabled() &&
                paste->isVisible() && !paste->isEnabled());
    for (auto *button : {create, open, save, paste}) {
      QVERIFY(button->width() >= 10);
      QVERIFY(button->height() > 0);
      QCOMPARE(button->height(), open->height());
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QVERIFY(accessible->text(QAccessible::Name).endsWith(" options"));
    }
    create->forceActiveFocus();
    QTRY_VERIFY(create->hasActiveFocus());
    pressRenderedButton(create);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    const auto newItems = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(newItems.size(), 15);
    QCOMPARE(newItems[0].toMap().value("uno").toString(),
             QString("private:factory/swriter"));
    QVERIFY(newItems[0].toMap().value("newWriterDocument").toBool());
    QCOMPARE(newItems[1].toMap().value("uno").toString(),
             QString("private:factory/scalc"));
    QVERIFY(newItems[6].toMap().value("separator").toBool());
    QCOMPARE(newItems[14].toMap().value("uno").toString(),
             QString(".uno:NewDoc"));
    auto *writer = findItem("classic-menu-entry-private:factory/swriter");
    auto *spreadsheet = findItem("classic-menu-entry-private:factory/scalc");
    QVERIFY(writer && writer->isVisible() && writer->isEnabled());
    QVERIFY(spreadsheet && spreadsheet->isVisible() &&
            !spreadsheet->isEnabled());
    QCOMPARE(QAccessible::queryAccessibleInterface(writer)->text(
                 QAccessible::Name), QString("Text Document"));
    QVERIFY(QAccessible::queryAccessibleInterface(spreadsheet)->text(
                QAccessible::Name).contains("not implemented"));
    auto *templates = findItem("classic-menu-entry-.uno:NewDoc");
    QVERIFY(templates && templates->isVisible() && !templates->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(templates)->text(
                QAccessible::Name).contains("not implemented"));
    capture("classic-new-split-menu");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(create->hasActiveFocus());

    open->forceActiveFocus();
    QTRY_VERIFY(open->hasActiveFocus());
    pressRenderedButton(open);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    const auto recent = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(recent.size(), 1);
    QVERIFY(recent.first().toMap().value("recentPlaceholder").toBool());
    auto *emptyRecent = findItem("classic-menu-entry-recent-document-empty");
    QVERIFY(emptyRecent && emptyRecent->isVisible() && !emptyRecent->isEnabled());
    capture("classic-open-split-empty");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(open->hasActiveFocus());

    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/toolbar split source.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QGuiApplication::clipboard()->setText(QStringLiteral("toolbar split text"));
    QTRY_VERIFY(commands->get("edit.pasteUnformatted")->enabled);
    QTRY_VERIFY(save->isEnabled() && paste->isEnabled());

    revealStandardToolbarButton(save, toolbar);
    pressRenderedButton(save);
    QTRY_VERIFY(popup->property("visible").toBool());
    const auto saveItems = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(saveItems.size(), 6);
    QCOMPARE(saveItems[0].toMap().value("uno").toString(), QString(".uno:SaveAs"));
    QCOMPARE(saveItems[1].toMap().value("uno").toString(), QString(".uno:ExportTo"));
    QCOMPARE(saveItems[2].toMap().value("uno").toString(), QString(".uno:SaveACopy"));
    QCOMPARE(saveItems[3].toMap().value("uno").toString(), QString(".uno:SaveAsTemplate"));
    QVERIFY(saveItems[4].toMap().value("separator").toBool());
    QCOMPARE(saveItems[5].toMap().value("uno").toString(), QString(".uno:SaveAsRemote"));
    auto *saveAs = findItem("classic-menu-entry-file.saveAs");
    auto *exportTo = findItem("classic-menu-entry-file.exportHtml");
    QQuickItem *saveCopy = nullptr;
    auto *saveTemplate = findItem("classic-menu-entry-.uno:SaveAsTemplate");
    auto *saveRemote = findItem("classic-menu-entry-.uno:SaveAsRemote");
    QVERIFY(saveAs && saveAs->isEnabled());
    QVERIFY(exportTo && exportTo->isEnabled());
    // The popup ListView creates and binds its command delegates
    // asynchronously. Resolve the rendered delegate after its Registry
    // availability binding settles instead of inspecting the first recycled
    // instance returned in the opening frame.
    QTRY_VERIFY((saveCopy = findItem("classic-menu-entry-file.saveCopy")) &&
                saveCopy->isVisible() && saveCopy->isEnabled());
    QVERIFY(saveTemplate && !saveTemplate->isEnabled());
    QVERIFY(saveRemote && !saveRemote->isEnabled());
    capture("classic-save-split-menu");
    QSignalSpy saveTriggered(commands.get(), &lm::CommandRegistry::triggered);
    pressRenderedButton(saveCopy);
    QTRY_COMPARE(saveTriggered.size(), 1);
    QCOMPARE(saveTriggered.constFirst().constFirst().toString(),
             QString("file.saveCopy"));
    QTRY_VERIFY(!popup->property("visible").toBool());
    QPointer<QObject> saveCopyDialog;
    QTRY_VERIFY((saveCopyDialog =
                     window->property("saveCopyDialog").value<QObject *>()) &&
                saveCopyDialog->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!saveCopyDialog ||
                !saveCopyDialog->property("visible").toBool());

    revealStandardToolbarButton(paste, toolbar);
    paste->forceActiveFocus();
    QTRY_VERIFY(paste->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    const auto pasteItems = scriptVariant(chrome->property("currentItems")).toList();
    QCOMPARE(pasteItems.size(), 1);
    QCOMPARE(pasteItems.first().toMap().value("registryId").toString(),
             QString("edit.pasteUnformatted"));
    auto *plain = findItem("classic-menu-entry-edit.pasteUnformatted");
    QVERIFY(plain && plain->isVisible() && plain->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(plain);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Paste Unformatted Text"));
    capture("classic-paste-split-menu");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
  }
  void classicNewWriterWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto source = temporary.path() + "/New document source 中文.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *toolbar = findItem("classicStandardToolbar");
    auto *newButton = findItem("classic-reference-.uno:AddDirect");
    QVERIFY(document && toolbar && newButton && newButton->isEnabled());
    revealStandardToolbarButton(newButton, toolbar);
    auto *accessible = QAccessible::queryAccessibleInterface(newButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("New"));
    newButton->forceActiveFocus();
    QTRY_VERIFY(newButton->hasActiveFocus());

    const auto cleanup = qScopeGuard([&] {
      if (auto *picker = window->property("saveAsDialog").value<QObject *>())
        QMetaObject::invokeMethod(picker, "close");
      if (auto *dialog =
              window->findChild<QObject *>("unsavedDocumentDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      if (QTest::currentTestFailed())
        capture("classic-new-writer-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      QCoreApplication::processEvents();
    });

    auto epoch = session->documentEpoch();
    pressRenderedButton(newButton); // Official Standard toolbar mouse path.
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QCOMPARE(session->documentUrl(), QUrl());
    QCOMPARE(session->title(), QString("Untitled 1"));
    QVERIFY(!session->dirty() && !session->readOnly());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-new-writer-untitled");

    // The official Standard toolbar split menu must route its supported
    // Writer row through the same typed application-owned New workflow. Other
    // LibreOffice module rows remain visible reference entries, not fake
    // capabilities.
    epoch = session->documentEpoch();
    auto *newDropDown = findItem("classic-dropdown-.uno:AddDirect");
    QVERIFY(newDropDown && newDropDown->isVisible() &&
            newDropDown->isEnabled());
    newDropDown->forceActiveFocus();
    QTRY_VERIFY(newDropDown->hasActiveFocus());
    pressRenderedButton(newDropDown);
    auto *newMenu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(newMenu);
    QTRY_VERIFY(newMenu->property("visible").toBool());
    auto *writerEntry = findItem("classic-menu-entry-private:factory/swriter");
    QVERIFY(writerEntry && writerEntry->isVisible() &&
            writerEntry->isEnabled());
    pressRenderedButton(writerEntry);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QCOMPARE(session->documentUrl(), QUrl());
    QCOMPARE(session->title(), QString("Untitled 1"));
    QVERIFY(!session->dirty() && !session->readOnly());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-new-split-writer-untitled");

    QGuiApplication::clipboard()->setText(QStringLiteral("Unsaved new 中文"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(),
                 QStringLiteral("Unsaved new 中文"));
    QTRY_VERIFY(session->dirty());
    QSignalSpy protectedAction(session.get(),
                               &lm::DocumentSession::protectedAction);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    epoch = session->documentEpoch();
    QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
    QTRY_COMPARE(protectedAction.size(), 1);
    QCOMPARE(protectedAction.last()[0].toString(), QString("new"));
    QCOMPARE(session->documentEpoch(), epoch);
    auto *unsaved =
        window->findChild<QObject *>("unsavedDocumentDialog");
    QVERIFY(unsaved);
    QTRY_VERIFY(unsaved->property("visible").toBool());

    pressRenderedButton(findItem("protectionSave"));
    QTRY_VERIFY(window->property("waitingForSave").toBool());
    QPointer<QObject> picker;
    QTRY_VERIFY((picker =
                     window->property("saveAsDialog").value<QObject *>()) &&
                picker->property("visible").toBool());
    QQuickItem *filename = nullptr;
    QTRY_VERIFY((filename = visibleFileNameField()));
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QVERIFY(!window->property("waitingForSave").toBool());
    QVERIFY(window->property("protectionError")
                .toString()
                .contains("Save canceled"));
    QVERIFY(unsaved->property("visible").toBool());
    QCOMPARE(session->documentEpoch(), epoch);
    QVERIFY(session->dirty() && saved.isEmpty());
    capture("classic-new-save-canceled");

    pressRenderedButton(findItem("protectionDiscard"));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QVERIFY(!session->dirty());
    QCOMPARE(session->documentUrl(), QUrl());
    QTRY_VERIFY(document->hasActiveFocus());

    // The unchanged official File > New row must also work with keyboard
    // activation and restore focus to the new document.
    epoch = session->documentEpoch();
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    auto *entries = findItem("classicMenuEntries");
    QVERIFY(menu && entries);
    QTRY_VERIFY(menu->property("visible").toBool());
    entries->setProperty("currentIndex", 0);
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != epoch,
                             20000);
    QCOMPARE(session->title(), QString("Untitled 1"));
    QCOMPARE(session->documentUrl(), QUrl());
    QVERIFY(!session->dirty() && !session->readOnly());
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicCloseWriterWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    session->close(true);
    QTRY_VERIFY(!session->ready());

    auto *document = findItem("documentView");
    auto *fileMenu = findItem("classic-menu-0");
    QObject *popup = nullptr;
    QQuickItem *entries = nullptr;
    QVERIFY(document && fileMenu);
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto closeEntry = [&](QQuickItem *&entry) {
      pressRenderedButton(fileMenu);
      QTRY_VERIFY((popup =
                       window->findChild<QObject *>("classicReferenceMenu")) &&
                  (entries = findItem("classicMenuEntries")));
      QTRY_VERIFY(popup->property("visible").toBool());
      const auto items = scriptVariant(
          findItem("classicChrome")->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("uno").toString() == ".uno:CloseDoc")
          index = i;
      QVERIFY(index >= 0);
      entries->setProperty("currentIndex", index);
      QTRY_VERIFY((entry =
                       entries->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-.uno:CloseDoc");
    };
    const auto cleanup = qScopeGuard([&] {
      if (popup && popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (auto *dialog = window->findChild<QObject *>("unsavedDocumentDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      if (QTest::currentTestFailed()) capture("classic-close-writer-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      QCoreApplication::processEvents();
    });

    // The official row stays visible while no document is open, but is not an
    // active command until the typed session has a live document.
    QQuickItem *entry = nullptr;
    closeEntry(entry);
    QVERIFY(!entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Close"));
    capture("classic-close-disabled");

    // Exit is application-owned: it remains enabled with no live document,
    // while preserving the official Writer row, label and order.
    const auto fileItems = scriptVariant(
        findItem("classicChrome")->property("currentItems")).toList();
    int exitIndex = -1;
    for (int i = 0; i < fileItems.size(); ++i)
      if (fileItems[i].toMap().value("uno").toString() == ".uno:Quit")
        exitIndex = i;
    QVERIFY(exitIndex >= 0);
    entries->setProperty("currentIndex", exitIndex);
    QVERIFY(QMetaObject::invokeMethod(entries, "positionViewAtIndex",
                                      Q_ARG(int, exitIndex), Q_ARG(int, 0)));
    QQuickItem *exitEntry = nullptr;
    QTRY_VERIFY((exitEntry =
                     entries->property("currentItem").value<QQuickItem *>()) &&
                exitEntry->objectName() == "classic-menu-entry-.uno:Quit" &&
                exitEntry->isEnabled());
    auto *exitAccessible = QAccessible::queryAccessibleInterface(exitEntry);
    QVERIFY(exitAccessible && !exitAccessible->state().disabled);
    QCOMPARE(exitAccessible->text(QAccessible::Name), QString("Exit"));
    capture("classic-exit-enabled");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    const auto source = temporary.path() + "/Close document source 中文.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), source));
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->readOnly() && !session->dirty());
    auto *undo = commands->get("edit.undo");
    auto *redo = commands->get("edit.redo");
    QVERIFY(undo && redo);
    QTRY_VERIFY(!undo->enabled && !redo->enabled);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QStringLiteral("Close flow 中文"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText().startsWith(
        QStringLiteral("Close flow 中文")));
    QTRY_VERIFY(session->dirty() && undo->enabled);

    QSignalSpy protectedAction(session.get(),
                               &lm::DocumentSession::protectedAction);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto dirtyEpoch = session->documentEpoch();
    closeEntry(entry);
    QVERIFY(entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Close"));
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return); // Official File menu keyboard path.
    QTRY_COMPARE(protectedAction.size(), 1);
    QCOMPARE(protectedAction.last()[0].toString(), QString("close"));
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QVERIFY(session->ready() && session->dirty() && undo->enabled);
    auto *unsaved = window->findChild<QObject *>("unsavedDocumentDialog");
    QVERIFY(unsaved);
    QTRY_VERIFY(unsaved->property("visible").toBool());
    capture("classic-close-protection");

    pressRenderedButton(findItem("protectionCancel"));
    QTRY_VERIFY(!unsaved->property("visible").toBool());
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QVERIFY(session->ready() && session->dirty() && undo->enabled);
    QCOMPARE(bytes(source), original);

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    closeEntry(entry);
    QVERIFY(entry->isEnabled());
    pressRenderedButton(entry); // Official File menu mouse path.
    QTRY_COMPARE(protectedAction.size(), 2);
    QTRY_VERIFY(unsaved->property("visible").toBool());
    pressRenderedButton(findItem("protectionSave"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(!session->dirty());
    QVERIFY(session->documentEpoch() != dirtyEpoch);
    QVERIFY(bytes(source) != original);

    // Reopen proves Save-before-Close persisted the edit and that closing did
    // not inject an Undo/Redo operation into the replacement document.
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->dirty());
    QTRY_VERIFY(!undo->enabled && !redo->enabled);
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll");
    session->requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    QVERIFY(selection.last()[0].toString().contains("Close flow 中文"));
    session->close(true);
    QTRY_VERIFY(!session->ready());

    // Read-only Writer documents remain closable without mutation or dirty
    // history, and the same official row returns to disabled afterwards.
    const auto readOnly = temporary.path() + "/Close readonly 中文.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("readonly mixed script.odt");
    QVERIFY(QFile::copy(fixture, readOnly));
    const auto readOnlyBytes = bytes(readOnly);
    QVERIFY(!readOnlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->readOnly());
    QVERIFY(!session->dirty());
    closeEntry(entry);
    QVERIFY(entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    closeEntry(entry);
    QVERIFY(!entry->isEnabled());
    capture("classic-close-returned-disabled");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
  }
  void classicPasteUnformattedWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source =
        temporary.path() + "/Paste unformatted UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto cleanup = qScopeGuard([&] {
      if (popup && popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (QTest::currentTestFailed())
        capture("classic-paste-unformatted-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      QCoreApplication::processEvents();
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *action = commands->get("edit.pasteUnformatted");
    QVERIFY(document && chrome && popup && action);

    const QString plain = QStringLiteral("Plain UI clipboard 中文");
    auto *rich = new QMimeData;
    rich->setText(plain);
    rich->setHtml("<p><b>Plain UI clipboard 中文</b></p>");
    QGuiApplication::clipboard()->setMimeData(rich);
    QTRY_VERIFY(action->enabled);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());

    const auto openPasteSpecial = [&](QQuickItem *&entry, bool toolbarPath) {
      if (toolbarPath) {
        auto *bar = findItem("classicStandardToolbar");
        auto *dropDown = findItem("classic-dropdown-.uno:Paste");
        QVERIFY(bar && dropDown && dropDown->isEnabled());
        revealStandardToolbarButton(dropDown, bar);
        pressRenderedButton(dropDown);
      } else if (auto *editMenu = findItem("classic-menu-1");
                 editMenu && editMenu->isVisible()) {
        pressRenderedButton(editMenu);
      } else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *editEntry = nullptr;
        QTRY_VERIFY((editEntry =
                         findItem("classic-menu-entry-.uno:EditMenu")) &&
                    editEntry->isVisible());
        pressRenderedButton(editEntry);
      }
      QTRY_VERIFY(popup->property("visible").toBool());
      if (!toolbarPath) {
        QQuickItem *submenu = nullptr;
        QTRY_VERIFY((submenu = findItem(
                         "classic-menu-entry-.uno:PasteSpecialMenu")) &&
                    submenu->isVisible());
        pressRenderedButton(submenu);
      }
      QTRY_VERIFY((entry = findItem(
                       "classic-menu-entry-edit.pasteUnformatted")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    openPasteSpecial(entry, true);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Paste Unformatted Text"));
    capture("classic-paste-unformatted-menu");
    pressRenderedButton(entry); // Original Edit menu mouse path.
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE(session->surroundingText(), plain);
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty() &&
                !session->dirtyStateUnknown());
    capture("classic-paste-unformatted-applied");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());
    openPasteSpecial(entry, false);
    auto *entries = findItem("classicMenuEntries");
    QVERIFY(entries);
    entries->setProperty("currentIndex", 0);
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTRY_COMPARE(entries->property("currentItem").value<QQuickItem *>(), entry);
    QTest::keyClick(window, Qt::Key_Return); // Same row keyboard path.
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE(session->surroundingText(), plain);
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());

    const auto readonly =
        temporary.path() + "/Paste unformatted UI readonly 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonly));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!action->enabled);
    configure(1, 2, true, true, "zh");
    window->resize(390, 760);
    openPasteSpecial(entry, false);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString::fromUtf8("粘贴为无格式文本"));
    checkLabels(window->contentItem());
    capture("classic-paste-unformatted-readonly-zh");
  }
  void classicToolbarSeparators() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    QTest::qWait(20);
    checkOfficialToolbarGroups();
    capture("classic-separators");
  }
  void classicToolbarOverflow() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto restore = qScopeGuard([&] {
      QTest::keyClick(window, Qt::Key_Escape);
      window->resize(1280, 800);
    });
    const auto checkOverflow = [&](const QString &toolbarName,
                                   const QString &buttonName) {
      auto *bar = findItem(toolbarName);
      auto *button = bar ? findItem(buttonName, bar->parentItem()) : nullptr;
      QVERIFY(bar && button);
      const auto menuVisible = [&]() {
        return button->property("overflowMenuOpen").toBool();
      };
      QTRY_VERIFY(button->isVisible());
      QTRY_VERIFY(button->mapToScene(
                               QPointF(button->width() / 2,
                                       button->height() / 2))
                           .x() < window->width());
      QVERIFY(bar->property("contentWidth").toReal() > bar->width());
      QVERIFY(!findItem(toolbarName == "classicStandardToolbar"
                            ? "classicStandardScrollbar"
                            : "classicFormatScrollbar"));

      QStringList expected;
      for (auto *loader : toolbarEntries(bar)) {
        const auto entry = toolbarEntry(loader);
        if (loader->property("clipped").toBool()) {
          auto *item = loader->property("item").value<QQuickItem *>();
          QVERIFY(item && !item->isVisible());
          if (!entry.value("separator").toBool())
            expected.append(entry.value("uno").toString());
        }
      }
      QVERIFY(!expected.isEmpty());
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), QString("More commands"));

      QSignalSpy clicked(button, SIGNAL(clicked()));
      pressRenderedButton(button);
      QTRY_COMPARE(clicked.size(), 1);
      QTRY_VERIFY(menuVisible());
      QCOMPARE(button->property("overflowMenuTitle").toString(),
               QString("More commands"));
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(popup);
      QVERIFY(popup->property("toolbarOverflowPresentation").toBool());
      QVERIFY2(popup->property("width").toReal() <= 280.0,
               "Toolbar overflow must use compact menu chrome");
      QVERIFY2(popup->property("height").toReal() < 300.0,
               "Toolbar overflow must size to its command rows");
      QVERIFY(popup->property("height").toReal() <= 288.0);
      auto *header = findItem("classicMenuHeader");
      auto *footer = findItem("classicMenuFooter");
      QVERIFY(header && footer);
      QVERIFY(!header->isVisible());
      QVERIFY(!footer->isVisible());
      QVERIFY2(popup->property("y").toReal()
                   >= button->mapToItem(window->contentItem(),
                                        QPointF(0, button->height()))
                          .y()
                       - 1.0,
               "Toolbar overflow must open below its toolbar anchor");
      QStringList actual;
      for (const auto &value :
           scriptVariant(button->property("overflowMenuItems")).toList()) {
        const auto entry = value.toMap();
        QVERIFY(!entry.value("separator").toBool());
        actual.append(entry.value("uno").toString());
      }
      QCOMPARE(actual, expected);
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(menuList);
      const auto contentHeight = menuList->property("contentHeight").toReal();
      if (contentHeight > menuList->height()) {
        // A wider official selector allocation moves more tail commands into
        // overflow. The compact popup must scroll without dropping them.
        QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtEnd"));
        const auto overflowItems =
            scriptVariant(button->property("overflowMenuItems")).toList();
        const auto lastEntry = overflowItems.constLast().toMap();
        const auto lastIdentity = !lastEntry.value("menuId").toString().isEmpty()
            ? lastEntry.value("menuId").toString()
            : !lastEntry.value("registryId").toString().isEmpty()
            ? lastEntry.value("registryId").toString()
            : lastEntry.value("uno").toString();
        const auto lastName = "classic-menu-entry-" + lastIdentity;
        QQuickItem *last = nullptr;
        QTRY_VERIFY((last = findItem(lastName, menuList)) &&
                    last->isVisible());
        const auto top = last->mapToItem(menuList, QPointF()).y();
        const auto bottom =
            last->mapToItem(menuList, QPointF(0, last->height())).y();
        QVERIFY(top >= -1.0 && bottom <= menuList->height() + 1.0);
        menuList->setProperty("contentY", 0.0);
      }
      if (buttonName == "classicFormatOverflow") {
        const QHash<QString, QString> contextualNames = {
            {"classic-menu-entry-writer.indentIncrease", "Increase Indent"},
            {"classic-menu-entry-writer.indentDecrease", "Decrease Indent"},
            {"classic-menu-entry-writer.paragraphSpacingIncrease",
             "Increase Paragraph Spacing"},
            {"classic-menu-entry-writer.paragraphSpacingDecrease",
             "Decrease Paragraph Spacing"},
        };
        for (auto it = contextualNames.cbegin();
             it != contextualNames.cend(); ++it) {
          auto *entry = findItem(it.key());
          QVERIFY(entry && entry->isVisible());
          auto *entryAccessible =
              QAccessible::queryAccessibleInterface(entry);
          QVERIFY(entryAccessible);
          QCOMPARE(entryAccessible->text(QAccessible::Name), it.value());
        }
      }
      capture(buttonName + "-menu");
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!menuVisible());
      QTRY_VERIFY(button->hasActiveFocus());

      QTest::keyClick(window, Qt::Key_Return);
      QTRY_VERIFY(menuVisible());
      QTest::keyClick(window, Qt::Key_Escape);
      QTRY_VERIFY(!menuVisible());
    };
    checkOverflow("classicStandardToolbar", "classicStandardOverflow");
    checkOverflow("classicFormatToolbar", "classicFormatOverflow");
  }
  void classicToolbarSeparatorEdges_data() {
    QTest::addColumn<QStringList>("input");
    QTest::addColumn<QStringList>("expected");
    QTest::newRow("empty") << QStringList{} << QStringList{};
    QTest::newRow("only-separators") << QStringList{"|", "|"}
                                     << QStringList{};
    QTest::newRow("hidden-only") << QStringList{"|", "!bold", "|"}
                                 << QStringList{};
    QTest::newRow("single-command") << QStringList{"bold"}
                                    << QStringList{"bold"};
    QTest::newRow("leading-trailing") << QStringList{"|", "bold", "|", "|"}
                                      << QStringList{"bold"};
    QTest::newRow("consecutive") << QStringList{"bold", "|", "|", "italic"}
                                 << QStringList{"bold", "|", "italic"};
    QTest::newRow("hidden-command-group")
        << QStringList{"|", "bold", "|", "!open", "|", "italic", "|"}
        << QStringList{"bold", "|", "italic"};
    QTest::newRow("hidden-separator") << QStringList{"bold", "!|", "italic"}
                                      << QStringList{"bold", "italic"};
    QTest::newRow("no-invented-boundary")
        << QStringList{"bold", "fixture", "italic"}
        << QStringList{"bold", "fixture", "italic"};
    QTest::newRow("disabled-command-preserved")
        << QStringList{"open", "|", "bold", "|", "fixture"}
        << QStringList{"open", "|", "bold", "|", "fixture"};
  }
  void classicToolbarSeparatorEdges() {
    QFETCH(QStringList, input);
    QFETCH(QStringList, expected);
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *bar = findItem("classicFormatToolbar");
    auto *standard = findItem("classicStandardToolbar");
    QVERIFY(bar && standard);
    const auto original = bar->property("modelData");
    const auto reference = scriptVariant(original).toList();
    const auto restore = qScopeGuard([&] {
      bar->setProperty("modelData", original);
    });
    QMap<QString, QVariantMap> definitions;
    for (const auto &value : reference) {
      const auto entry = value.toMap();
      if (entry.value("uno") == ".uno:Bold") definitions["bold"] = entry;
      if (entry.value("uno") == ".uno:Italic") definitions["italic"] = entry;
      if (entry.value("uno") == ".uno:StyleApply") definitions["fixture"] = entry;
      if (entry.value("separator").toBool()) definitions["|"] = entry;
    }
    for (const auto &value : scriptVariant(standard->property("modelData")).toList())
      if (value.toMap().value("uno") == ".uno:OpenFromWriter")
        definitions["open"] = value.toMap();
    QCOMPARE(definitions.size(), 5);
    QVariantList fixture;
    for (auto token : input) {
      const bool hidden = token.startsWith('!');
      if (hidden) token.remove(0, 1);
      auto entry = definitions.value(token);
      entry["visible"] = !hidden;
      fixture.append(entry);
    }
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QVERIFY(bar->setProperty("modelData", QVariant::fromValue(
        engine->toScriptValue(fixture))));
    QTRY_COMPARE(toolbarEntries(bar).size(), expected.size());
    QStringList actual;
    for (auto *loader : toolbarEntries(bar)) {
      QCOMPARE(loader->property("status").toInt(), 1);
      QVERIFY(loader->property("item").value<QQuickItem *>());
      const auto entry = toolbarEntry(loader);
      if (entry.value("separator").toBool()) actual.append("|");
      else {
        QString token;
        for (const auto &key : {QString("bold"), QString("italic"),
                               QString("fixture"), QString("open")})
          if (definitions[key].value("uno") == entry.value("uno")) token = key;
        QVERIFY(!token.isEmpty());
        actual.append(token);
      }
    }
    QCOMPARE(actual, expected);
    QCOMPARE(scriptVariant(bar->property("modelData")).toList(),
             fixture); // Normalization cannot rewrite its input.
    QCOMPARE(triggered.size(), 0);
    capture(QString("classic-separator-edge-%1").arg(QTest::currentDataTag()));
  }
  void classicTableDimensionCommit_data() {
    QTest::addColumn<QString>("field");
    QTest::addColumn<QString>("typed");
    QTest::addColumn<QString>("activation");
    QTest::addColumn<int>("wantedRows");
    QTest::addColumn<int>("wantedColumns");
    QTest::newRow("mouse-last-column") << "Columns" << "3" << "mouse" << 2 << 3;
    QTest::newRow("return-in-column") << "Columns" << "3" << "return" << 2 << 3;
    QTest::newRow("tab-space-last-row") << "Rows" << "3" << "space" << 3 << 2;
    QTest::newRow("over-budget-no-blur") << "Columns" << "17" << "overflow" << 0 << 0;
    QTest::newRow("empty-no-blur") << "Columns" << "" << "mouse" << 0 << 0;
    QTest::newRow("zero-no-blur") << "Columns" << "0" << "mouse" << 0 << 0;
  }
  void classicTableDimensionCommit() {
    QFETCH(QString,field);QFETCH(QString,typed);QFETCH(QString,activation);
    QFETCH(int,wantedRows);QFETCH(int,wantedColumns);
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto source=temporary.path()+"/dimension source "+QString::fromLatin1(QTest::currentDataTag())+".odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &p){QFile f(p);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};const auto original=bytes(source);
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);
    const auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("dimension-failure-"+QString::fromLatin1(QTest::currentDataTag()));QMetaObject::invokeMethod(dialog,"close");session->close(true);QCoreApplication::processEvents();});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved);
    QVERIFY(commands->trigger("writer.insertTable"));QTRY_VERIFY(dialog->property("visible").toBool());
    auto *accept=findItem("tableInsertionAccept");auto *control=findItem("tableInsertion"+field);QVERIFY(accept && control);
    const auto type=[&](QQuickItem *spin,const QString &text){auto *input=spin->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();QTRY_VERIFY(input->hasActiveFocus());QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Backspace);if(!text.isEmpty()){QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);}QTRY_COMPARE(input->property("text").toString(),text);};
    if(activation=="overflow"){type(findItem("tableInsertionRows"),"16");QTest::keyClick(window,Qt::Key_Tab);}
    type(control,typed); // Deliberately do not blur the final edited field.
    capture("classic-table-dimension-"+QString::fromLatin1(QTest::currentDataTag()));
    if(!wantedRows){QVERIFY(!accept->isEnabled());pressRenderedButton(accept);QTest::keyClick(window,Qt::Key_Return);QVERIFY(dialog->property("visible").toBool());QVERIFY(!session->dirty());QCOMPARE(results.size(),0);QCOMPARE(bytes(source),original);return;}
    if(activation=="return")QTest::keyClick(window,Qt::Key_Return);
    else if(activation=="space"){for(int i=0;i<12 && !accept->hasActiveFocus();++i)QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(accept->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else pressRenderedButton(accept);
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(),10000);QTRY_VERIFY(document->hasActiveFocus());
    const auto output=temporary.path()+"/dimension result "+QString::fromLatin1(QTest::currentDataTag())+".odt";session->save(QUrl::fromLocalFile(output));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.first()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--dimensions",QString::number(wantedRows),QString::number(wantedColumns),fixture,output});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(output,evidence+"/"+QFileInfo(output).fileName()));QFile result(evidence+"/dimension-"+QString::fromLatin1(QTest::currentDataTag())+".json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());}
  }
  void classicTableQuickGridWorkflow() {
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=temporary.path()+"/quick grid source.odt";QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};const auto original=bytes(source);
    auto *popup=window->findChild<QObject *>("classicTableQuickPopup");
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");
    auto *document=findItem("documentView");
    QVERIFY(popup && dialog && document);
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("classic-table-quick-grid-failure",true);
      QMetaObject::invokeMethod(popup,"close");QMetaObject::invokeMethod(dialog,"close");
      session->close(true);QCoreApplication::processEvents();
    });
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->textContextValid());
    auto *primary=findItem("tool-writer.insertTable");
    auto *dropDown=findItem("classic-dropdown-.uno:InsertTable");
    QVERIFY(primary && dropDown && primary->isEnabled() && dropDown->isEnabled());

    // The primary action remains the complete dialog; only the separate arrow
    // owns Writer's 10x15 quick-grid controller.
    pressRenderedButton(primary);QTRY_VERIFY(dialog->property("visible").toBool());
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    auto *grid=findItem("classicTableQuickGrid");QVERIFY(grid);QTRY_VERIFY(grid->hasActiveFocus());
    auto *accessible=QAccessible::queryAccessibleInterface(grid);QVERIFY(accessible);
    QCOMPARE(accessible->role(),QAccessible::Table);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Choose table size"));
    QCOMPARE(popup->property("selectedColumns").toInt(),0);
    QCOMPARE(popup->property("selectedRows").toInt(),0);
    QTest::keyClick(window,Qt::Key_Right);QTest::keyClick(window,Qt::Key_Right);QTest::keyClick(window,Qt::Key_Down);
    QTRY_COMPARE(popup->property("selectedColumns").toInt(),2);
    QTRY_COMPARE(popup->property("selectedRows").toInt(),2);
    QTRY_COMPARE(accessible->text(QAccessible::Name),QString::fromUtf8("Insert 2 × 2 table"));
    capture("classic-table-quick-grid-keyboard",true);
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),QString::fromUtf8("插入 2 × 2 表格"));
    capture("classic-table-quick-grid-keyboard-zh",true);
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(accessible->text(QAccessible::Name),QString::fromUtf8("Insert 2 × 2 table"));
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(dropDown->hasActiveFocus());QVERIFY(!session->dirty());

    // The official More Options row must still route to the existing complete
    // dialog rather than inventing a second parameter workflow.
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    auto *more=findItem("classicTableQuickMoreOptions");QVERIFY(more && more->isEnabled());
    auto *moreAccessible=QAccessible::queryAccessibleInterface(more);QVERIFY(moreAccessible);
    QCOMPARE(moreAccessible->text(QAccessible::Name),QString("More table options"));
    pressRenderedButton(more);QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(dialog->property("visible").toBool());QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());

    // A document replacement invalidates the captured epoch and closes the
    // popup before a late click can mutate the replacement document.
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    const auto staleEpoch=session->documentEpoch();session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch()!=staleEpoch,20000);
    QTRY_VERIFY(!popup->property("visible").toBool());QVERIFY(!session->dirty());
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->tableInsertionAvailable() && session->textContextValid());

    // Use the rendered grid, not an internal API, for the real 3x2 insertion.
    pressRenderedButton(dropDown);QTRY_VERIFY(popup->property("visible").toBool());
    auto *cell=findItem("classicTableQuickCell-3-2");QVERIFY(cell);
    const auto center=cell->mapToScene(QPointF(cell->width()/2,cell->height()/2)).toPoint();
    QTest::mouseMove(window,center);
    QTRY_COMPARE(popup->property("selectedColumns").toInt(),3);
    QTRY_COMPARE(popup->property("selectedRows").toInt(),2);
    capture("classic-table-quick-grid-mouse",true);
    const auto from=results.size();QTest::mouseClick(window,Qt::LeftButton,{},center);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable",from),10000);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    const auto output=temporary.path()+"/quick grid 3x2.odt";
    session->save(QUrl::fromLocalFile(output));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);
    QVERIFY(saved.first()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--dimensions","2","3",fixture,output});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());

    const auto readonly=temporary.path()+"/quick grid readonly.odt";
    QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),readonly));const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY(session->readOnly() && !dropDown->isEnabled());
    pressRenderedButton(dropDown);QVERIFY(!popup->property("visible").toBool());
    QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-table-quick-grid-readonly");
  }
  void classicTableInsertionWorkflow() {
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=temporary.path()+"/Table UI source 中文.odt";QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};const auto original=bytes(source);
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==name)return true;return false;};
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);
    const auto hasTableGrid=[&] {
      window->update();const auto frame=window->grabWindow();if(frame.isNull())return false;
      const auto r=document->mapRectToScene(document->boundingRect());const auto dpr=window->devicePixelRatio();
      const auto crop=QRect(qRound(r.x()*dpr),qRound(r.y()*dpr),qRound(r.width()*dpr),qRound(r.height()*dpr)).intersected(frame.rect());
      const int minimum=qRound(crop.width()*.45);int bands=0;bool previous=false;
      for(int y=crop.top();y<=crop.bottom();++y){int covered=0;for(int x=crop.left();x<=crop.right();++x){auto c=frame.pixelColor(x,y);covered+=c.red()<128 && c.green()<128 && c.blue()<128;}const bool line=covered>minimum;if(line && !previous)++bands;previous=line;}
      return bands>=3;
    };
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);
    const auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("table-insertion-failure");QMetaObject::invokeMethod(dialog,"close");session->close(true);QCoreApplication::processEvents();});
    auto *action=commands->get("writer.insertTable");QVERIFY(action && action->enabled);auto *tool=findItem("tool-writer.insertTable");QVERIFY(tool && tool->isEnabled());
    const auto setDimension=[&](QQuickItem *control,const char *number){
      auto *input=control->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();QTRY_VERIFY(input->hasActiveFocus());
      QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QGuiApplication::clipboard()->setText(QString::fromLatin1(number));QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Tab);
    };
    document->forceActiveFocus();pressRenderedButton(tool);QTRY_VERIFY(dialog->property("visible").toBool());
    auto *columns=findItem("tableInsertionColumns"),*rows=findItem("tableInsertionRows"),*accept=findItem("tableInsertionAccept"),*cancel=findItem("tableInsertionCancel");QVERIFY(columns && rows && accept && cancel);
    auto *a11y=QAccessible::queryAccessibleInterface(columns);QVERIFY(a11y);QCOMPARE(a11y->text(QAccessible::Name),QString("Columns"));
    QCOMPARE(columns->property("value").toInt(),2);QCOMPARE(rows->property("value").toInt(),2);capture("classic-table-dialog");
    const auto before=results.size();setDimension(columns,"32");setDimension(rows,"32");QTRY_COMPARE(columns->property("value").toInt(),32);QTRY_COMPARE(rows->property("value").toInt(),32);
    QVERIFY(!accept->isEnabled());pressRenderedButton(accept);QVERIFY(dialog->property("visible").toBool() && !session->dirty());QCOMPARE(results.size(),before);QCOMPARE(bytes(source),original);capture("classic-table-limit");
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());
    // Original official Table menu shares the same local parameter workflow.
    const auto menus=scriptVariant(findItem("classicChrome")->property("menus")).toList();int index=-1;for(int i=0;i<menus.size();++i)if(menus[i].toMap()["uno"]==QString(".uno:TableMenu"))index=i;QVERIFY(index>=0);
    auto *menu=findItem(QString("classic-menu-%1").arg(index));QVERIFY(menu);pressRenderedButton(menu);QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.insertTable")) && entry->isVisible() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible);
    QCOMPARE(entry->property("displayLabel").toString(), action->label);
    QCOMPARE(entryAccessible->text(QAccessible::Name), action->label);
    capture("classic-table-official-menu");pressRenderedButton(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Insert Table");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(dialog->property("visible").toBool());
    const auto oldEpoch=session->documentEpoch();session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch()!=oldEpoch && session->tableInsertionAvailable(),20000);
    QTRY_VERIFY(!dialog->property("visible").toBool());QVERIFY(!session->dirty());
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(tool);QTRY_VERIFY(dialog->property("visible").toBool());QCOMPARE(columns->property("value").toInt(),2);QCOMPARE(rows->property("value").toInt(),2);
    auto *input=columns->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();
    for(int i=0;i<12 && !accept->hasActiveFocus();++i)QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(accept->hasActiveFocus());
    const auto from=results.size();QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable",from),10000);QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_VERIFY(document->hasActiveFocus());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);QTRY_VERIFY_WITH_TIMEOUT(hasTableGrid(),10000);capture("classic-table-inserted");
    const auto inserted=temporary.path()+"/table UI inserted.odt",undo=temporary.path()+"/table UI undo.odt",redo=temporary.path()+"/table UI redo.odt",filled=temporary.path()+"/table UI filled.odt",reopened=temporary.path()+"/table UI reopened.odt";
    auto n=saved.size();session->save(QUrl::fromLocalFile(inserted));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY_WITH_TIMEOUT(!hasTableGrid(),10000);n=saved.size();session->save(QUrl::fromLocalFile(undo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY_WITH_TIMEOUT(hasTableGrid(),10000);n=saved.size();session->save(QUrl::fromLocalFile(redo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    document->forceActiveFocus();QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    // Actual document Tab must reach B1, not leave the canvas for Qt chrome.
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(document->hasActiveFocus());QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    n=saved.size();session->save(QUrl::fromLocalFile(filled));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(!session->textContextValid());QVERIFY(document->hasActiveFocus());
    // The pinned Core loses paragraph focus events after table Undo/Redo.
    // Reject stale surrounding-text edits, rather than expose B1 as A1.
    QVERIFY(!document->inputMethodQuery(Qt::ImSurroundingText).isValid());
    const auto dirtyBeforeRejection=session->dirty(),unknownBeforeRejection=session->dirtyStateUnknown();const auto reasonBeforeRejection=session->dirtyStateReason();const auto resultsBeforeRejection=results.size();
    QInputMethodEvent staleReplacement;staleReplacement.setCommitString("BAD",-1,1);QCoreApplication::sendEvent(document,&staleReplacement);QVERIFY(!staleReplacement.isAccepted());
    QVERIFY(!session->insertTable(2,2,session->documentEpoch()));QVERIFY(session->error().contains("Native text context is unavailable"));QCOMPARE(session->dirty(),dirtyBeforeRejection);QCOMPARE(session->dirtyStateUnknown(),unknownBeforeRejection);QCOMPARE(session->dirtyStateReason(),reasonBeforeRejection);QCOMPARE(results.size(),resultsBeforeRejection);capture("classic-table-context-unavailable");
    // A real selection change makes Core refresh its paragraph. This is an
    // explicit user action, not an automatic workaround for the parked gap.
    QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));QTRY_VERIFY(session->textSelectionValid());
    QCOMPARE(document->inputMethodQuery(Qt::ImCurrentSelection).toString(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(session->textContextValid() && session->cursorPosition()==session->anchorPosition());
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(!session->textContextValid());
    QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(session->textContextValid() && session->cursorPosition()==session->anchorPosition());
    n=saved.size();session->save(QUrl::fromLocalFile(filled));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-cell-input");
    session->close();QTRY_VERIFY(!session->ready());session->open(QUrl::fromLocalFile(filled));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-reopened");
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),fixture,inserted,undo,redo,filled,reopened});QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,inserted,undo,redo,filled,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));QFile result(evidence+"/ui-odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());}
    struct Matrix { int skin,density,width;bool dark,contrast;const char *language; };
    int matrixIndex=0;
    for(const auto row:QList<Matrix>{{0,0,1440,false,false,"en"},{0,1,1280,true,false,"zh"},{0,2,390,false,true,"zh"},{1,0,800,true,false,"en"},{1,1,1440,false,false,"en"},{1,2,390,false,false,"zh"}}) {
      configure(row.skin,row.density,row.dark,row.contrast,row.language,0);window->resize(row.width,900);
      QTRY_VERIFY(action->enabled);QVERIFY(commands->trigger("writer.insertTable"));QTRY_VERIFY(dialog->property("visible").toBool());
      QTRY_VERIFY(accept->isEnabled());QVERIFY(theme->property("targetHeight").isValid() && theme->property("targetHeight").toInt()>=30);QTRY_VERIFY(columns->height()>=theme->property("targetHeight").toInt());QTRY_VERIFY(rows->height()>=theme->property("targetHeight").toInt());
      const auto outlineVisible=[&](QQuickItem *control) {
        auto *input=control->property("contentItem").value<QQuickItem *>();if(!input)return false;
        // TextInput's paint boundingRect describes its glyphs. Basic's focus
        // rectangle covers the full public item width/height instead.
        const auto frame=window->grabWindow();const auto dpr=window->devicePixelRatio();const auto r=input->mapRectToScene(QRectF(0,0,input->width(),input->height()));
        const auto color=theme->property("accent").value<QColor>();int pixels=0;
        for(int y=qRound(r.top()*dpr);y<qRound(r.bottom()*dpr);++y)for(int x=qRound(r.left()*dpr);x<qRound((r.left()+2)*dpr);++x)if(frame.rect().contains(x,y) && frame.pixelColor(x,y)==color)++pixels;
        return pixels>=r.height()*dpr*.5;
      };
      for(auto *control:{rows,columns}) {
        QTRY_COMPARE(QQmlProperty::read(control,"palette.highlight").value<QColor>(),theme->property("accent").value<QColor>());
        QTRY_COMPARE(QQmlProperty::read(control,"palette.base").value<QColor>(),theme->property("surface").value<QColor>());
        auto *input=control->property("contentItem").value<QQuickItem *>();QVERIFY(input);input->forceActiveFocus();QTRY_VERIFY(input->hasActiveFocus());QTRY_VERIFY(outlineVisible(control));
      }
      if(row.contrast)QVERIFY(ratio(theme->property("accent").value<QColor>(),theme->property("surface").value<QColor>())>=3.0);
      for(auto *control:{columns,rows,accept,cancel}) {const auto area=control->mapRectToScene(control->boundingRect());QVERIFY(area.left()>=0 && area.top()>=0 && area.right()<=window->width() && area.bottom()<=window->height());}
      checkLabels(window->contentItem());capture(QString("classic-table-dialog-matrix-%1").arg(matrixIndex++));
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());
    }
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    const auto ro=temporary.path()+"/readonly Table UI.odt";QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),ro));const auto roBytes=bytes(ro);session->open(QUrl::fromLocalFile(ro));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !action->enabled && !tool->isEnabled());emit session->commandState(".uno:InsertTable","enabled");QVERIFY(!action->enabled && !commands->trigger("writer.insertTable"));QVERIFY(!session->dirty());QCOMPARE(bytes(ro),roBytes);capture("classic-table-readonly");
  }
  void classicTableCaptionWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/caption UI source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::tableCaptionFinished);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto *dialog = window->findChild<QObject *>("tableCaptionDialog");
    auto *document = findItem("documentView");
    QVERIFY(dialog && document);
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("table-caption-ui-failure");
      QMetaObject::invokeMethod(dialog, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText() ==
                    QStringLiteral("Beta 字体测试。") &&
                session->cursorPosition() == session->surroundingText().size() &&
                session->tableInsertionAvailable());
    auto from = results.size();
    QVERIFY(session->insertTable(2, 2, session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertTable", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCaptionAvailable(), 10000);
    auto *action = commands->get("writer.insertTableCaption");
    QVERIFY(action && action->enabled &&
            action->uno == ".uno:InsertCaptionDialog");
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto baseline = temporary.path() + "/caption UI baseline.odt";
    QVERIFY(QFile::copy(source, baseline));

    const auto openInsert = [&] {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
    };
    openInsert();
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    QQuickItem *entry = nullptr;
    int captionIndex = -1;
    for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
      list->setProperty("currentIndex", i);
      QCoreApplication::processEvents();
      auto *candidate = list->property("currentItem").value<QQuickItem *>();
      if (candidate && candidate->objectName() ==
                           "classic-menu-entry-writer.insertTableCaption") {
        entry = candidate;
        captionIndex = i;
      }
    }
    QVERIFY(captionIndex >= 0);
    QTRY_VERIFY(entry && entry->isVisible() && entry->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, captionIndex),
                                      Q_ARG(int, 0)));
    QCoreApplication::processEvents();
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible());
    capture("classic-table-caption-official-menu");
    // ListView reuses delegates. Window capture can process a pending layout
    // and recycle the pointer found above, so resolve the rendered entry again
    // before using its geometry for the real mouse activation.
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible());
    const auto visibleEntry =
        entry->mapRectToItem(list, entry->boundingRect())
            .intersected(list->boundingRect());
    QVERIFY2(visibleEntry.width() > 0 &&
                 visibleEntry.height() >= entry->height() - 1.0,
             qPrintable(QStringLiteral(
                            "caption entry rect=%1,%2 %3x%4; visible=%5,%6 "
                            "%7x%8; list=%9x%10 contentY=%11")
                            .arg(entry->mapRectToItem(list,
                                                      entry->boundingRect())
                                     .x())
                            .arg(entry->mapRectToItem(list,
                                                      entry->boundingRect())
                                     .y())
                            .arg(entry->width())
                            .arg(entry->height())
                            .arg(visibleEntry.x())
                            .arg(visibleEntry.y())
                            .arg(visibleEntry.width())
                            .arg(visibleEntry.height())
                            .arg(list->width())
                            .arg(list->height())
                            .arg(list->property("contentY").toReal())));
    QSignalSpy entryClicks(entry, SIGNAL(clicked()));
    QTest::mouseClick(window, Qt::LeftButton, {},
                      list->mapToScene(visibleEntry.center()).toPoint());
    QTRY_COMPARE(entryClicks.size(), 1); // Real mouse activation.
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *text = findItem("tableCaptionText");
    auto *accept = findItem("tableCaptionAccept");
    auto *cancel = findItem("tableCaptionCancel");
    QVERIFY(text && accept && cancel);
    QTRY_VERIFY(text->hasActiveFocus());
    QVERIFY(!accept->isEnabled());
    auto *textA11y = QAccessible::queryAccessibleInterface(text);
    auto *acceptA11y = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(textA11y && acceptA11y);
    QCOMPARE(textA11y->text(QAccessible::Name),
             QString("Table caption text"));
    QVERIFY(textA11y->text(QAccessible::Description).contains("above"));
    QCOMPARE(acceptA11y->text(QAccessible::Name),
             QString("Insert table caption"));
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    // Runtime translation updates the already-instantiated dialog and its
    // accessibility strings without changing the Writer document language.
    configure(0, 1, false, false, "zh");
    QVERIFY(commands->trigger("writer.insertTableCaption"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(dialog->property("title").toString(), QString("题注"));
    QTRY_COMPARE(textA11y->text(QAccessible::Name), QString("表格题注文本"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    configure(0, 1, false, false, "en");
    QTRY_VERIFY(action->enabled);

    // Keyboard traversal of the same original Insert menu must reach the
    // typed entry, then Return in the field must submit the real workflow.
    openInsert();
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 0);
    list->forceActiveFocus();
    bool reached = false;
    for (int i = 0; i < list->property("count").toInt(); ++i) {
      auto *current = list->property("currentItem").value<QQuickItem *>();
      if (current && current->objectName() ==
                         "classic-menu-entry-writer.insertTableCaption") {
        reached = true;
        break;
      }
      QTest::keyClick(window, Qt::Key_Down);
    }
    QVERIFY(reached);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                text->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Example caption 中文");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(text->property("text").toString(),
                 QString("Example caption 中文"));
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-table-caption-dialog");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    capture("classic-table-caption-applied");
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    const auto readonly = temporary.path() + "/caption UI readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", baseline, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    openInsert();
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible());
    QVERIFY(!entry->isEnabled() && !action->enabled);
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, captionIndex),
                                      Q_ARG(int, 0)));
    QCoreApplication::processEvents();
    pressRenderedButton(entry);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-table-caption-readonly");
  }
  void classicImageCaptionWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/image caption UI source.odt";
    const auto png = temporary.path() + "/image caption UI.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(240, 120, QImage::Format_ARGB32);
    image.fill(QColor(26, 115, 232));
    QVERIFY(image.save(png, "PNG"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::imageCaptionFinished);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName") == name)
          return true;
      return false;
    };
    auto *dialog = window->findChild<QObject *>("tableCaptionDialog");
    auto *document = findItem("documentView");
    QVERIFY(dialog && document);
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("image-caption-ui-failure");
      QMetaObject::invokeMethod(dialog, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 1, false, false, "en");
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText() ==
                    QStringLiteral("Beta 字体测试。") &&
                session->cursorPosition() == 10 &&
                session->imageInsertionAvailable());
    const auto from = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->imageCaptionAvailable(), 15000);
    auto *action = commands->get("writer.insertTableCaption");
    QVERIFY(action && action->enabled);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
      pressRenderedButton(top);
    else {
      pressRenderedButton(findItem("classicCollapsedMenu"));
      QQuickItem *insert = nullptr;
      QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                  insert->isVisible());
      pressRenderedButton(insert);
    }
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertTableCaption")) &&
                entry->isVisible() && entry->isEnabled());
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtEnd"));
    QCoreApplication::processEvents();
    entry = findItem("classic-menu-entry-writer.insertTableCaption");
    const auto visibleEntry =
        entry->mapRectToItem(list, entry->boundingRect())
            .intersected(list->boundingRect());
    QTest::mouseClick(window, Qt::LeftButton, {},
                      list->mapToScene(visibleEntry.center()).toPoint());
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(dialog->property("target").toString(), QString("image"));
    auto *text = findItem("tableCaptionText");
    auto *accept = findItem("tableCaptionAccept");
    QVERIFY(text && accept);
    QTRY_VERIFY(text->hasActiveFocus());
    auto *textA11y = QAccessible::queryAccessibleInterface(text);
    auto *acceptA11y = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(textA11y && acceptA11y);
    QCOMPARE(textA11y->text(QAccessible::Name),
             QString("Image caption text"));
    QVERIFY(textA11y->text(QAccessible::Description).contains("below"));
    QCOMPARE(acceptA11y->text(QAccessible::Name),
             QString("Insert image caption"));
    // Runtime translation must update the open dialog and its accessible
    // strings without changing the selected Writer object or document state.
    configure(0, 1, false, false, "zh");
    QTRY_COMPARE(textA11y->text(QAccessible::Name), QString("图片题注文本"));
    QTRY_COMPARE(acceptA11y->text(QAccessible::Name),
                 QString("插入图片题注"));
    configure(0, 1, false, false, "en");
    QTRY_COMPARE(textA11y->text(QAccessible::Name),
                 QString("Image caption text"));
    QTRY_VERIFY(text->hasActiveFocus());
    QGuiApplication::clipboard()->setText("UI image caption 中文");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-image-caption-dialog");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    capture("classic-image-caption-applied");

  }
  void classicTableStructureWorkflow_data() {
    QTest::addColumn<QString>("mode");QTest::addColumn<QString>("id");QTest::addColumn<int>("activation");
    QTest::newRow("rows-before") << QString("rows-before") << QString("writer.tableRowsBefore") << 0;
    QTest::newRow("rows-after") << QString("rows-after") << QString("writer.tableRowsAfter") << 1;
    QTest::newRow("columns-before") << QString("columns-before") << QString("writer.tableColumnsBefore") << 2;
    QTest::newRow("columns-after") << QString("columns-after") << QString("writer.tableColumnsAfter") << 3;
  }
  void classicTableStructureWorkflow() {
    QFETCH(QString,mode);QFETCH(QString,id);QFETCH(int,activation);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI structure "+mode,source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("table-structure-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get(id);QVERIFY(action && action->arguments.isEmpty() && !action->checkable);
    QTRY_VERIFY(action->stateObserved);QVERIFY(!action->enabled && !commands->trigger(id));QVERIFY(!session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    auto n=results.size();pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTest::keyClick(window,Qt::Key_Home);QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(action->enabled);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QTRY_VERIFY(action->enabled);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
      QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableInsertMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    openMenu();QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible() && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled);
    // The native row/column parameter dialogs remain disabled fixtures.
    QVERIFY(!findItem("classic-menu-entry-.uno:InsertRowDialog")->isEnabled());
    QVERIFY(!findItem("classic-menu-entry-.uno:InsertColumnDialog")->isEnabled());
    checkLabels(window->contentItem());capture("classic-table-structure-menu-"+mode);
    n=results.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Down);QCOMPARE(list->property("currentIndex").toInt(),1);
      QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    } else if(activation==2) {
      entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    } else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() && menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!menu->property("visible").toBool());
      QTRY_VERIFY(findItem("classic-menu-6")->hasActiveFocus());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-"+id) && findItem("palette-"+id)->isVisible() && findItem("palette-"+id)->isEnabled());
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,n),10000);QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-structure-applied-"+mode);
    n=saved.size();session->save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready());QVERIFY(!action->enabled);
    session->open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--structure",mode,fixture,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/ui-structure-"+mode+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    const auto readonly=QFileInfo(fixture).dir().filePath("readonly mixed script.odt");const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    // Old enabled state cannot override readonly or expose a queued mutation.
    QMetaObject::invokeMethod(session.get(),"commandState",Qt::DirectConnection,Q_ARG(QString,action->uno),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(id));
    configure(1,2,true,true,"zh");window->resize(390,760);openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible());
    QVERIFY(!entry->isEnabled());checkLabels(window->contentItem());n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-table-structure-readonly-"+mode);
  }
  void classicSplitTableCellWorkflow() {
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI split cell",source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),
        split(session.get(),&lm::DocumentSession::splitTableCellFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("classic-split-cell-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get("writer.tableSplitCell");QVERIFY(action && action->uno==".uno:SplitCell" && action->arguments.isEmpty() && !action->checkable);
    QVERIFY(!action->enabled && !commands->trigger(action->id) && !session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *tableDialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(tableDialog);QTRY_VERIFY(tableDialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->splitTableCellAvailable(),10000);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        QQuickItem *collapsed=nullptr;
        QTRY_VERIFY((collapsed=findItem("classicCollapsedMenu")) && collapsed->isVisible());pressRenderedButton(collapsed);
        QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
    };
    openMenu();QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSplitCell")) && entry->isVisible() && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    pressRenderedButton(entry);
    auto *dialog=window->findChild<QObject *>("splitTableCellDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    auto *amount=findItem("splitTableCellAmount"),*horizontal=findItem("splitTableCellHorizontal"),
        *vertical=findItem("splitTableCellVertical"),*proportional=findItem("splitTableCellProportional"),
        *accept=findItem("splitTableCellAccept"),*cancel=findItem("splitTableCellCancel");
    QVERIFY(amount && horizontal && vertical && proportional && accept && cancel);
    QCOMPARE(amount->property("from").toInt(),2);QCOMPARE(amount->property("to").toInt(),20);QCOMPARE(amount->property("value").toInt(),2);
    auto *amountInput=amount->property("contentItem").value<QQuickItem *>();QVERIFY(amountInput);QTRY_VERIFY(amountInput->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(amount);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Number of cells"));
    for(auto *control:{horizontal,vertical,proportional}){accessible=QAccessible::queryAccessibleInterface(control);QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());}
    QVERIFY(horizontal->property("checked").toBool() && proportional->isEnabled());
    pressRenderedButton(vertical);QVERIFY(vertical->property("checked").toBool() && !proportional->isEnabled() && !proportional->property("checked").toBool());
    pressRenderedButton(horizontal);QVERIFY(horizontal->property("checked").toBool() && proportional->isEnabled());pressRenderedButton(proportional);QVERIFY(proportional->property("checked").toBool());
    checkLabels(window->contentItem());capture("classic-split-cell-dialog");
    amountInput->forceActiveFocus();QTRY_VERIFY(amountInput->hasActiveFocus());n=split.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(split.size(),n+1,10000);QVERIFY(split.last()[5].toBool() && split.last()[6].toString().isEmpty());
    QCOMPARE(split.last()[2].toInt(),2);QVERIFY(split.last()[3].toBool() && split.last()[4].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-split-cell-applied");QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QMetaObject::invokeMethod(session.get(),"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(action->id));
    configure(1,2,true,true,"zh");window->resize(390,760);
    QTest::qWait(20);
    openMenu();
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSplitCell")) && entry->isVisible());QVERIFY(!entry->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible && accessible->state().disabled);checkLabels(window->contentItem());
    capture("classic-split-cell-readonly");QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void classicTableBordersWorkflow() {
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI table borders",source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),
        borders(session.get(),&lm::DocumentSession::tableBorderFinished),
        backgrounds(session.get(),&lm::DocumentSession::tableCellBackgroundFinished),
        alignments(session.get(),&lm::DocumentSession::tableCellVerticalAlignmentFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("classic-table-borders-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get("writer.tableProperties");
    QVERIFY(action && action->uno==".uno:TableDialog" && action->arguments.isEmpty() && !action->checkable);
    QVERIFY(!action->enabled && !commands->trigger(action->id) && !session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *insertDialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(insertDialog);QTRY_VERIFY(insertDialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Border cell 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("Border cell 中文"));
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableBorderAvailable(),10000);
    const auto openTableMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        QQuickItem *collapsed=nullptr;QTRY_VERIFY((collapsed=findItem("classicCollapsedMenu")) && collapsed->isVisible());pressRenderedButton(collapsed);
        QQuickItem *table=nullptr;QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
    };
    openTableMenu();QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible() && entry->isEnabled());
    // Table Properties is the final official Table-menu entry. Bring the real
    // ListView delegate into its clipped viewport before pointer activation.
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);menuList->forceActiveFocus();
    QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.tableProperties"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    const auto menuContentHeight =
        menuList->property("contentHeight").toDouble();
    QVERIFY(menuContentHeight > 0.0);
    // The final official entry must be reachable whether this menu needs to
    // scroll at the current density or fits completely in a tall viewport.
    // Requiring overflow made a valid, fully visible 1440x900 menu fail.
    if (menuContentHeight > menuList->height())
      QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    QTRY_VERIFY(entry->mapToScene(QPointF()).y()>=menuList->mapToScene(QPointF()).y());
    QTRY_VERIFY(entry->mapToScene(QPointF(0,entry->height())).y()<=menuList->mapToScene(QPointF(0,menuList->height())).y());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    capture("classic-table-properties-menu");pressRenderedButton(entry);
    auto *dialog=window->findChild<QObject *>("tablePropertiesDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QStringList presets{"none","left","right","left-right","top","bottom","top-bottom","outer"};
    for(const auto &preset:presets) {
      auto *button=findItem("tableBorderPreset-"+preset);QVERIFY(button && button->isVisible() && button->isEnabled());
      accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    }
    auto *none=findItem("tableBorderPreset-none");QTRY_VERIFY(none->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(none);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("None border arrangement"));
    checkLabels(window->contentItem());capture("classic-table-properties-dialog");
    n=borders.size();pressRenderedButton(none);QTRY_COMPARE_WITH_TIMEOUT(borders.size(),n+1,10000);
    QVERIFY(borders.last()[3].toBool() && borders.last()[4].toString().isEmpty());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);
    capture("classic-table-border-none");
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableBorderAvailable(),10000);openTableMenu();
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible() && entry->isEnabled());
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);menuList->forceActiveFocus();
    QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.tableProperties"));
    entry=menuList->property("currentItem").value<QQuickItem *>();
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool());auto *outer=findItem("tableBorderPreset-outer");QVERIFY(outer && outer->isEnabled());
    outer->forceActiveFocus();QTRY_VERIFY(outer->hasActiveFocus());n=borders.size();QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(borders.size(),n+1,10000);QVERIFY(borders.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());capture("classic-table-border-outer-keyboard");
    // Pinned LOK mutates the official Top/Center/Bottom commands reliably but
    // exposes no restorable checked state. Exercise the bounded action-only UI
    // without presenting any of the three buttons as the current value.
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellVerticalAlignmentAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);QTRY_VERIFY(dialog->property("visible").toBool());
    auto *alignTop=findItem("tableCellVerticalAlignment-top"),
        *alignCenter=findItem("tableCellVerticalAlignment-center"),
        *alignBottom=findItem("tableCellVerticalAlignment-bottom");
    for(auto *button:{alignTop,alignCenter,alignBottom}) {
      QVERIFY(button && button->isVisible() && button->isEnabled());
      accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
      QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
      QVERIFY(!accessible->text(QAccessible::Description).isEmpty());
      QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    }
    checkLabels(window->contentItem());capture("classic-table-cell-vertical-alignment");
    n=alignments.size();pressRenderedButton(alignCenter);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),n+1,10000);
    QCOMPARE(alignments.last()[2].toString(),QString("center"));
    QVERIFY(alignments.last()[3].toBool() && alignments.last()[4].toString().isEmpty());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-cell-vertical-center");
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellVerticalAlignmentAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(dialog->property("visible").toBool());
    alignBottom=findItem("tableCellVerticalAlignment-bottom");QVERIFY(alignBottom && alignBottom->isEnabled());
    alignBottom->forceActiveFocus();QTRY_VERIFY(alignBottom->hasActiveFocus());
    n=alignments.size();QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(),n+1,10000);
    QCOMPARE(alignments.last()[2].toString(),QString("bottom"));QVERIFY(alignments.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    capture("classic-table-cell-vertical-bottom-keyboard");
    // The existing Classic Table Properties entry also exposes the bounded
    // official cell-background slice. It is action-only because pinned LOK
    // cannot reliably restore the selected color after Redo or reopen.
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellBackgroundAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible() && entry->isEnabled());
    pressRenderedButton(entry);QTRY_VERIFY(dialog->property("visible").toBool());
    auto *noFill=findItem("tableCellBackgroundNone"),*picker=findItem("tableCellBackgroundPicker");
    QVERIFY(noFill && picker && noFill->isVisible() && picker->isVisible() && noFill->isEnabled() && picker->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(noFill);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("No Fill cell background"));
    accessible=QAccessible::queryAccessibleInterface(picker);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Choose cell background color"));
    pressRenderedButton(picker);auto *backgroundPopup=window->findChild<QObject *>("tableCellBackgroundPopup");
    QVERIFY(backgroundPopup);QTRY_VERIFY(backgroundPopup->property("visible").toBool());
    auto *black=findItem("tableCellBackgroundSwatch-0");QVERIFY(black);QTRY_VERIFY(black->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(black);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Black #000000"));
    QTest::keyClick(window,Qt::Key_Right);QTest::keyClick(window,Qt::Key_Down);
    auto *gold=findItem("tableCellBackgroundSwatch-13");QVERIFY(gold);QTRY_VERIFY(gold->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(gold);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Gold #ffbf00"));
    checkLabels(window->contentItem());capture("classic-table-cell-background-palette");
    n=backgrounds.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),n+1,10000);
    QCOMPARE(backgrounds.last()[2].toString(),QString("#ffbf00"));QVERIFY(backgrounds.last()[3].toBool() && backgrounds.last()[4].toString().isEmpty());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-cell-background-gold");
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellBackgroundAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    QTest::keyClick(window,Qt::Key_Return);QTRY_VERIFY(dialog->property("visible").toBool());
    noFill=findItem("tableCellBackgroundNone");QVERIFY(noFill && noFill->isEnabled());
    noFill->forceActiveFocus();QTRY_VERIFY(noFill->hasActiveFocus());n=backgrounds.size();QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(backgrounds.size(),n+1,10000);
    QCOMPARE(backgrounds.last()[2].toString(),QString("none"));QVERIFY(backgrounds.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());capture("classic-table-cell-background-no-fill-keyboard");
    configure(1,2,true,true,"zh");window->resize(390,760);QTest::qWait(20);
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableCellVerticalAlignmentAvailable(),10000);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    entry=menuList->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->isEnabled());
    pressRenderedButton(entry);QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(dialog->property("y").toDouble()>=0);
    QVERIFY(dialog->property("y").toDouble()+dialog->property("height").toDouble()<=window->height());
    const auto insideWindow=[&](QQuickItem *item) {
      const auto top=item->mapToScene(QPointF(0,0));
      const auto bottom=item->mapToScene(QPointF(item->width(),item->height()));
      return top.x()>=0 && top.y()>=0 && bottom.x()<=window->width() && bottom.y()<=window->height();
    };
    QVERIFY(!window->grabWindow().isNull());
    for(const auto &name:{"tableCellVerticalAlignment-top","tableCellVerticalAlignment-center",
                          "tableCellVerticalAlignment-bottom","tableCellBackgroundNone",
                          "tableCellBackgroundPicker","tablePropertiesCancel"}) {
      auto *item=findItem(name);QVERIFY2(item,name);QVERIFY2(item->isVisible(),name);QVERIFY2(item->isEnabled(),name);
      item->ensurePolished();QTRY_VERIFY_WITH_TIMEOUT(insideWindow(item),1000);
      const auto top=item->mapToScene(QPointF(0,0));
      const auto bottom=item->mapToScene(QPointF(item->width(),item->height()));
      const auto geometry=QString("%1 top=(%2,%3) bottom=(%4,%5) window=(%6,%7)")
          .arg(name).arg(top.x()).arg(top.y()).arg(bottom.x()).arg(bottom.y())
          .arg(window->width()).arg(window->height());
      QVERIFY2(insideWindow(item),qPrintable(geometry));
    }
    checkLabels(window->contentItem());capture("classic-table-properties-phone-touch");
    pressRenderedButton(findItem("tablePropertiesCancel"));
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
    readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QMetaObject::invokeMethod(session.get(),"commandState",Qt::DirectConnection,Q_ARG(QString,QString(".uno:SplitCell")),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(action->id));
    configure(1,2,true,true,"zh");window->resize(390,760);QTest::qWait(20);openTableMenu();
    menuList=findItem("classicMenuEntries");QVERIFY(menuList);
    menuList->setProperty("currentIndex",menuList->property("count").toInt()-1);
    QVERIFY(QMetaObject::invokeMethod(menuList,"positionViewAtEnd"));
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableProperties")) && entry->isVisible());QVERIFY(!entry->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible && accessible->state().disabled);checkLabels(window->contentItem());
    capture("classic-table-properties-readonly");QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);
  }
  void classicTableSelectionWorkflow_data() {
    QTest::addColumn<int>("activation");
    QTest::newRow("mouse") << 0;
    QTest::newRow("return") << 1;
    QTest::newRow("space") << 2;
    QTest::newRow("palette") << 3;
  }
  void classicTableSelectionWorkflow() {
    QFETCH(int,activation);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI select table "+QString::fromLatin1(QTest::currentDataTag());
    const auto source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),
        selected(session.get(),&lm::DocumentSession::tableSelectionFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("table-selection-failure-"+QString::fromLatin1(QTest::currentDataTag()));
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get("writer.tableSelectTable");QVERIFY(action && action->arguments.isEmpty() && !action->checkable);
    QVERIFY(!action->enabled && !commands->trigger(action->id) && !session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *dialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled && session->tableSelectionAvailable(),10000);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
      QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableSelectMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    openMenu();QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSelectTable")) && entry->isVisible() && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    for(const auto &id:{"writer.tableSelectCell","writer.tableSelectRow","writer.tableSelectColumn"}) {
      auto *selectionAction=commands->get(id);QVERIFY(selectionAction && selectionAction->enabled);
      auto *selectionEntry=findItem("classic-menu-entry-"+QString::fromLatin1(id));
      QVERIFY(selectionEntry && selectionEntry->isEnabled());
      auto *selectionAccessible=QAccessible::queryAccessibleInterface(selectionEntry);QVERIFY(selectionAccessible);
      QCOMPARE(selectionAccessible->text(QAccessible::Name),selectionAction->label);
      QVERIFY(!selectionAccessible->state().disabled && !selectionAccessible->state().checkable);
    }
    checkLabels(window->contentItem());capture("classic-table-select-menu-"+QString::fromLatin1(QTest::currentDataTag()));
    n=selected.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",3);list->forceActiveFocus();
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.tableSelectTable"));
      QTest::keyClick(window,Qt::Key_Return);
    }
    else if(activation==2) {entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() && menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
      auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-writer.tableSelectTable") && findItem("palette-writer.tableSelectTable")->isVisible() && findItem("palette-writer.tableSelectTable")->isEnabled());
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool() && selected.last()[3].toString().isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());
    // The native selection result and the command-state callback are distinct
    // asynchronous events. Preserve the same strict final state without
    // requiring them to arrive in one event-loop turn.
    QTRY_VERIFY(!action->enabled);
    capture("classic-table-select-applied-"+QString::fromLatin1(QTest::currentDataTag()));
    QCOMPARE(bytes(source),original);
    if(activation==0) {
      const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
      readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
      QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));QTRY_VERIFY(action->enabled);
      openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.tableSelectTable")) && entry->isEnabled());n=selected.size();pressRenderedButton(entry);
      QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);
      capture("classic-table-select-readonly");
    }
  }
  void classicPartialTableSelectionWorkflow_data() {
    QTest::addColumn<QString>("id");QTest::addColumn<int>("activation");QTest::addColumn<int>("menuIndex");
    QTest::newRow("cell-mouse") << QString("writer.tableSelectCell") << 0 << 0;
    QTest::newRow("row-return") << QString("writer.tableSelectRow") << 1 << 1;
    QTest::newRow("column-space") << QString("writer.tableSelectColumn") << 2 << 2;
  }
  void classicPartialTableSelectionWorkflow() {
    QFETCH(QString,id);QFETCH(int,activation);QFETCH(int,menuIndex);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI partial table select "+QString::fromLatin1(QTest::currentDataTag());
    const auto source=prefix+" source 中文.odt",baseline=prefix+" baseline.odt";
    QVERIFY(QFile::copy(fixture,source));
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),
        selected(session.get(),&lm::DocumentSession::tableSelectionFinished);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("partial-table-selection-failure-"+QString::fromLatin1(QTest::currentDataTag()));
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") &&
                session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));auto *dialog=window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());auto n=results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    session->open(QUrl::fromLocalFile(baseline),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));
    auto *action=commands->get(id);QTRY_VERIFY(action && action->enabled && session->tableSelectionAvailable());
    const auto openMenu=[&]() {
      pressRenderedButton(findItem("classic-menu-6"));QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableSelectMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    openMenu();QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled);
    capture("classic-partial-table-select-menu-"+QString::fromLatin1(QTest::currentDataTag()));
    n=selected.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",menuIndex);list->forceActiveFocus();
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    } else {entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool());
    // The typed selection result and the command-state callback are separate
    // native events.  Keep the strict final state without requiring both to
    // arrive in the same event-loop turn.
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(!session->dirty() && !action->enabled);
    capture("classic-partial-table-select-applied-"+QString::fromLatin1(QTest::currentDataTag()));
    if(activation==0) {
      const auto readonly=prefix+" readonly.odt";QProcess readonlyCopy;
      readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
      QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());
      session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));QTRY_VERIFY(action->enabled);
      openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isEnabled());n=selected.size();pressRenderedButton(entry);
      QTRY_COMPARE_WITH_TIMEOUT(selected.size(),n+1,10000);QVERIFY(selected.last()[2].toBool() && !session->dirty());
      capture("classic-partial-table-select-readonly");
    }
  }
  void classicTableDeleteWorkflow_data() {
    QTest::addColumn<QString>("mode");QTest::addColumn<QString>("id");QTest::addColumn<int>("activation");
    QTest::newRow("delete-rows") << QString("delete-rows") << QString("writer.tableDeleteRows") << 0;
    QTest::newRow("delete-columns") << QString("delete-columns") << QString("writer.tableDeleteColumns") << 1;
    QTest::newRow("delete-table") << QString("delete-table") << QString("writer.tableDeleteTable") << 2;
    QTest::newRow("delete-table-palette") << QString("delete-table-palette") << QString("writer.tableDeleteTable") << 3;
  }
  void classicTableDeleteWorkflow() {
    QFETCH(QString,mode);QFETCH(QString,id);QFETCH(int,activation);
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI delete "+mode,source=prefix+" source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object()["commandName"]==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("table-delete-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),20000);
    auto *action=commands->get(id);QVERIFY(action && action->arguments.isEmpty() && !action->checkable);
    QTRY_VERIFY(action->stateObserved);QVERIFY(!action->enabled && !commands->trigger(id));QVERIFY(!session->dirty());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==session->surroundingText().size());
    pressRenderedButton(findItem("tool-writer.insertTable"));
    auto *dialog=window->findChild<QObject *>("tableInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    auto n=results.size();pressRenderedButton(findItem("tableInsertionAccept"));QTRY_VERIFY(receipt(".uno:InsertTable",n));QTRY_VERIFY(document->hasActiveFocus());
    QGuiApplication::clipboard()->setText("A1 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));
    QTest::keyClick(window,Qt::Key_Tab);QGuiApplication::clipboard()->setText("B1 value");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),QStringLiteral("B1 value"));
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTest::keyClick(window,Qt::Key_Home);QTest::keyClick(window,Qt::Key_End,Qt::ShiftModifier);
    QTRY_COMPARE(session->surroundingText(),QStringLiteral("A1 中文"));QTest::keyClick(window,Qt::Key_Home);QTRY_VERIFY(action->enabled);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    session->save(QUrl::fromLocalFile(baseline));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QTRY_VERIFY(action->enabled);
    const auto openMenu=[&]() {
      if(auto *top=findItem("classic-menu-6");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *table=nullptr;
        QTRY_VERIFY((table=findItem("classic-menu-entry-.uno:TableMenu")) && table->isVisible());pressRenderedButton(table);
      }
      QQuickItem *submenu=nullptr;
      QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:TableDeleteMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    };
    openMenu();QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible() && entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),action->label);QVERIFY(!accessible->state().disabled);
    // Merge/split remain actual disabled official fixtures, not new commands.
    checkLabels(window->contentItem());capture("classic-table-delete-menu-"+mode);
    n=results.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1) {
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Down);QCOMPARE(list->property("currentIndex").toInt(),1);
      QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    } else if(activation==2) {
      entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    } else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() && menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!menu->property("visible").toBool());
      QTRY_VERIFY(findItem("classic-menu-6")->hasActiveFocus());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-"+id) && findItem("palette-"+id)->isVisible() && findItem("palette-"+id)->isEnabled());
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,n),10000);QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(),0,10000);capture("classic-table-delete-applied-"+mode);
    n=saved.size();session->save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready());QVERIFY(!action->enabled);
    session->open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--delete",mode=="delete-table-palette" ? "delete-table" : mode,fixture,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_TABLE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile report(evidence+"/ui-delete-"+mode+".json");QVERIFY(report.open(QIODevice::WriteOnly));report.write(oracle.readAllStandardOutput());
    }
    const auto readonly=prefix+" readonly table.odt";
    QProcess readonlyCopy;readonlyCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));QVERIFY2(readonlyCopy.exitCode()==0,readonlyCopy.readAllStandardError().constData());const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());n=results.size();session->command(".uno:JumpToNextTable");QTRY_VERIFY(receipt(".uno:JumpToNextTable",n));QVERIFY(!session->dirty());
    // Old enabled state cannot override readonly or expose a queued mutation.
    QMetaObject::invokeMethod(session.get(),"commandState",Qt::DirectConnection,Q_ARG(QString,action->uno),Q_ARG(QString,QString("enabled")));
    QVERIFY(!action->enabled && !commands->trigger(id));
    configure(1,2,true,true,"zh");window->resize(390,760);openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible());
    QVERIFY(!entry->isEnabled());checkLabels(window->contentItem());n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-table-delete-readonly-"+mode);
  }
  void classicPhysicalPageNavigation_data() {
    QTest::addColumn<int>("skin");QTest::addColumn<int>("density");QTest::addColumn<int>("width");QTest::addColumn<bool>("readonly");
    QTest::newRow("classic-compact-desktop")<<0<<0<<1440<<false;
    QTest::newRow("classic-standard-desktop")<<0<<1<<1280<<false;
    QTest::newRow("md3-touch-tablet")<<1<<2<<800<<false;
    QTest::newRow("readonly-phone")<<1<<1<<390<<true;
  }
  void classicPhysicalPageNavigation() {
    QFETCH(int,skin);QFETCH(int,density);QFETCH(int,width);QFETCH(bool,readonly);
    const auto name=QString::fromLatin1(QTest::currentDataTag());
    configure(skin,density,skin==1,readonly,readonly?"zh":"en");window->resize(width,width<800?760:900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Go to page UI "+name+" 中文.odt";
    const auto fixture=qEnvironmentVariable("LM_TEST_DOCUMENT");
    QVERIFY(QFile::copy(readonly ? QFileInfo(fixture).dir().filePath("readonly multi-page.odt") : fixture,source));
    QFile file(source);QVERIFY(file.open(QIODevice::ReadOnly));const auto original=file.readAll();file.close();
    auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("go-to-page-failure-"+name);session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);document->forceActiveFocus();
    auto *action=commands->get("edit.gotoPage");QVERIFY(action);QTRY_VERIFY(action->enabled && session->pageNavigationAvailable());
    QCOMPARE(session->currentPhysicalPage(),1);QCOMPARE(session->physicalPageCount(),8);QCOMPARE(session->readOnly(),readonly);
    QSignalSpy selectedFind(session.get(),&lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral("Architecture validation",false,false,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(selectedFind.size(),1,10000);QVERIFY(selectedFind.last()[2].toBool());
    QTRY_VERIFY(session->textSelectionValid() && session->anchorPosition()!=session->cursorPosition());
    QTRY_VERIFY(session->pageNavigationAvailable() && action->enabled);QVERIFY(!session->dirty());
    QSignalSpy navigated(session.get(),&lm::DocumentSession::pageNavigationFinished),triggered(commands.get(),&lm::CommandRegistry::triggered);
    auto *dialog=window->findChild<QObject *>("goToPageDialog");QVERIFY(dialog && !dialog->property("visible").toBool());
    if(width>=1280) {
      pressRenderedButton(findItem("classic-menu-1"));auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int n=0;n<40;++n){auto *entry=list->property("currentItem").value<QQuickItem *>();if(entry && entry->objectName()=="classic-menu-entry-edit.gotoPage")break;QTest::keyClick(window,Qt::Key_Down);}
      auto *entry=list->property("currentItem").value<QQuickItem *>();QVERIFY(entry && entry->objectName()=="classic-menu-entry-edit.gotoPage");
      if(width==1440)pressRenderedButton(entry);else QTest::keyClick(window,Qt::Key_Return);
    } else if(readonly)QTest::keyClick(window,Qt::Key_F5,Qt::ControlModifier|Qt::ShiftModifier);
    else QTest::keyClick(window,Qt::Key_G,Qt::ControlModifier);
    QTRY_VERIFY(dialog->property("visible").toBool());QCOMPARE(triggered.size(),1);
    auto *number=findItem("goToPageNumber"),*accept=findItem("goToPageAccept"),*cancel=findItem("goToPageCancel");QVERIFY(number && accept && cancel);
    auto *field=number->property("contentItem").value<QQuickItem *>();QVERIFY(field);QTRY_VERIFY(field->hasActiveFocus());
    QCOMPARE(number->property("value").toInt(),1);QCOMPARE(number->property("to").toInt(),8);
    auto *accessible=QAccessible::queryAccessibleInterface(number);QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    const auto type=[&](const QString &text){field->forceActiveFocus();QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);};
    type("9");QVERIFY(!field->property("acceptableInput").toBool());QVERIFY(!accept->isEnabled());
    QTest::keyClick(window,Qt::Key_Return);QVERIFY(navigated.isEmpty() && dialog->property("visible").toBool());
    type("8");QTRY_COMPARE(number->property("value").toInt(),8);QVERIFY(accept->isEnabled());checkLabels(dialog->property("contentItem").value<QQuickItem *>());capture("classic-go-to-page-open-"+name);
    if(width>=1280)QTest::keyClick(window,Qt::Key_Return);
    else if(readonly){accept->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    else pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY2(navigated.last()[4].toString().isEmpty(),qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());QTRY_COMPARE(session->currentPhysicalPage(),8);
    // LOK reports a zero-width caret, so QRectF::intersects is always false.
    // Verify the actual painted caret is fully inside the document viewport.
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle()));
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000);QVERIFY(!session->dirty());capture("classic-go-to-page-last-"+name);
    QTest::keyClick(window,Qt::Key_G,Qt::ControlModifier);QTRY_VERIFY(dialog->property("visible").toBool());QCOMPARE(number->property("value").toInt(),8);QTRY_VERIFY(field->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(cancel->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());QCOMPARE(navigated.size(),1);
    QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),original);file.close();QVERIFY(!session->dirty());
    QTest::keyClick(window,Qt::Key_G,Qt::ControlModifier);QTRY_VERIFY(dialog->property("visible").toBool());session->close();QTRY_VERIFY(!dialog->property("visible").toBool());QVERIFY(!action->enabled);
  }
  void classicFindWorkflow_data() {
    QTest::addColumn<int>("skin"); QTest::addColumn<int>("density"); QTest::addColumn<int>("width"); QTest::addColumn<bool>("readonly");
    QTest::newRow("classic-desktop") << 0 << 0 << 1440 << false;
    QTest::newRow("md3-tablet") << 1 << 2 << 800 << false;
    QTest::newRow("readonly-phone") << 1 << 1 << 390 << true;
  }
  void classicFindWorkflow() {
    QFETCH(int,skin);QFETCH(int,density);QFETCH(int,width);QFETCH(bool,readonly);
    const auto name=QString::fromLatin1(QTest::currentDataTag());
    configure(skin,density,skin==1,readonly,readonly?"zh":"en");window->resize(width,width<800?760:900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Find UI "+name+" 中文.odt";
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(readonly?"readonly search.odt":"search validation.odt");
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &p){QFile f(p);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("find-failure-"+name);session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);document->forceActiveFocus();
    QTRY_VERIFY(session->findAvailable() && commands->get("edit.find")->enabled);QCOMPARE(session->readOnly(),readonly);
    QSignalSpy found(session.get(),&lm::DocumentSession::findFinished),
        foundAll(session.get(),&lm::DocumentSession::findAllFinished),
        triggered(commands.get(),&lm::CommandRegistry::triggered);
    auto *bar=findItem("classicFindBar");QVERIFY(bar && !bar->isVisible());
    if(width==1440) {
      pressRenderedButton(findItem("classic-menu-1"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int i=0;i<32;++i){auto *entry=list->property("currentItem").value<QQuickItem *>();if(entry && entry->objectName()=="classic-menu-entry-edit.find")break;QTest::keyClick(window,Qt::Key_Down);}
      QTRY_VERIFY(list->property("currentItem").value<QQuickItem *>() && list->property("currentItem").value<QQuickItem *>()->objectName()=="classic-menu-entry-edit.find");
      QTest::keyClick(window,Qt::Key_Return);
    }
    else QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    QTRY_VERIFY(bar->isVisible());auto *query=findItem("find-query");QVERIFY(query);QTRY_VERIFY(query->hasActiveFocus());
    QCOMPARE(triggered.size(),1);QVERIFY(!findItem("find-next")->isEnabled());
    QVERIFY(findItem("find-all-reference") && !findItem("find-all-reference")->isEnabled());
    QVERIFY(findItem("find-diacritics-reference") && !findItem("find-diacritics-reference")->isEnabled());
    QVERIFY(findItem("find-replace") && findItem("find-replace")->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(query);QVERIFY(accessible);QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    const auto type=[&](const QString &text){query->forceActiveFocus();QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(query->property("text").toString(),text);};
    auto *initialCase=findItem("find-match-case");if(initialCase->property("checked").toBool()) { initialCase->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(!initialCase->property("checked").toBool()); }
    type("alpha");QTRY_VERIFY(findItem("find-all-reference")->isEnabled());capture("classic-find-initial-"+name);
    int count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);
    QCOMPARE(found.last()[3].toString(),QString("Alpha"));QVERIFY(found.last()[5].toString().isEmpty() && query->hasActiveFocus() && !session->dirty());
    const auto rect=found.last()[4].toRectF();QTRY_VERIFY(document->documentRectToItem(rect).intersects(QRectF(0,0,document->width(),document->height())));
    count=found.size();QTest::keyClick(window,Qt::Key_F3);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("alpha"));
    count=found.size();QTest::keyClick(window,Qt::Key_Return,Qt::ShiftModifier);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("Alpha"));
    if(width>=800) {
      count=found.size();pressRenderedButton(findItem("find-next"));QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("alpha"));
      auto *previous=findItem("find-previous");previous->forceActiveFocus();count=found.size();QTest::keyClick(window,Qt::Key_Space);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("Alpha"));QTRY_VERIFY(query->hasActiveFocus());
      auto *match=findItem("find-match-case");match->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(match->property("checked").toBool());
      type("alpha");count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("alpha"));
    }
    auto *allCase=findItem("find-match-case");QVERIFY(allCase);
    if(allCase->property("checked").toBool()){allCase->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);QTRY_VERIFY(!allCase->property("checked").toBool());}
    type("alpha");auto *findAll=findItem("find-all-reference");QVERIFY(findAll && findAll->isEnabled());
    auto *findAllAccessible=QAccessible::queryAccessibleInterface(findAll);QVERIFY(findAllAccessible && !findAllAccessible->text(QAccessible::Name).isEmpty());
    findAll->forceActiveFocus();const auto allCount=foundAll.size();
    if(width>=1280)pressRenderedButton(findAll);else QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(foundAll.size(),allCount+1,10000);QCOMPARE(foundAll.last()[2].toInt(),3);
    QVERIFY(foundAll.last()[4].toString().isEmpty() && query->hasActiveFocus() && !session->dirty());
    const auto allBounds=foundAll.last()[3].toRectF();QVERIFY(!allBounds.isEmpty());
    QTRY_VERIFY(document->documentRectToItem(allBounds).intersects(QRectF(0,0,document->width(),document->height())));
    QTRY_VERIFY(bar->property("resultText").toString().contains("3"));
    QCOMPARE(bar->property("matchedText").toString(),QString());capture("classic-find-all-"+name);
    type("中文查找");count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QCOMPARE(found.last()[3].toString(),QString("中文查找"));capture("classic-find-chinese-"+name);
    type("NO_MATCH_UI_BA72");count=found.size();QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),count+1,10000);QVERIFY(!found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QTRY_VERIFY(!bar->property("resultText").toString().isEmpty());capture("classic-find-not-found-"+name);QVERIFY(!session->dirty());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);QTRY_COMPARE(query->property("selectedText").toString(),QString("NO_MATCH_UI_BA72"));
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!bar->isVisible() && document->hasActiveFocus());
    // Find must not capture the official document-level F3/Shift+F3 bindings.
    count=found.size();QTest::keyClick(window,Qt::Key_F3);QTest::keyClick(window,Qt::Key_F3,Qt::ShiftModifier);QCoreApplication::processEvents();QCOMPARE(found.size(),count);QVERIFY(!bar->isVisible());
    QCOMPARE(bytes(source),original);QVERIFY(!session->dirty());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);QTRY_VERIFY(bar->isVisible());
    session->close(true);QTRY_VERIFY(!bar->isVisible());QVERIFY(!commands->get("edit.find")->enabled);
    QCOMPARE(bytes(source),original);
  }
  void classicLiteralReplaceWorkflow_data() {
    QTest::addColumn<int>("skin"); QTest::addColumn<int>("density");
    QTest::addColumn<int>("width"); QTest::addColumn<bool>("dark");
    QTest::addColumn<bool>("readonly"); QTest::addColumn<QString>("language");
    QTest::newRow("classic-compact-desktop") << 0 << 0 << 1440 << false << false << QString("en");
    QTest::newRow("md3-touch-tablet") << 1 << 2 << 800 << true << false << QString("zh");
    QTest::newRow("readonly-phone") << 0 << 1 << 390 << false << true << QString("zh");
  }
  void classicLiteralReplaceWorkflow() {
    QFETCH(int,skin); QFETCH(int,density); QFETCH(int,width); QFETCH(bool,dark);
    QFETCH(bool,readonly); QFETCH(QString,language);
    const auto name=QString::fromLatin1(QTest::currentDataTag());
    configure(skin,density,dark,readonly,language); window->resize(width,width<800?760:900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Replace UI "+name+" 中文.odt";
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath(readonly?"readonly search.odt":"search validation.odt");
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &p){QFile f(p);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source); QVERIFY(!original.isEmpty());
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("literal-replace-failure-"+name);
      session->close(true); configure(0,0,false,false,"en"); window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView"); QVERIFY(document); document->forceActiveFocus();
    auto *directAction=commands->get("edit.findReplace");
    auto *dialog=window->findChild<QObject *>("literalReplaceDialog");
    QVERIFY(directAction && dialog); QTRY_VERIFY(directAction->enabled);
    QSignalSpy directTriggered(commands.get(),&lm::CommandRegistry::triggered);
    if(width>=1280) {
      pressRenderedButton(findItem("classic-menu-1"));
      auto *list=findItem("classicMenuEntries"); QVERIFY(list); list->forceActiveFocus(); list->setProperty("currentIndex",0);
      for(int i=0;i<32;++i){auto *item=list->property("currentItem").value<QQuickItem *>();if(item && item->objectName()=="classic-menu-entry-edit.findReplace")break;QTest::keyClick(window,Qt::Key_Down);}
      auto *officialEntry=list->property("currentItem").value<QQuickItem *>();
      QVERIFY(officialEntry && officialEntry->objectName()=="classic-menu-entry-edit.findReplace" && officialEntry->isEnabled());
      pressRenderedButton(officialEntry);
    } else QTest::keyClick(window,Qt::Key_H,Qt::ControlModifier);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(directTriggered.size(),1);
    QCOMPARE(directTriggered.last()[0].toString(),QString("edit.findReplace"));
    auto *directFind=findItem("replaceFindText"); QVERIFY(directFind); QTRY_VERIFY(directFind->hasActiveFocus());
    QCOMPARE(directFind->property("text").toString(),QString());
    capture("classic-literal-replace-official-entry-"+name);
    QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *bar=findItem("classicFindBar"),*query=findItem("find-query");
    QTRY_VERIFY(bar && bar->isVisible() && query && query->hasActiveFocus());
    QGuiApplication::clipboard()->setText("alpha"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("alpha"));
    QSignalSpy found(session.get(),&lm::DocumentSession::findFinished),
        replaced(session.get(),&lm::DocumentSession::literalReplaceFinished),
        replacedAll(session.get(),&lm::DocumentSession::literalReplaceAllFinished);
    QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    auto *entry=findItem("find-replace"); QVERIFY(entry && entry->isEnabled());
    entry->forceActiveFocus(); QTRY_VERIFY(entry->hasActiveFocus());
    if(width>=1280)pressRenderedButton(entry);else QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *findText=findItem("replaceFindText"),*replacement=findItem("replaceWithText");
    auto *findNext=findItem("replaceFindNext"),*replace=findItem("replaceCurrent");
    auto *replaceAll=findItem("replaceAllReference"),*close=findItem("replaceClose");
    QVERIFY(findText && replacement && findNext && replace && replaceAll && close);
    QCOMPARE(findText->property("text").toString(),QString("alpha"));
    QTRY_VERIFY(replacement->hasActiveFocus()); QVERIFY(findNext->isEnabled());
    if(readonly) QVERIFY(!replaceAll->isEnabled());
    else QTRY_VERIFY(replaceAll->isEnabled());
    for(auto *item:{findText,replacement,findNext,replace,replaceAll,close}) {
      auto *accessible=QAccessible::queryAccessibleInterface(item); QVERIFY(accessible);
      QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    }
    QGuiApplication::clipboard()->setText("BETA"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(replacement->property("text").toString(),QString("BETA"));
    if(readonly) {
      QVERIFY(!session->literalReplaceAvailable() && !replace->isEnabled());
      QVERIFY(!session->literalReplaceAllAvailable() && !replaceAll->isEnabled());
      capture("classic-literal-replace-readonly-"+name);
      replace->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
      replaceAll->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
      QCoreApplication::processEvents();
      QVERIFY(replaced.isEmpty() && replacedAll.isEmpty() && !session->dirty());
      QCOMPARE(bytes(source),original); QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!dialog->property("visible").toBool() && query->hasActiveFocus());
      return;
    }
    QTRY_VERIFY(session->literalReplaceAvailable() && replace->isEnabled());
    QTRY_VERIFY(session->literalReplaceAllAvailable() && replaceAll->isEnabled());
    capture("classic-literal-replace-open-"+name);
    replace->forceActiveFocus();
    if(width>=1280)pressRenderedButton(replace);else QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(),1,15000);
    QVERIFY2(replaced.last()[2].toBool(),qPrintable(replaced.last()[6].toString()));
    QVERIFY(replaced.last()[3].toBool()); QTRY_VERIFY(session->dirty());
    QTRY_VERIFY(findItem("replaceResultLabel")->property("text").toString().contains(language=="zh"?QString("已替换"):QString("replaced"),Qt::CaseInsensitive));
    capture("classic-literal-replace-result-"+name);
    QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && query->hasActiveFocus());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(bytes(source),original);

    query->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("中文查找");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("中文查找"));
    entry->forceActiveFocus();
    if(width>=1280)pressRenderedButton(entry);else QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(findText->property("text").toString(),QString("中文查找"));
    replacement->forceActiveFocus();
    QGuiApplication::clipboard()->setText("已替换");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(replacement->property("text").toString(),QString("已替换"));
    QTRY_VERIFY(replaceAll->isEnabled());
    replaceAll->forceActiveFocus();
    if(width>=1280)pressRenderedButton(replaceAll);
    else QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(),1,35000);
    QVERIFY2(replacedAll.last()[1].toBool(),
             qPrintable(replacedAll.last()[2].toString()));
    QTRY_VERIFY(session->dirty());
    QTRY_VERIFY(findItem("replaceResultLabel")->property("text").toString()
                    .contains(language=="zh"?QString("全部"):QString("All"),
                              Qt::CaseInsensitive));
    capture("classic-literal-replace-all-result-"+name);
    QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool() && query->hasActiveFocus());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(bytes(source),original);
  }
  void classicLiteralReplaceChangedQueryWhilePending() {
#ifdef Q_OS_UNIX
    configure(0,1,false,false,"en"); window->resize(1280,800);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Replace pending query 中文.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("search validation.odt"),source));
    auto cleanup=qScopeGuard([&]{session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *query=findItem("find-query"); QTRY_VERIFY(query && query->hasActiveFocus());
    QGuiApplication::clipboard()->setText("alpha"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QSignalSpy found(session.get(),&lm::DocumentSession::findFinished),
        replaced(session.get(),&lm::DocumentSession::literalReplaceFinished),
        replacedAll(session.get(),&lm::DocumentSession::literalReplaceAllFinished);
    QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    auto *entry=findItem("find-replace"); QVERIFY(entry); pressRenderedButton(entry);
    auto *dialog=window->findChild<QObject *>("literalReplaceDialog");
    auto *findText=findItem("replaceFindText"),*replacement=findItem("replaceWithText"),*replace=findItem("replaceCurrent");
    QTRY_VERIFY(dialog && dialog->property("visible").toBool() && findText && replacement && replace);
    QGuiApplication::clipboard()->setText("BETA"); replacement->forceActiveFocus(); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_VERIFY(replace->isEnabled());
    const auto pid=session->engineProcessId(); QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    bool paused=true; auto resume=qScopeGuard([&]{if(paused && session->engineProcessId()==pid)::kill(pid,SIGCONT);});
    pressRenderedButton(replace); QVERIFY(session->literalReplacePending());
    findText->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("omega"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QVERIFY(::kill(pid,SIGCONT)==0); paused=false;
    QTRY_COMPARE_WITH_TIMEOUT(replaced.size(),1,15000); QVERIFY(replaced.last()[2].toBool());
    QTRY_VERIFY(!session->literalReplacePending());
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QCOMPARE(findItem("replaceResultLabel")->property("text").toString(),QString());
    QVERIFY(!replace->isEnabled() && session->dirty());
    QTest::keyClick(window,Qt::Key_Escape); QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());

    query->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("中文查找"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("中文查找"));
    pressRenderedButton(entry); QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(findText->property("text").toString(),QString("中文查找"));
    replacement->forceActiveFocus(); QGuiApplication::clipboard()->setText("已替换");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    auto *replaceAll=findItem("replaceAllReference");
    QTRY_VERIFY(replaceAll && replaceAll->isEnabled());
    const auto allPid=session->engineProcessId(); QVERIFY(allPid>0 && ::kill(allPid,SIGSTOP)==0);
    bool allPaused=true;
    auto allResume=qScopeGuard([&]{if(allPaused && session->engineProcessId()==allPid)::kill(allPid,SIGCONT);});
    pressRenderedButton(replaceAll); QVERIFY(session->literalReplacePending());
    findText->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QGuiApplication::clipboard()->setText("omega"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QVERIFY(::kill(allPid,SIGCONT)==0); allPaused=false;
    QTRY_COMPARE_WITH_TIMEOUT(replacedAll.size(),1,35000);
    QVERIFY(replacedAll.last()[1].toBool() && replacedAll.last()[2].toString().isEmpty());
    QTRY_VERIFY(!session->literalReplacePending());
    QCOMPARE(findText->property("text").toString(),QString("omega"));
    QCOMPARE(findItem("replaceResultLabel")->property("text").toString(),QString());
    // Replace All is valid for the user's new query without a prior Find.
    // The completed old request must stay unlabeled, while a new request may
    // be issued explicitly for the edited fields.
    QVERIFY(replaceAll->isEnabled() && session->dirty());
    QTest::keyClick(window,Qt::Key_Escape); QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(!session->dirty());
#endif
  }
  void classicFindChangedOptionsWhilePending_data() {
    QTest::addColumn<QString>("change");
    QTest::addColumn<bool>("initialMatchCase");
    QTest::newRow("query-edited") << QString("query") << false;
    QTest::newRow("case-on") << QString("case") << false;
    QTest::newRow("case-off") << QString("case") << true;
  }
  void classicFindChangedOptionsWhilePending() {
    QFETCH(QString, change); QFETCH(bool, initialMatchCase);
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Find pending options "+QTest::currentDataTag()+" 中文.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly search.odt"),source));
    QFile file(source); QVERIFY(file.open(QIODevice::ReadOnly)); const auto original=file.readAll(); file.close();
    auto cleanup=qScopeGuard([&] { session->close(true); configure(0,0,false,false,"en"); window->resize(1440,900); });
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly()); QTRY_VERIFY(session->findAvailable());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *query=findItem("find-query"), *matchCase=findItem("find-match-case"), *bar=findItem("classicFindBar");
    QTRY_VERIFY(query && matchCase && bar && query->hasActiveFocus());
    matchCase->setProperty("checked",initialMatchCase);
    QGuiApplication::clipboard()->setText("alpha"); QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(query->property("text").toString(),QString("alpha"));
#ifdef Q_OS_UNIX
    const auto pid=pid_t(session->engineProcessId()); QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    bool paused=true;
    auto resume=qScopeGuard([&] { if(paused && session->engineProcessId()==pid) ::kill(pid,SIGCONT); });
#endif
    QSignalSpy found(session.get(),&lm::DocumentSession::findFinished);
    QTest::keyClick(window,Qt::Key_Return); QVERIFY(session->findPending());
    if(change=="query") {
      QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); QGuiApplication::clipboard()->setText("omega");
      QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier); QCOMPARE(query->property("text").toString(),QString("omega"));
    } else {
      matchCase->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
      QCOMPARE(matchCase->property("checked").toBool(),!initialMatchCase);
    }
#ifdef Q_OS_UNIX
    QVERIFY(::kill(pid,SIGCONT)==0); paused=false;
#endif
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QCOMPARE(found.last()[3].toString(),initialMatchCase?QString("alpha"):QString("Alpha"));
    QTRY_VERIFY(!session->findPending() && session->pendingTileCount()==0);
    capture(QString("classic-find-pending-")+QTest::currentDataTag());
    // An old request must not relabel the query/options the user changed.
    QCOMPARE(bar->property("resultText").toString(),QString());
    QCOMPARE(findItem("find-result-label")->property("text").toString(),QString());
    QTRY_VERIFY(session->findAvailable()); query->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(found.size(),2,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());
    QCOMPARE(found.last()[3].toString(),change=="query"?QString("omega"):
             initialMatchCase?QString("Alpha"):QString("alpha"));
    QCOMPARE(bar->property("resultText").toString(),QString("Match selected"));
    QTRY_COMPARE(session->pendingTileCount(),0);
    capture(QString("classic-find-pending-")+QTest::currentDataTag()+"-current");
    QVERIFY(!session->dirty()); session->close(true);
    QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(),original);
  }
  void classicRepeatedDocumentNavigation_data() {
    QTest::addColumn<bool>("atEnd");
    QTest::addColumn<bool>("readonly");
    QTest::newRow("end-writable") << true << false;
    QTest::newRow("home-writable") << false << false;
    QTest::newRow("end-readonly") << true << true;
    QTest::newRow("home-readonly") << false << true;
  }
  void classicRepeatedDocumentNavigation() {
    QFETCH(bool,atEnd); QFETCH(bool,readonly);
    configure(0,1,false,false,"en");window->resize(readonly ? 390 : 1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Repeated navigation owned 中文.odt";
    QFile::remove(source);QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"),source));
    QFile file(source);QVERIFY(file.open(QIODevice::ReadOnly));const auto original=file.readAll();file.close();
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture(QString("navigation-repeat-failure-%1").arg(QTest::currentDataTag()));
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source),readonly);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    const auto barrier=[&] {
      QSignalSpy selected(session.get(),&lm::DocumentSession::selectionReady);
      session->requestSelection();QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(),10000);
    };
    // Official Writer HOME_MOD1 / END_MOD1. Exercise the real view's key
    // mapping and Core, not direct session commands or a simulated caret.
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);barrier();
    QTRY_VERIFY(session->surroundingText().contains("Page 8, line 18."));
    if(!atEnd) {QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);barrier();QTRY_VERIFY(session->surroundingText().contains("page 1"));}
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    const auto nativeCaret=session->caret();
    // A controlled viewport displacement represents manual scrolling;
    // the caret must stay unchanged until the explicit repeat navigation.
    document->setScrollY(atEnd ? 0 : document->contentHeight());
    QTRY_VERIFY(!QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    QCOMPARE(session->caret(),nativeCaret);QTRY_COMPARE(session->pendingTileCount(),0);
    capture(QString("classic-navigation-repeat-before-%1").arg(QTest::currentDataTag()));
    QSignalSpy cursorCallbacks(session.get(),&lm::DocumentSession::caretChanged);
    QTest::keyClick(window,atEnd ? Qt::Key_End : Qt::Key_Home,Qt::ControlModifier);barrier();
    qInfo()<<"repeat navigation actual caret callbacks"<<cursorCallbacks.size()<<"native caret"<<session->caret()<<"scrollY"<<document->scrollY();
    QCOMPARE(session->caret(),nativeCaret);
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    QVERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());
    QTRY_COMPARE(session->pendingTileCount(),0);capture(QString("classic-navigation-repeat-after-%1").arg(QTest::currentDataTag()));
    QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),original);
  }
#ifdef Q_OS_UNIX
  void classicNavigationRevealCancellation_data() {
    QTest::addColumn<bool>("changeFocus");
    QTest::newRow("focus-cancel") << true;
    QTest::newRow("scroll-cancel") << false;
  }
  void classicNavigationRevealCancellation() {
    QFETCH(bool,changeFocus);
    configure(0,1,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Navigation cancellation owned 中文.odt";
    QFile::remove(source);QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"),source));
    QFile file(source);QVERIFY(file.open(QIODevice::ReadOnly));const auto original=file.readAll();file.close();
    const auto cleanup=qScopeGuard([&]{session->close(true);configure(0,0,false,false,"en");});
    session->open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy handled(session.get(),&lm::DocumentSession::navigationKeyHandled);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);QTRY_COMPARE_WITH_TIMEOUT(handled.size(),1,10000);
    QTRY_VERIFY(session->surroundingText().contains("Page 8, line 18."));
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    const auto epoch=session->documentEpoch(),oldTicket=handled.last()[1].toULongLong();
    document->setScrollY(0);QTRY_COMPARE(session->pendingTileCount(),0);
    const auto pid=pid_t(session->engineProcessId());QVERIFY(pid>0 && ::kill(pid,SIGSTOP)==0);
    bool paused=true;const auto resume=qScopeGuard([&]{if(paused && session->engineProcessId()==pid)::kill(pid,SIGCONT);});
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    // Explicit fault injection: neither an earlier ticket nor a different
    // document may reveal the pending navigation's cursor.
    QVERIFY(QMetaObject::invokeMethod(session.get(),"navigationKeyHandled",Qt::DirectConnection,Q_ARG(quint64,epoch),Q_ARG(quint64,oldTicket)));
    QVERIFY(QMetaObject::invokeMethod(session.get(),"navigationKeyHandled",Qt::DirectConnection,Q_ARG(quint64,epoch-1),Q_ARG(quint64,oldTicket+1)));
    QCOMPARE(document->scrollY(),qreal(0));
    auto *menu=findItem("classic-menu-0");QVERIFY(menu);
    if(changeFocus) {menu->forceActiveFocus();QTRY_VERIFY(menu->hasActiveFocus());}
    else {
      const auto center=document->mapToScene(QPointF(100,100));
      QWheelEvent wheel(center,window->mapToGlobal(center.toPoint()),{},QPoint(0,-120),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
      QGuiApplication::sendEvent(window,&wheel);QVERIFY(document->scrollY()>0);
    }
    const auto manualScroll=document->scrollY();const auto previousSignals=handled.size();
    QVERIFY(::kill(pid,SIGCONT)==0);paused=false;
    QTRY_COMPARE_WITH_TIMEOUT(handled.size(),previousSignals+1,10000);
    QCOMPARE(document->scrollY(),manualScroll);if(changeFocus)QVERIFY(menu->hasActiveFocus());
    QTRY_COMPARE(session->pendingTileCount(),0);capture(QString("classic-navigation-cancel-%1").arg(QTest::currentDataTag()));
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(handled.size(),previousSignals+2,10000);
    QTRY_VERIFY(QRectF(0,0,document->width(),document->height()).contains(document->caretItemRectangle().center()));
    QVERIFY(document->hasActiveFocus() && !session->dirty());QVERIFY(file.open(QIODevice::ReadOnly));QCOMPARE(file.readAll(),original);
  }
#endif
  void classicFindLongDocumentAndFocus() {
    configure(0,1,false,false,"en");window->resize(390,760);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto source=temporary.path()+"/Find long owned 中文.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"),source));
    QFile originalFile(source);QVERIFY(originalFile.open(QIODevice::ReadOnly));const auto original=originalFile.readAll();originalFile.close();
    auto cleanup=qScopeGuard([&]{if(QTest::currentTestFailed())capture("find-long-focus-failure");session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);});
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(session->findAvailable());
    document->setScrollY(0);QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);
    auto *query=findItem("find-query");QTRY_VERIFY(query && query->hasActiveFocus());
    const QString text="Page 8, line 18.";QGuiApplication::clipboard()->setText(text);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(query->property("text").toString(),text);
    QSignalSpy found(session.get(),&lm::DocumentSession::findFinished);
    QTRY_VERIFY(document->visibleTileCount()>0 && session->pendingTileCount()==0);
    capture("classic-find-long-before");QTest::keyClick(window,Qt::Key_Return);QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);
    QVERIFY(found.last()[2].toBool() && found.last()[5].toString().isEmpty());QCOMPARE(found.last()[3].toString(),text);
    const auto rect=found.last()[4].toRectF();QVERIFY(rect.y()>4*document->height());
    QTRY_VERIFY(document->documentRectToItem(rect).intersects(QRectF(0,0,document->width(),document->height())));
    QTRY_VERIFY(document->scrollY()>document->height() && query->hasActiveFocus());QTRY_COMPARE(session->pendingTileCount(),0);capture("classic-find-long-visible");
    // Repeating the same rectangle explicitly must reveal it again after manual scroll.
    document->setScrollY(0);QTest::keyClick(window,Qt::Key_F3,Qt::ShiftModifier);QTRY_COMPARE_WITH_TIMEOUT(found.size(),2,10000);
    QCOMPARE(found.last()[3].toString(),text);QTRY_VERIFY(document->scrollY()>document->height());
    QTest::keyClick(window,Qt::Key_Tab);auto *previous=findItem("find-previous");QTRY_VERIFY(previous->hasActiveFocus());
    for(const auto &name:{"find-previous","find-next","find-all-reference","find-match-case"}) {
      auto *control=findItem(name);QTRY_VERIFY(control->hasActiveFocus());
      const auto rendered=QRectF(control->mapToScene(QPointF()),QSizeF(control->width(),control->height()));
      QVERIFY2(rendered.left()>=0 && rendered.right()<=window->width(),qPrintable(QString("Focused Find control outside clipped viewport: ")+name));
      auto *accessible=QAccessible::queryAccessibleInterface(control);QVERIFY(accessible && accessible->state().focused);
      if(QString(name)!="find-match-case")QTest::keyClick(window,Qt::Key_Tab);
    }
    QTRY_COMPARE(session->pendingTileCount(),0);capture("classic-find-long-keyboard-focus");
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(findItem("find-all-reference")->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);QTRY_VERIFY(findItem("find-next")->hasActiveFocus());
    // CtrlF brings the entry back even when it already owns focus after a swipe.
    query->forceActiveFocus();auto *viewport=findItem("findViewport");QVERIFY(viewport && viewport->property("contentX").isValid());
    viewport->setProperty("contentX",viewport->property("contentWidth").toDouble()-viewport->width());QVERIFY(query->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_F,Qt::ControlModifier);QTRY_COMPARE(query->property("selectedText").toString(),text);
    QTRY_VERIFY(query->mapToScene(QPointF()).x()>=0 && query->mapToScene(QPointF(query->width(),0)).x()<=window->width());
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!findItem("classicFindBar")->isVisible() && document->hasActiveFocus());
    QVERIFY(!session->dirty());QFile unchanged(source);QVERIFY(unchanged.open(QIODevice::ReadOnly));QCOMPARE(unchanged.readAll(),original);
  }
  void classicNoteWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::addColumn<QString>("commandId"); QTest::addColumn<QString>("uno");
    QTest::addColumn<QString>("label"); QTest::addColumn<QString>("body");
    QTest::addColumn<int>("menuIndex");
    QTest::newRow("footnote-toolbar-mouse") << QString("footnote-toolbar") << 0
      << QString("writer.insertFootnote") << QString(".uno:InsertFootnote")
      << QString("Footnote") << QString("n") << 0;
    QTest::newRow("footnote-insert-menu-return") << QString("footnote-menu") << 1
      << QString("writer.insertFootnote") << QString(".uno:InsertFootnote")
      << QString("Footnote") << QString("n") << 0;
    QTest::newRow("endnote-toolbar-mouse") << QString("endnote-toolbar") << 0
      << QString("writer.insertEndnote") << QString(".uno:InsertEndnote")
      << QString("Endnote") << QString("e") << 1;
    QTest::newRow("endnote-insert-menu-return") << QString("endnote-menu") << 1
      << QString("writer.insertEndnote") << QString(".uno:InsertEndnote")
      << QString("Endnote") << QString("e") << 1;
  }
  void classicNoteWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation); QFETCH(QString,commandId);
    QFETCH(QString,uno); QFETCH(QString,label); QFETCH(QString,body); QFETCH(int,menuIndex);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI note "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==uno)return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("note-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get(commandId);QVERIFY(action && !action->checkable && !action->requiresValue);
    const auto available=[&]{return uno==".uno:InsertFootnote"?session->footnoteAvailable():session->endnoteAvailable();};
    QTRY_VERIFY(action->enabled && available());
    auto *button=findItem("tool-"+commandId);QVERIFY(button && button->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),label);QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    const auto openNotes=[&]{
      openInsert();QQuickItem *submenu=nullptr;QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:InsertFootnotesMenu")) && submenu->isVisible());
      auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto item=scriptVariant(submenu->property("modelData"));
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    };
    const auto count=results.size(),triggerCount=triggered.size();
    if(activation==0){
      auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
      for(int i=0;i<40 && (button->mapToScene(QPointF()).x()<0 || button->mapToScene(QPointF(button->width(),0)).x()>window->width());++i){
        const auto scene=bar->mapToScene(QPointF(bar->width()/2,bar->height()/2));
        const int direction=button->mapToScene(QPointF()).x()<0?120:-120;
        QWheelEvent wheel(scene,window->mapToGlobal(scene.toPoint()),QPoint(),QPoint(direction,0),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QGuiApplication::sendEvent(window,&wheel);QTRY_VERIFY(!bar->property("moving").toBool());
      }
      QVERIFY(button->mapToScene(QPointF()).x()>=0 && button->mapToScene(QPointF(button->width(),0)).x()<=window->width());
      capture("classic-note-control-"+mode);pressRenderedButton(button);
    }else{
      openNotes();QQuickItem *list=nullptr;QTRY_VERIFY((list=findItem("classicMenuEntries")) && list->isVisible());list->forceActiveFocus();list->setProperty("currentIndex",menuIndex);
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-")+commandId);
      auto *entry=list->property("currentItem").value<QQuickItem *>();auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      capture("classic-note-control-"+mode);QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),commandId);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->paste(body);QTRY_COMPARE(session->surroundingText(),body);
    QTRY_COMPARE(session->pendingTileCount(),0);capture("classic-note-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if(activation==1){
      // QML popup dispatch captures the originating document epoch.
      document->forceActiveFocus();openNotes();auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));
      session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      QTest::qWait(50);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);
    }
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
    openNotes();QQuickItem *list=nullptr;QTRY_VERIFY((list=findItem("classicMenuEntries")) && list->isVisible());list->setProperty("currentIndex",menuIndex);
    QQuickItem *entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()==QString("classic-menu-entry-")+commandId && entry->isVisible());
    QVERIFY(!entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-note-readonly-"+mode);QCOMPARE(bytes(source),original);
  }
  void classicPlainTextContentControlWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() +
                        "/UI plain content control source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("plain-content-control-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    auto *action = commands->get("writer.insertPlainTextContentControl");
    QVERIFY(action && action->uno == ".uno:InsertPlainTextContentControl");
    QTRY_VERIFY(!action->enabled &&
                !session->plainTextContentControlAvailable());
    for (int i = 0; i < 5; ++i)
      QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    QTRY_VERIFY(session->textSelectionValid() &&
                session->plainTextContentControlAvailable() &&
                action->enabled);

    const auto openEntry = [&](QQuickItem **result) {
      *result = nullptr;
      pressRenderedButton(findItem("classic-menu-7"));
      auto *menuList = findItem("classicMenuEntries");
      QVERIFY(menuList);
      menuList->setProperty("currentIndex", 33);
      menuList->forceActiveFocus();
      QQuickItem *submenu = nullptr;
      QTRY_VERIFY((submenu =
                       menuList->property("currentItem").value<QQuickItem *>()) &&
                  submenu->objectName() ==
                      "classic-menu-entry-.uno:ContentControlsMenu" &&
                  submenu->isVisible());
      auto *chrome = findItem("classicChrome");
      QVERIFY(chrome);
      const auto item = scriptVariant(submenu->property("modelData"));
      QVERIFY(QMetaObject::invokeMethod(chrome, "activate",
                                        Q_ARG(QVariant, item)));
      menuList->setProperty("currentIndex", 1);
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry =
                       menuList->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-writer.insertPlainTextContentControl" &&
                  entry->isVisible());
      *result = entry;
    };
    QSignalSpy finished(
        session.get(),
        &lm::DocumentSession::plainTextContentControlFinished);
    QQuickItem *entry = nullptr;
    openEntry(&entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Plain Text Content Control"));
    QVERIFY(!accessible->state().disabled &&
            !accessible->state().checkable);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", 1);
    list->forceActiveFocus();
    QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>(), entry);
    capture("classic-plain-content-control-keyboard");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[2].toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
    QTRY_VERIFY(session->plainTextContentControlAvailable());
    openEntry(&entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    capture("classic-plain-content-control-mouse");
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(finished.last()[2].toBool());
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicIndexEntryWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI index entry source.odt";
    QVERIFY(QFile::copy(fixture, source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-index-entry-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("indexEntryDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int i = 0; i < 5; ++i)
      QTest::keyClick(window, Qt::Key_Right, Qt::ShiftModifier);
    auto *action = commands->get("writer.insertIndexEntry");
    QTRY_VERIFY(action && action->enabled && session->indexEntryAvailable());
    QTRY_COMPARE(session->selectedText(), QString("Alpha"));

    const auto openEntry = [&](QQuickItem *&entry) {
      entry = nullptr;
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        auto *insert = findItem("classic-menu-entry-.uno:InsertMenu");
        QVERIFY(insert && insert->isVisible());
        pressRenderedButton(insert);
      }
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      QQuickItem *indexes = nullptr;
      for (int i = 0; i < list->property("count").toInt() && !indexes; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-.uno:IndexesMenu")
          indexes = candidate;
      }
      QVERIFY(indexes && indexes->isEnabled());
      list->forceActiveFocus();
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
      QTRY_VERIFY(((entry = findItem(
                        "classic-menu-entry-writer.insertIndexEntry")) ||
                   (entry = findItem(
                        "classic-menu-entry-.uno:InsertIndexesEntry"))) &&
                  entry->isVisible());
      QCOMPARE(entry->objectName(),
               QString("classic-menu-entry-writer.insertIndexEntry"));
      list = findItem("classicMenuEntries");
      QVERIFY(list);
      for (int i = 0; i < list->property("count").toInt(); ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        if (list->property("currentItem").value<QQuickItem *>() == entry)
          break;
      }
      QCOMPARE(list->property("currentItem").value<QQuickItem *>(), entry);
    };

    QQuickItem *entry = nullptr;
    openEntry(entry);
    QVERIFY(entry);
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QVERIFY(!entry->property("displayLabel").toString().isEmpty());
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             entry->property("displayLabel").toString());
    pressRenderedButton(entry);
    auto *dialog = window->findChild<QObject *>("indexEntryDialog");
    auto *accept = findItem("indexEntryAccept");
    auto *cancel = findItem("indexEntryCancel");
    QVERIFY(dialog && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                accept->hasActiveFocus());
    QCOMPARE(dialog->property("requestText").toString(), QString("Alpha"));
    auto *acceptAccessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(acceptAccessible && acceptAccessible->state().focused &&
            !acceptAccessible->state().disabled);
    QCOMPARE(acceptAccessible->text(QAccessible::Name),
             QString("Insert Alphabetical Index entry"));
    capture("classic-index-entry-cancel");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    openEntry(entry);
    QVERIFY(entry);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                accept->hasActiveFocus());
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::indexEntryFinished);
    capture("classic-index-entry-ready");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-index-entry-applied");
  }
  void classicPageNumberFieldWorkflow() {
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI page number field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertPageNumberField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("page-number-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertPageNumberField");
    QVERIFY(action && action->uno==".uno:InsertPageNumberField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->pageNumberFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto pageEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertPageNumberField");
    };
    capture("classic-page-number-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;pageEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Page Number Field"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertPageNumberField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));const auto fieldText=appliedParagraph.mid(baselineCursor,insertedLength);QVERIFY(!fieldText.isEmpty());for(const auto ch:fieldText)QVERIFY(ch.isDigit());QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-page-number-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);
    fieldAccessible=QAccessible::queryAccessibleInterface(fieldMenu);QVERIFY(fieldAccessible && !fieldAccessible->state().disabled);
    insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    pageEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-page-number-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    // Deferred popup dispatch belongs to the document epoch that opened it.
    document->forceActiveFocus();pressRenderedButton(fieldTool);pageEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->pageNumberFieldAvailable());
    pressRenderedButton(fieldTool);pageEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-page-number-field-readonly");
  }
  void classicPageCountFieldWorkflow() {
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI page count field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertPageCountField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("page-count-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertPageCountField");
    QVERIFY(action && action->uno==".uno:InsertPageCountField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->pageCountFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto pageEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",1);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertPageCountField");
    };
    capture("classic-page-count-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;pageEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Page Count"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertPageCountField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));const auto fieldText=appliedParagraph.mid(baselineCursor,insertedLength);QVERIFY(!fieldText.isEmpty());for(const auto ch:fieldText)QVERIFY(ch.isDigit());QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-page-count-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);
    fieldAccessible=QAccessible::queryAccessibleInterface(fieldMenu);QVERIFY(fieldAccessible && !fieldAccessible->state().disabled);
    insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    pageEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-page-count-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    // Deferred popup dispatch belongs to the document epoch that opened it.
    document->forceActiveFocus();pressRenderedButton(fieldTool);pageEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->pageCountFieldAvailable());
    pressRenderedButton(fieldTool);pageEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-page-count-field-readonly");
  }
  void classicFixedDateFieldWorkflow() {
    configure(0,1,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI fixed date field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertDateField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("fixed-date-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertFixedDateField");
    QVERIFY(action && action->uno==".uno:InsertDateField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->fixedDateFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto pageEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",3);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertFixedDateField");
    };
    capture("classic-fixed-date-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;pageEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Date (fixed)"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertFixedDateField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));const auto fieldText=appliedParagraph.mid(baselineCursor,insertedLength);QVERIFY(!fieldText.isEmpty());QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-fixed-date-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);
    fieldAccessible=QAccessible::queryAccessibleInterface(fieldMenu);QVERIFY(fieldAccessible && !fieldAccessible->state().disabled);
    insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    pageEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-fixed-date-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    // Deferred popup dispatch belongs to the document epoch that opened it.
    document->forceActiveFocus();pressRenderedButton(fieldTool);pageEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->fixedDateFieldAvailable());
    pressRenderedButton(fieldTool);pageEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-fixed-date-field-readonly");
  }
  void classicTitleFieldWorkflow() {
    configure(0,1,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI title field",source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    const QString expectedTitle=QStringLiteral("LibreOffice Modern Field Title 中文");
    QProcess fixtureMaker;fixtureMaker.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/make_title_field_fixture.py"),fixture,source,expectedTitle});
    QVERIFY(fixtureMaker.waitForFinished(10000));
    QVERIFY2(fixtureMaker.exitStatus()==QProcess::NormalExit && fixtureMaker.exitCode()==0,
             fixtureMaker.readAllStandardError().constData());
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](int from){for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r.value("commandName")==".uno:InsertTitleField")return r;}return QJsonObject();};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("title-field-failure");
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertTitleField");
    QVERIFY(action && action->uno==".uno:InsertTitleField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->titleFieldAvailable());
    const auto baselineParagraph=session->surroundingText();const auto baselineCursor=session->cursorPosition();
    QVERIFY(!baselineParagraph.isEmpty());QVERIFY(baselineCursor>=0 && baselineCursor<=baselineParagraph.size());
    auto *fieldTool=findItem("classic-reference-.uno:InsertFieldCtrl");QVERIFY(fieldTool && fieldTool->isEnabled());
    auto *fieldAccessible=QAccessible::queryAccessibleInterface(fieldTool);QVERIFY(fieldAccessible);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),QString("Field"));QVERIFY(!fieldAccessible->state().disabled);
    const auto titleEntry=[&](QQuickItem *&entry){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",7);
      entry=nullptr;QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-writer.insertTitleField");
    };
    capture("classic-title-field-toolbar");pressRenderedButton(fieldTool);
    QQuickItem *entry=nullptr;titleEntry(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    auto *menuList=findItem("classicMenuEntries");QVERIFY(menuList && menuList->hasActiveFocus());
    QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Title"));
    const auto count=results.size(),triggerCount=triggered.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(count).isEmpty(),10000);QCOMPARE(receipt(count).value("success"),QJsonValue(true));
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertTitleField"));
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QString appliedParagraph;QTRY_VERIFY((appliedParagraph=session->surroundingText()).size()>baselineParagraph.size());
    const auto insertedLength=appliedParagraph.size()-baselineParagraph.size();
    QCOMPARE(appliedParagraph.left(baselineCursor),baselineParagraph.left(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor+insertedLength),baselineParagraph.mid(baselineCursor));
    QCOMPARE(appliedParagraph.mid(baselineCursor,insertedLength),expectedTitle);
    QCOMPARE(session->cursorPosition(),baselineCursor+insertedLength);capture("classic-title-field-applied");
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_COMPARE(session->surroundingText(),baselineParagraph);QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    openInsert();auto *insertList=findItem("classicMenuEntries");QVERIFY(insertList);QQuickItem *fieldMenu=nullptr;
    for(int i=0;i<insertList->property("count").toInt() && !fieldMenu;++i){
      insertList->setProperty("currentIndex",i);QCoreApplication::processEvents();
      auto *candidate=insertList->property("currentItem").value<QQuickItem *>();
      if(candidate && candidate->objectName()=="classic-menu-entry-.uno:InsertFieldCtrl")fieldMenu=candidate;
    }
    QVERIFY(fieldMenu);insertList->forceActiveFocus();QTRY_VERIFY(insertList->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    titleEntry(entry);entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    const auto second=results.size();capture("classic-title-field-menu");pressRenderedButton(entry);
    QTRY_VERIFY_WITH_TIMEOUT(!receipt(second).isEmpty(),10000);QCOMPARE(receipt(second).value("success"),QJsonValue(true));
    QTRY_COMPARE(session->surroundingText(),appliedParagraph);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());

    document->forceActiveFocus();pressRenderedButton(fieldTool);titleEntry(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto beforeStale=triggered.size();const auto item=scriptVariant(entry->property("modelData"));
    QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,item)));
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTest::qWait(50);
    QCOMPARE(triggered.size(),beforeStale);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);

    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
      {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    QTRY_VERIFY(!action->enabled && !session->titleFieldAvailable());
    pressRenderedButton(fieldTool);titleEntry(entry);QVERIFY(!entry->isEnabled());entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QCOMPARE(bytes(readonly),readonlyBytes);QVERIFY(!session->dirty());
    capture("classic-title-field-readonly");
  }
  void classicBookmarkWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("toolbar-space") << QString("toolbar-space") << 1;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 2;
  }
  void classicBookmarkWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI bookmark "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered),
        finished(session.get(),&lm::DocumentSession::bookmarkInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("bookmark-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("bookmarkInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertBookmark");QVERIFY(action && action->uno==".uno:InsertBookmark" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->bookmarkInsertionAvailable());
    auto *button=findItem("tool-writer.insertBookmark");QVERIFY(button && button->isEnabled());
    auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
    revealStandardToolbarButton(button, bar);
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Bookmark..."));
    QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;
        QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    const auto openBookmarkMenu=[&](QQuickItem *&entry) {
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);
      entry=nullptr;
      for(int i=0;i<list->property("count").toInt() && !entry;++i){
        list->setProperty("currentIndex",i);QCoreApplication::processEvents();
        auto *candidate=list->property("currentItem").value<QQuickItem *>();
        if(candidate && candidate->objectName()=="classic-menu-entry-writer.insertBookmark")entry=candidate;
      }
      QVERIFY(entry);
    };
    capture("classic-bookmark-control-"+mode);const auto triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(button);
    else if(activation==1){button->forceActiveFocus();QTRY_VERIFY(button->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else {
      QQuickItem *entry=nullptr;openBookmarkMenu(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    auto *dialog=window->findChild<QObject *>("bookmarkInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertBookmark"));
    auto *nameField=findItem("bookmarkInsertionName");QVERIFY(nameField);QTRY_VERIFY(nameField->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(nameField);QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Bookmark name"));
    const auto name=QStringLiteral("UI_Bookmark_中文_")+mode;
    QGuiApplication::clipboard()->setText(name);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(nameField->property("text").toString(),name);capture("classic-bookmark-dialog-"+mode);
    auto count=finished.size();
    if(activation==0)pressRenderedButton(findItem("bookmarkInsertionAccept"));else QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY(finished.last()[2].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());capture("classic-bookmark-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if(activation==2){
      // The menu action is deferred until popup focus is restored. It must
      // retain the originating document identity instead of opening a
      // bookmark dialog against a document opened in between.
      document->forceActiveFocus();QQuickItem *entry=nullptr;openBookmarkMenu(entry);
      auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));
      session->open(QUrl::fromLocalFile(source),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      QTest::qWait(50);QCOMPARE(triggered.size(),old);QVERIFY(!dialog->property("visible").toBool());
      session->open(QUrl::fromLocalFile(target),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
      document->forceActiveFocus();QTRY_VERIFY(action->enabled);
    }

    // A duplicate stays in the dialog with an actionable error and cannot
    // dirty the clean saved document even though Core would auto-rename it.
    QVERIFY(commands->trigger("writer.insertBookmark"));QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(nameField->hasActiveFocus());QGuiApplication::clipboard()->setText(name);
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(nameField->property("text").toString(),name);
    count=finished.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY(!finished.last()[2].toBool());
    QTRY_VERIFY(dialog->property("visible").toBool() && dialog->property("problem").toString().contains("already exists"));
    QVERIFY(!session->dirty() && !session->bookmarkInsertionPending());capture("classic-bookmark-duplicate-"+mode);
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());

    if(activation==0){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QQuickItem *entry=nullptr;openBookmarkMenu(entry);QVERIFY(!entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-bookmark-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicBookmarkNavigationWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("fixtureName");
    QTest::addColumn<QString>("language");
    QTest::addColumn<bool>("keyboard");
    QTest::addColumn<QString>("firstConfirmation");
    QTest::newRow("range-mouse-en")
        << QString("range-mouse-en")
        << QString("bookmark range navigation.odt") << QString("en")
        << false << QString("exact");
    QTest::newRow("point-keyboard-zh")
        << QString("point-keyboard-zh")
        << QString("bookmark point navigation.odt") << QString("zh")
        << true << QString("observed-movement");
  }
  void classicBookmarkNavigationWorkflow() {
    QFETCH(QString, mode);
    QFETCH(QString, fixtureName);
    QFETCH(QString, language);
    QFETCH(bool, keyboard);
    QFETCH(QString, firstConfirmation);
    configure(0, 1, false, false, language);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath(fixtureName);
    const auto source = temporary.path() + "/UI bookmark navigation " +
                        mode + " 中文.odt";
    QVERIFY2(QFile::copy(fixture, source), qPrintable(fixture));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::bookmarkNavigationFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("bookmark-navigation-failure-" + mode);
      if (auto *dialog = window->findChild<QObject *>(
              "bookmarkInsertionDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QVERIFY(session->bookmarkCatalogueError().isEmpty());
    QTRY_VERIFY(session->bookmarkNavigationAvailable());
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.insertBookmark");
    auto *button = findItem("tool-writer.insertBookmark");
    auto *bar = findItem("classicStandardToolbar");
    QVERIFY(document && action && button && bar);
    QTRY_VERIFY(action->enabled && button->isEnabled());
    revealStandardToolbarButton(button, bar);
    if (keyboard) {
      button->forceActiveFocus();
      QTRY_VERIFY(button->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
    } else {
      pressRenderedButton(button);
    }

    auto *dialog = window->findChild<QObject *>("bookmarkInsertionDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *nameField = findItem("bookmarkInsertionName");
    auto *list = findItem("bookmarkCatalogueList");
    auto *goTo = findItem("bookmarkGoTo");
    QVERIFY(nameField && list && goTo);
    QTRY_VERIFY(nameField->hasActiveFocus());
    QTRY_COMPARE(list->property("count").toInt(), 3);
    QCOMPARE(list->property("currentIndex").toInt(), -1);
    QVERIFY(!goTo->isEnabled());
    QCOMPARE(dialog->property("requestCatalogueGeneration").toULongLong(),
             session->bookmarkCatalogueGeneration());
    auto *listAccessible = QAccessible::queryAccessibleInterface(list);
    auto *goToAccessible = QAccessible::queryAccessibleInterface(goTo);
    QVERIFY(listAccessible && goToAccessible);
    QCOMPARE(listAccessible->text(QAccessible::Name),
             language == "zh" ? QString::fromUtf8("书签")
                              : QString("Bookmarks"));
    QCOMPARE(goToAccessible->text(QAccessible::Name),
             language == "zh" ? QString::fromUtf8("转到所选书签")
                              : QString("Go to selected bookmark"));

    // The official dialog starts with no implicit first-row selection. Tab
    // reaches the catalogue; only an explicit row choice enables Go to.
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(list->hasActiveFocus());

    const auto middle = QStringLiteral("LM Middle 中文");
    auto *selectedEntry = findItem("bookmarkCatalogue-1");
    QVERIFY(selectedEntry);
    if (keyboard) {
      QTest::keyClick(window, Qt::Key_Home);
      QTest::keyClick(window, Qt::Key_Down);
    } else {
      QVERIFY(selectedEntry->isVisible() && selectedEntry->isEnabled());
      auto *entryAccessible =
          QAccessible::queryAccessibleInterface(selectedEntry);
      QVERIFY(entryAccessible);
      QCOMPARE(entryAccessible->text(QAccessible::Name), middle);
      pressRenderedButton(selectedEntry);
    }
    QTRY_COMPARE(dialog->property("selectedBookmarkName").toString(), middle);
    QTRY_VERIFY(selectedEntry->hasActiveFocus());
    QTRY_VERIFY(goTo->isEnabled());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(goTo->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(selectedEntry->hasActiveFocus());
    QTRY_VERIFY(list->hasActiveFocus());
    const auto navigate = [&](int page, const QString &expected,
                              bool exerciseBusyGuard = false) {
      const auto count = navigated.size();
#ifdef Q_OS_UNIX
      const auto helperPid = pid_t(session->engineProcessId());
      bool helperPaused = false;
      const auto resumeHelper = qScopeGuard([&] {
        if (helperPaused && session->engineProcessId() == helperPid)
          ::kill(helperPid, SIGCONT);
      });
      if (exerciseBusyGuard) {
        QVERIFY(helperPid > 0);
        QVERIFY(::kill(helperPid, SIGSTOP) == 0);
        helperPaused = true;
      }
#else
      exerciseBusyGuard = false;
#endif
      if (keyboard) {
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(goTo);
      }
      if (exerciseBusyGuard) {
        QTRY_VERIFY(dialog->property("navigationWaiting").toBool());
        QCOMPARE(dialog->property("pendingNavigationName").toString(),
                 middle);
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(dialog->property("selectedBookmarkName").toString(),
                 middle);
#ifdef Q_OS_UNIX
        QVERIFY(::kill(helperPid, SIGCONT) == 0);
        helperPaused = false;
#endif
      }
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), count + 1, 12000);
      QCOMPARE(navigated.last()[4].toString(), expected);
      QCOMPARE(navigated.last()[5].toInt(), page);
      QVERIFY2(navigated.last()[7].toString().isEmpty(),
               qPrintable(navigated.last()[7].toString()));
      QVERIFY(navigated.last()[6].toRectF().height() > 0);
      QTRY_VERIFY(dialog->property("visible").toBool());
      QVERIFY(!dialog->property("navigationWaiting").toBool());
      QVERIFY(dialog->property("pendingNavigationName").toString().isEmpty());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QCOMPARE(session->currentPhysicalPage(), page);
      auto *status = findItem("bookmarkNavigationStatus");
      QVERIFY(status && status->isVisible());
      const auto message = status->property("text").toString();
      QVERIFY(message.contains(QString::number(page)));
      if (language == "zh")
        QVERIFY(message.contains(QString::fromUtf8("第")));
      if (expected == "observed-movement")
        QVERIFY(language == "zh"
                    ? message.contains(QString::fromUtf8("无法确认当前位置的书签标识"))
                    : message.contains("exact bookmark identity is unavailable"));
      auto *statusAccessible = QAccessible::queryAccessibleInterface(status);
      QVERIFY(statusAccessible);
      QCOMPARE(statusAccessible->text(QAccessible::Name), message);
    };
    navigate(4, firstConfirmation, true);
    capture("classic-bookmark-navigation-middle-" + mode);

    // Home/End and Return exercise the actual list keyboard path independent
    // of how the dialog was opened. The official dialog stays open after Go to.
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End);
    QTRY_COMPARE(dialog->property("selectedBookmarkName").toString(),
                 QStringLiteral("LM Last % mark"));
    auto *lastEntry = findItem("bookmarkCatalogue-2");
    QVERIFY(lastEntry);
    QTRY_VERIFY(lastEntry->hasActiveFocus());
    const auto lastCount = navigated.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), lastCount + 1, 12000);
    QCOMPARE(navigated.last()[4].toString(), firstConfirmation);
    QCOMPARE(navigated.last()[5].toInt(), 8);
    QVERIFY(navigated.last()[7].toString().isEmpty());

    const auto repeatCount = navigated.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), repeatCount + 1, 12000);
    QCOMPARE(navigated.last()[4].toString(),
             firstConfirmation == "exact"
                 ? QString("exact") : QString("idempotent-unconfirmed"));
    QCOMPARE(navigated.last()[5].toInt(), 8);
    QVERIFY(!session->dirty());
    capture("classic-bookmark-navigation-repeat-" + mode);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    if (firstConfirmation == "exact") {
      QCOMPARE(session->selectedBookmarkName(), QStringLiteral("LM Last % mark"));
      QTest::keyClick(window, Qt::Key_Right);
      QTRY_VERIFY(session->selectedBookmarkName().isEmpty());
    } else {
      QVERIFY(session->selectedBookmarkName().isEmpty());
    }
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(source), original);
  }
  void classicBookmarkDeletionWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<QString>("language");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("mouse-en") << QString("mouse-en") << QString("en")
                               << false;
    QTest::newRow("keyboard-zh") << QString("keyboard-zh") << QString("zh")
                                  << true;
  }
  void classicBookmarkDeletionWorkflow() {
    QFETCH(QString, mode);
    QFETCH(QString, language);
    QFETCH(bool, keyboard);
    configure(0, 1, false, false, language);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("bookmark deletion.odt");
    const auto source = temporary.path() + "/UI bookmark delete " + mode +
                        " 中文.odt";
    QVERIFY2(QFile::copy(fixture, source), qPrintable(fixture));
    QFile sourceFile(source);
    QVERIFY(sourceFile.open(QIODevice::ReadOnly));
    const auto original = sourceFile.readAll();
    sourceFile.close();
    QSignalSpy deleted(session.get(),
                       &lm::DocumentSession::bookmarkDeletionFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("bookmark-delete-failure-" + mode);
      if (auto *dialog = window->findChild<QObject *>(
              "bookmarkInsertionDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(session->bookmarkDeletionAvailable());
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.insertBookmark");
    auto *button = findItem("tool-writer.insertBookmark");
    auto *bar = findItem("classicStandardToolbar");
    QVERIFY(document && action && button && bar);
    QTRY_VERIFY(action->enabled && button->isEnabled());
    revealStandardToolbarButton(button, bar);
    pressRenderedButton(button);

    auto *dialog = window->findChild<QObject *>("bookmarkInsertionDialog");
    auto *nameField = findItem("bookmarkInsertionName");
    auto *list = findItem("bookmarkCatalogueList");
    auto *goTo = findItem("bookmarkGoTo");
    auto *deleteButton = findItem("bookmarkDelete");
    auto *insert = findItem("bookmarkInsertionAccept");
    QVERIFY(dialog && nameField && list && goTo && deleteButton && insert);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_COMPARE(list->property("count").toInt(), 3);
    QVERIFY(!deleteButton->isEnabled());
    const auto target = QStringLiteral("LM Exact 中文 %");
    auto *first = findItem("bookmarkCatalogue-0");
    QVERIFY(first);
    if (keyboard) {
      QTRY_VERIFY(nameField->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Home);
    } else {
      pressRenderedButton(first);
    }
    QTRY_COMPARE(dialog->property("selectedBookmarkName").toString(), target);
    QTRY_VERIFY(deleteButton->isEnabled() && goTo->isEnabled());
    auto *deleteAccessible = QAccessible::queryAccessibleInterface(deleteButton);
    QVERIFY(deleteAccessible);
    QCOMPARE(deleteAccessible->text(QAccessible::Name),
             language == "zh" ? QString::fromUtf8("删除所选书签")
                              : QString("Delete selected bookmark"));
    const auto description = deleteAccessible->text(QAccessible::Description);
    QVERIFY(language == "zh"
                ? description.contains(QString::fromUtf8("不经确认"))
                : description.contains("without confirmation"));
    capture("classic-bookmark-delete-before-" + mode);

#ifdef Q_OS_UNIX
    const auto helperPid = pid_t(session->engineProcessId());
    QVERIFY(helperPid > 0 && ::kill(helperPid, SIGSTOP) == 0);
    bool helperPaused = true;
    const auto resumeHelper = qScopeGuard([&] {
      if (helperPaused && session->engineProcessId() == helperPid)
        ::kill(helperPid, SIGCONT);
    });
#endif
    if (keyboard) {
      first->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(goTo->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(deleteButton->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Space);
    } else {
      pressRenderedButton(deleteButton);
    }
#ifdef Q_OS_UNIX
    QTRY_VERIFY(dialog->property("deletionWaiting").toBool());
    QCOMPARE(dialog->property("pendingDeletionName").toString(), target);
    QVERIFY(!goTo->isEnabled() && !deleteButton->isEnabled() &&
            !insert->isEnabled());
    QVERIFY(::kill(helperPid, SIGCONT) == 0);
    helperPaused = false;
#endif
    QTRY_COMPARE_WITH_TIMEOUT(deleted.size(), 1, 12000);
    QVERIFY(deleted.last()[3].toBool());
    QVERIFY2(deleted.last()[4].toString().isEmpty(),
             qPrintable(deleted.last()[4].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(!dialog->property("deletionWaiting").toBool());
    QTRY_COMPARE(list->property("count").toInt(), 2);
    QVERIFY(!session->bookmarks().contains(target));
    QVERIFY(session->bookmarks().contains(
        QStringLiteral("LM Exact 中文 % extended")));
    QCOMPARE(dialog->property("requestCatalogueGeneration").toULongLong(),
             session->bookmarkCatalogueGeneration());
    QTRY_VERIFY(list->hasActiveFocus());
    auto *status = findItem("bookmarkNavigationStatus");
    QVERIFY(status && status->isVisible());
    const auto statusText = status->property("text").toString();
    QVERIFY(statusText.contains(target));
    QVERIFY(language == "zh" ? statusText.contains(QString::fromUtf8("已删除"))
                              : statusText.contains("Deleted"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-bookmark-delete-after-" + mode);

    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(!session->dirty());
    QFile after(source);
    QVERIFY(after.open(QIODevice::ReadOnly));
    QCOMPARE(after.readAll(), original);

    // Native read-only state disables the original Classic Bookmark entry,
    // so the mutation dialog and its Delete action cannot be reached.  Keep
    // navigation coverage in the typed bookmark-navigation workflow and prove
    // this visible entry exposes the disabled state to accessibility clients.
    const auto readonlyFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("readonly bookmark deletion.odt");
    const auto readonlySource = temporary.path() +
        "/UI bookmark delete readonly " + mode + " 中文.odt";
    QVERIFY2(QFile::copy(readonlyFixture, readonlySource),
             qPrintable(readonlyFixture));
    QFile readonlyFile(readonlySource);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyOriginal = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonlySource));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->bookmarks().size(), 3, 10000);
    QTRY_VERIFY(!action->enabled && !button->isEnabled());
    QVERIFY(!session->bookmarkDeletionAvailable());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(entryAccessible && entryAccessible->state().disabled);
    QVERIFY(!dialog->property("visible").toBool());
    QVERIFY(!session->deleteBookmark(
        target, session->bookmarkCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(!session->dirty() && !session->bookmarkDeletionPending());
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyOriginal);
  }
  void classicSectionWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<int>("activation");
    QTest::addColumn<QString>("language");
    QTest::newRow("menu-mouse-en") << QString("menu-mouse-en") << 0
                                    << QString("en");
    QTest::newRow("menu-return-zh") << QString("menu-return-zh") << 1
                                     << QString("zh");
  }
  void classicSectionWorkflow() {
    QFETCH(QString, mode); QFETCH(int, activation); QFETCH(QString, language);
    configure(0, activation, false, false, language);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = temporary.path() + "/UI section " + mode;
    const auto source = prefix + " source 中文.odt";
    const auto target = prefix + " owned 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved),
        triggered(commands.get(), &lm::CommandRegistry::triggered),
        finished(session.get(),
                 &lm::DocumentSession::sectionInsertionFinished),
        renamed(session.get(), &lm::DocumentSession::sectionRenameFinished),
        removed(session.get(), &lm::DocumentSession::sectionRemovalFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("section-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("sectionInsertionDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      if (auto *dialog = window->findChild<QObject *>("sectionRenameDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    auto *document = findItem("documentView"); QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    auto *action = commands->get("writer.insertSection");
    QVERIFY(action && action->uno == ".uno:InsertSection" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->sectionInsertionAvailable());
    const auto openEntry = [&](QQuickItem *&entry) {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      entry = nullptr;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-writer.insertSection")
          entry = candidate;
      }
      QVERIFY(entry);
      const auto item = scriptVariant(entry->property("modelData")).toMap();
      QCOMPARE(item.value("uno").toString(), QString(".uno:InsertSection"));
      QCOMPARE(item.value("order").toInt(), 9);
    };
    QQuickItem *entry = nullptr;
    openEntry(entry);
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    capture("classic-section-entry-" + mode);
    const auto triggerCount = triggered.size();
    if (activation == 0)
      pressRenderedButton(entry);
    else {
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
    }
    auto *dialog = window->findChild<QObject *>("sectionInsertionDialog");
    QVERIFY(dialog); QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.insertSection"));
    QCOMPARE(dialog->property("title").toString(),
             language == "zh" ? QStringLiteral("插入区域")
                                : QStringLiteral("Insert Section"));
    auto *nameField = findItem("sectionInsertionName"); QVERIFY(nameField);
    QTRY_VERIFY(nameField->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(nameField);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("区域名称")
                                : QStringLiteral("Section name"));
    const auto name = QStringLiteral("UI Section 中文 ") + mode;
    QGuiApplication::clipboard()->setText(name);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(nameField->property("text").toString(), name);
    auto *accept = findItem("sectionInsertionAccept"); QVERIFY(accept);
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("插入文档区域")
                                : QStringLiteral("Insert document section"));
    capture("classic-section-dialog-" + mode);
    const auto count = finished.size();
    if (activation == 0)
      pressRenderedButton(accept);
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(finished.last()[1].toString(), name);
    QCOMPARE(finished.last()[2].toString(), name);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-section-applied-" + mode);
    const auto saveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // Writer's original Format > Sections entry remains the only production
    // surface for this bounded v1. Mouse and keyboard activation must expose
    // the typed dialog, not the raw native command.
    auto *renameAction = commands->get("writer.editSections");
    QVERIFY(renameAction && renameAction->uno == ".uno:EditRegion" &&
            !renameAction->checkable && !renameAction->requiresValue);
    QTRY_VERIFY(renameAction->enabled && session->sectionRenameAvailable());
    const auto openRenameEntry = [&](QQuickItem *&renameEntry) {
      if (auto *top = findItem("classic-menu-4"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *format = nullptr;
        QTRY_VERIFY((format = findItem(
                         "classic-menu-entry-.uno:FormatMenu")) &&
                    format->isVisible());
        pressRenderedButton(format);
      }
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      renameEntry = nullptr;
      int renameIndex = -1;
      for (int i = 0; i < list->property("count").toInt() && renameIndex < 0;
           ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate =
            list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-writer.editSections")
          renameIndex = i;
      }
      QVERIFY(renameIndex >= 0);
      // currentIndex keeps the delegate alive, but Qt 6.11's offscreen
      // ListView does not always scroll the final delegate fully above the
      // popup footer.  Put the last command at the bottom of the actual
      // viewport before reacquiring and exercising the delegate: changing
      // contentY may recycle the previous currentItem synchronously.
      const auto bottomContentY = qMax(
          0.0, list->property("contentHeight").toDouble() - list->height());
      renameEntry = nullptr;
      list->setProperty("contentY", bottomContentY);
      list->setProperty("currentIndex", renameIndex);
      QCoreApplication::processEvents();
      QVERIFY(!window->grabWindow().isNull());
      QTRY_VERIFY((renameEntry =
                       list->property("currentItem").value<QQuickItem *>()) &&
                  renameEntry->objectName() ==
                      "classic-menu-entry-writer.editSections");
      QTRY_VERIFY(!list->property("moving").toBool());
      QTest::qWait(50);
      const auto item = scriptVariant(renameEntry->property("modelData")).toMap();
      QCOMPARE(item.value("uno").toString(), QString(".uno:EditRegion"));
      QCOMPARE(item.value("order").toInt(), 20);
    };
    QQuickItem *renameEntry = nullptr;
    openRenameEntry(renameEntry);
    auto *renameEntryAccessible =
        QAccessible::queryAccessibleInterface(renameEntry);
    QVERIFY(renameEntryAccessible && !renameEntryAccessible->state().disabled);
    capture("classic-section-rename-entry-" + mode);
    const auto renameTriggerCount = triggered.size();
    if (activation == 0) {
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      // ListView delegates use content coordinates. Qt 6.11's offscreen
      // mapToScene/accessibility rect does not subtract contentY for this
      // scrolled popup, so address the visible rendered center explicitly.
      const auto point = list->mapToScene(QPointF(
          renameEntry->x() + renameEntry->width() / 2,
          renameEntry->y() - list->property("contentY").toDouble() +
              renameEntry->height() / 2)).toPoint();
      QTest::mousePress(window, Qt::LeftButton, {}, point);
      QTest::qWait(30);
      QTest::mouseRelease(window, Qt::LeftButton, {}, point);
    } else {
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
    }
    QTRY_COMPARE(triggered.size(), renameTriggerCount + 1);
    auto *renameDialog =
        window->findChild<QObject *>("sectionRenameDialog");
    QVERIFY(renameDialog);
    QTRY_VERIFY(renameDialog->property("visible").toBool());
    QCOMPARE(triggered.last()[0].toString(), QString("writer.editSections"));
    QCOMPARE(renameDialog->property("title").toString(),
             language == "zh" ? QStringLiteral("区域")
                                : QStringLiteral("Sections"));
    auto *renameField = findItem("sectionRenameName"); QVERIFY(renameField);
    QTRY_VERIFY(renameField->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(renameField);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("新区域名称")
                                : QStringLiteral("New section name"));
    auto *renameExplanation = findItem("sectionRenameExplanation");
    QVERIFY(renameExplanation);
    QCOMPARE(
        renameExplanation->property("text").toString(),
        language == "zh"
            ? QStringLiteral(
                  "此受限工作流仅在 LibreOffice 报告文档恰好包含一个普通区域时，才会重命名或移除该区域。"
                  "移除区域后，其内容仍保留在文档中。"
                  "包含多个区域或不受支持区域配置的文档将保持不变。")
            : QStringLiteral(
                  "This bounded workflow renames or removes a section only "
                  "when LibreOffice reports exactly one ordinary section. "
                  "Removing the section keeps its content in the document. "
                  "Documents with multiple or unsupported section "
                  "configurations remain unchanged."));
    const auto renamedName = QStringLiteral("UI Renamed Section 中文 ") + mode;
    QGuiApplication::clipboard()->setText(renamedName);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(renameField->property("text").toString(), renamedName);
    auto *renameAccept = findItem("sectionRenameAccept"); QVERIFY(renameAccept);
    accessible = QAccessible::queryAccessibleInterface(renameAccept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("重命名文档区域")
                                : QStringLiteral("Rename document section"));
    capture("classic-section-rename-dialog-" + mode);
    const auto renameCount = renamed.size();
    if (activation == 0)
      pressRenderedButton(renameAccept);
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(renamed.size(), renameCount + 1, 20000);
    QVERIFY2(renamed.last()[3].toBool(),
             qPrintable(renamed.last()[4].toString()));
    QCOMPARE(renamed.last()[1].toString(), name);
    QCOMPARE(renamed.last()[2].toString(), renamedName);
    QTRY_VERIFY(!renameDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-section-renamed-" + mode);
    const auto renameSaveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), renameSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // Removal shares Writer's original Format > Sections entry.  The first
    // activation is a UI-only warning and Escape must leave native state and
    // history unchanged.  Only the second explicit activation may dispatch
    // the typed removal request.
    auto openRemovalDialog = [&] {
      QQuickItem *removeEntry = nullptr;
      openRenameEntry(removeEntry);
      const auto before = triggered.size();
      if (activation == 0) {
        auto *list = findItem("classicMenuEntries"); QVERIFY(list);
        const auto point = list->mapToScene(QPointF(
            removeEntry->x() + removeEntry->width() / 2,
            removeEntry->y() - list->property("contentY").toDouble() +
                removeEntry->height() / 2)).toPoint();
        QTest::mousePress(window, Qt::LeftButton, {}, point);
        QTest::qWait(30);
        QTest::mouseRelease(window, Qt::LeftButton, {}, point);
      } else {
        auto *list = findItem("classicMenuEntries"); QVERIFY(list);
        list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
      }
      QTRY_COMPARE(triggered.size(), before + 1);
      QCOMPARE(triggered.last()[0].toString(),
               QString("writer.editSections"));
      QTRY_VERIFY(renameDialog->property("visible").toBool());
    };
    openRemovalDialog();
    auto *removeButton = findItem("sectionRemoveButton"); QVERIFY(removeButton);
    auto *removeConfirmation = findItem("sectionRemoveConfirmation");
    QVERIFY(removeConfirmation);
    QVERIFY(!removeConfirmation->isVisible());
    QCOMPARE(removeButton->property("text").toString(),
             language == "zh" ? QStringLiteral("移除")
                                : QStringLiteral("Remove"));
    accessible = QAccessible::queryAccessibleInterface(removeButton);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("移除文档区域")
                                : QStringLiteral("Remove document section"));
    QCOMPARE(accessible->text(QAccessible::Description),
             language == "zh"
                 ? QStringLiteral("准备移除文档中唯一的区域，同时保留其中的内容")
                 : QStringLiteral(
                       "Prepare to remove the document's only section while "
                       "retaining its content"));
    if (activation == 1) {
      QVERIFY(renameField->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(removeButton->hasActiveFocus());
    }
    const auto removalCount = removed.size();
    if (activation == 0)
      pressRenderedButton(removeButton);
    else {
      removeButton->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    }
    QTRY_VERIFY(removeConfirmation->isVisible());
    QCOMPARE(removed.size(), removalCount);
    QVERIFY(!session->dirty() && !session->sectionRemovalPending());
    QCOMPARE(removeConfirmation->property("text").toString(),
             language == "zh"
                 ? QStringLiteral(
                       "移除区域后，其内容仍保留在文档中。选择“应用移除”以继续。")
                 : QStringLiteral(
                       "Removing the section keeps its content in the "
                       "document. Choose Apply removal to continue."));
    QCOMPARE(removeButton->property("text").toString(),
             language == "zh" ? QStringLiteral("应用移除")
                                : QStringLiteral("Apply removal"));
    accessible = QAccessible::queryAccessibleInterface(removeButton);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             language == "zh" ? QStringLiteral("应用区域移除")
                                : QStringLiteral("Apply section removal"));
    QCOMPARE(accessible->text(QAccessible::Description),
             language == "zh" ? QStringLiteral("移除区域结构并保留其中的内容")
                                : QStringLiteral(
                                      "Remove the section wrapper and retain "
                                      "its content"));
    capture("classic-section-remove-confirmation-" + mode);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!renameDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(removed.size(), removalCount);
    QVERIFY(!session->dirty() && !session->sectionRemovalPending());

    openRemovalDialog();
    removeButton = findItem("sectionRemoveButton"); QVERIFY(removeButton);
    if (activation == 1) {
      QVERIFY(renameField->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Tab);
      QTRY_VERIFY(removeButton->hasActiveFocus());
    }
    if (activation == 0)
      pressRenderedButton(removeButton);
    else {
      removeButton->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    }
    QTRY_VERIFY(removeConfirmation->isVisible());
    if (activation == 0)
      pressRenderedButton(removeButton);
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(removed.size(), removalCount + 1, 20000);
    QVERIFY2(removed.last()[1].toBool(),
             qPrintable(removed.last()[2].toString()));
    QTRY_VERIFY(!renameDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!renameAction->enabled &&
                !session->sectionRemovalAvailable());
    capture("classic-section-removed-" + mode);
    const auto removeSaveCount = saved.size(); session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), removeSaveCount + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    if (activation == 1) {
      // Deferred menu dispatch remains bound to the document epoch that
      // opened the popup; a later document cannot inherit the action.
      document->forceActiveFocus(); openEntry(entry);
      auto *chrome = findItem("classicChrome"); QVERIFY(chrome);
      const auto before = triggered.size();
      const auto item = scriptVariant(entry->property("modelData"));
      QVERIFY(QMetaObject::invokeMethod(chrome, "activate",
                                        Q_ARG(QVariant, item)));
      session->open(QUrl::fromLocalFile(source), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      QTest::qWait(50); QCOMPARE(triggered.size(), before);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      document->forceActiveFocus();
    } else {
      const auto readonly = prefix + " readonly.odt";
      QProcess copy;
      copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                  "--readonly-copy", target, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_VERIFY(!action->enabled);
      QTRY_VERIFY(!renameAction->enabled);
      openEntry(entry); QVERIFY(entry); QVERIFY(!entry->isEnabled());
      entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list = findItem("classicMenuEntries"); QVERIFY(list);
      list->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      // A disabled entry intentionally leaves the Insert popup open. Close it
      // before exercising Format > Sections; otherwise the first Format click
      // only dismisses the existing popup and a recycled ListView delegate can
      // leave the test holding a stale QQuickItem pointer.
      auto *menu = window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(menu);
      QVERIFY(QMetaObject::invokeMethod(menu, "close"));
      QTRY_VERIFY(!menu->property("visible").toBool());
      entry = nullptr;
      renameEntry = nullptr;
      openRenameEntry(renameEntry); QVERIFY(renameEntry);
      QVERIFY(!renameEntry->isEnabled());
      renameEntryAccessible = QAccessible::queryAccessibleInterface(renameEntry);
      QVERIFY(renameEntryAccessible && renameEntryAccessible->state().disabled);
      auto *renameList = findItem("classicMenuEntries"); QVERIFY(renameList);
      renameList->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Return);
      QVERIFY(!renameDialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-section-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicHyperlinkWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::addColumn<bool>("selected");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0 << false;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1 << false;
    QTest::newRow("ctrl-k-selected") << QString("ctrl-k-selected") << 2 << true;
  }
  void classicHyperlinkWorkflow() {
    QFETCH(QString,mode);QFETCH(int,activation);QFETCH(bool,selected);
    configure(0,activation,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI hyperlink "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered),
        finished(session.get(),&lm::DocumentSession::hyperlinkInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("hyperlink-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("hyperlinkInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      if(auto *dialog=window->findChild<QObject *>("hyperlinkOpenDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    if(selected){QTest::keyClick(window,Qt::Key_End);QTest::keyClick(window,Qt::Key_Home,Qt::ShiftModifier);QTRY_VERIFY(session->textSelectionValid());}
    auto *action=commands->get("writer.insertHyperlink");QVERIFY(action && action->uno==".uno:HyperlinkDialog" && action->shortcut=="Ctrl+K");
    QTRY_VERIFY(action->enabled && session->hyperlinkInsertionAvailable());
    auto *button=findItem("tool-writer.insertHyperlink");QVERIFY(button && button->isEnabled());
    auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
    revealStandardToolbarButton(button, bar);
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Hyperlink..."));
    QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else{pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;
        QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    const auto openHyperlinkMenu=[&](QQuickItem *&entry){
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);entry=nullptr;
      for(int i=0;i<list->property("count").toInt() && !entry;++i){list->setProperty("currentIndex",i);QCoreApplication::processEvents();auto *candidate=list->property("currentItem").value<QQuickItem *>();if(candidate && candidate->objectName()=="classic-menu-entry-writer.insertHyperlink")entry=candidate;}
      QVERIFY(entry);
    };
    capture("classic-hyperlink-control-"+mode);const auto triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(button);
    else if(activation==1){QQuickItem *entry=nullptr;openHyperlinkMenu(entry);auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}
    else{document->forceActiveFocus();QTest::keyClick(window,Qt::Key_K,Qt::ControlModifier);}
    auto *dialog=window->findChild<QObject *>("hyperlinkInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertHyperlink"));
    auto *textField=findItem("hyperlinkInsertionText"),*urlField=findItem("hyperlinkInsertionUrl");QVERIFY(textField && urlField);
    accessible=QAccessible::queryAccessibleInterface(textField);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Hyperlink text"));
    auto *urlAccessible=QAccessible::queryAccessibleInterface(urlField);QVERIFY(urlAccessible);QCOMPARE(urlAccessible->text(QAccessible::Name),QString("Hyperlink URL"));
    QString display;
    if(selected){
      display=session->hyperlinkSelectionText();QVERIFY(!display.isEmpty());QCOMPARE(textField->property("text").toString(),display);QVERIFY(textField->property("readOnly").toBool());QTRY_VERIFY(urlField->hasActiveFocus());
    }else{
      display=QStringLiteral("UI Link 中文 ")+mode;QTRY_VERIFY(textField->hasActiveFocus());QGuiApplication::clipboard()->setText(display);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(textField->property("text").toString(),display);
      QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(urlField->hasActiveFocus());
    }
    const auto url=QString("https://example.com/ui/")+mode;
    QGuiApplication::clipboard()->setText(url);QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(urlField->property("text").toString(),url);capture("classic-hyperlink-dialog-"+mode);
    const auto count=finished.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY2(finished.last()[4].toBool(),qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());capture("classic-hyperlink-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QSignalSpy found(session.get(),&lm::DocumentSession::findFinished),
        openRequested(session.get(),&lm::DocumentSession::hyperlinkOpenRequested),
        openFinished(session.get(),&lm::DocumentSession::hyperlinkOpenFinished);
    if(!selected){
      QVERIFY(session->findLiteral(display,false,true,session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(),1,10000);QVERIFY(found.last()[2].toBool());
    }
    DesignExternalUrlCapture openedUrls;
    QDesktopServices::setUrlHandler("https",&openedUrls,"capture");
    auto resetUrlHandler=qScopeGuard([]{QDesktopServices::unsetUrlHandler("https");});
    if(activation==0){
      auto *view=qobject_cast<lm::ModernDocumentView *>(document);QVERIFY(view);
      const auto linkRect=found.last()[4].toRectF();
      const auto itemRect=view->documentRectToItem(linkRect);
      QTRY_VERIFY(itemRect.intersects(QRectF(0,0,view->width(),view->height())));
      const auto point=view->mapToScene(itemRect.center()).toPoint();
      QTest::mouseClick(window,Qt::LeftButton,Qt::ControlModifier,point);
    }else{
      QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    }
    QTRY_COMPARE_WITH_TIMEOUT(openRequested.size(),1,10000);
    auto *openDialog=window->findChild<QObject *>("hyperlinkOpenDialog");QVERIFY(openDialog);
    QTRY_VERIFY(openDialog->property("visible").toBool());
    auto *openUrl=findItem("hyperlinkOpenUrl"),*openAccept=findItem("hyperlinkOpenAccept"),
        *openCancel=findItem("hyperlinkOpenCancel");
    QVERIFY(openUrl && openAccept && openCancel);
    QCOMPARE(openUrl->property("text").toString(),url);QTRY_VERIFY(openCancel->hasActiveFocus());
    auto *openUrlAccessible=QAccessible::queryAccessibleInterface(openUrl);QVERIFY(openUrlAccessible);
    QCOMPARE(openUrlAccessible->text(QAccessible::Name),QString("Link address"));
    auto *openAcceptAccessible=QAccessible::queryAccessibleInterface(openAccept);QVERIFY(openAcceptAccessible);
    QCOMPARE(openAcceptAccessible->text(QAccessible::Name),QString("Open link in default browser"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(openDialog->property("title").toString(),
                 QString::fromUtf8("打开链接"));
    QTRY_COMPARE(openAccept->property("text").toString(),
                 QString::fromUtf8("打开"));
    QCOMPARE(QAccessible::queryAccessibleInterface(openUrl)
                 ->text(QAccessible::Name),
             QString::fromUtf8("链接地址"));
    QCOMPARE(QAccessible::queryAccessibleInterface(openAccept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("在默认浏览器中打开链接"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(openDialog->property("title").toString(),
                 QString("Open Link"));
    QTRY_COMPARE(openAccept->property("text").toString(), QString("Open"));
    capture("classic-hyperlink-open-confirmation-"+mode);
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!openDialog->property("visible").toBool());
    QTRY_COMPARE(openFinished.size(),1);QVERIFY(!openFinished.last()[3].toBool());
    QVERIFY(openedUrls.urls.isEmpty() && !session->dirty());QTRY_VERIFY(document->hasActiveFocus());

    QVERIFY(session->requestHyperlinkOpenAtCursor(session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(openRequested.size(),2,10000);
    QTRY_VERIFY(openDialog->property("visible").toBool());
    pressRenderedButton(openAccept);
    QTRY_COMPARE(openedUrls.urls.size(),1);QCOMPARE(openedUrls.urls.first(),QUrl(url));
    QTRY_COMPARE(openFinished.size(),2);QVERIFY(openFinished.last()[3].toBool());
    QTRY_VERIFY(!openDialog->property("visible").toBool());
    QVERIFY(!session->dirty());QTRY_VERIFY(document->hasActiveFocus());
    if(activation==0){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto readonlyBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QQuickItem *entry=nullptr;openHyperlinkMenu(entry);QVERIFY(!entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);capture("classic-hyperlink-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicReferenceWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1;
  }
  void classicReferenceWorkflow() {
    QFETCH(QString,mode);QFETCH(int,activation);
    configure(0,activation,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI reference "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered),
        bookmark(session.get(),&lm::DocumentSession::bookmarkInsertionFinished),
        finished(session.get(),&lm::DocumentSession::referenceInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("reference-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("referenceInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    const auto name=QStringLiteral("UI_Reference_Target_中文_")+mode;
    QTRY_VERIFY(session->bookmarkInsertionAvailable());
    QVERIFY(session->insertBookmark(name,session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(bookmark.size(),1,10000);QVERIFY(bookmark.last()[2].toBool());
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    auto *action=commands->get("writer.insertReference");QVERIFY(action && action->uno==".uno:InsertReferenceField" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->referenceInsertionAvailable());
    auto *button=findItem("tool-writer.insertReference");QVERIFY(button && button->isEnabled());
    auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
    for(int i=0;i<50 && (button->mapToScene(QPointF()).x()<0 || button->mapToScene(QPointF(button->width(),0)).x()>window->width());++i){
      const auto scene=bar->mapToScene(QPointF(bar->width()/2,bar->height()/2));
      const int direction=button->mapToScene(QPointF()).x()<0?120:-120;
      QWheelEvent wheel(scene,window->mapToGlobal(scene.toPoint()),QPoint(),QPoint(direction,0),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
      QGuiApplication::sendEvent(window,&wheel);QTRY_VERIFY(!bar->property("moving").toBool());
    }
    QVERIFY(button->mapToScene(QPointF()).x()>=0 && button->mapToScene(QPointF(button->width(),0)).x()<=window->width());
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Cross-reference..."));
    QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else{pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;
        QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    capture("classic-reference-control-"+mode);const auto triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(button);
    else{
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);QQuickItem *entry=nullptr;
      for(int i=0;i<list->property("count").toInt() && !entry;++i){list->setProperty("currentIndex",i);QCoreApplication::processEvents();auto *candidate=list->property("currentItem").value<QQuickItem *>();if(candidate && candidate->objectName()=="classic-menu-entry-writer.insertReference")entry=candidate;}
      QVERIFY(entry && entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    auto *dialog=window->findChild<QObject *>("referenceInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertReference"));
    auto *field=findItem("referenceInsertionTarget");QVERIFY(field);QTRY_VERIFY(field->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(field);QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Cross-reference bookmark"));
    QGuiApplication::clipboard()->setText(name);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(field->property("text").toString(),name);
    capture("classic-reference-dialog-"+mode);const auto count=finished.size();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,10000);QVERIFY2(finished.last()[3].toBool(),qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());capture("classic-reference-applied-"+mode);
    if(activation==0){
      n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QVERIFY(!commands->trigger("writer.insertReference"));QVERIFY(!dialog->property("visible").toBool());QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
      capture("classic-reference-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicSpecialCharacterWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1;
  }
  void classicSpecialCharacterWorkflow() {
    QFETCH(QString, mode);
    QFETCH(int, activation);
    configure(0, activation, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("text case validation.odt");
    const auto prefix = temporary.path() + "/UI special character " + mode;
    const auto source = prefix + " source 中文.odt";
    const auto target = prefix + " owned 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::specialCharacterFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("special-character-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("specialCharacterDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Right);
    QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(session->specialCharacterAvailable());
    auto *action = commands->get("writer.insertSpecialCharacter");
    QVERIFY(action && action->uno == ".uno:InsertSymbol" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled);
    auto *button = findItem("tool-writer.insertSpecialCharacter");
    auto *bar = findItem("classicStandardToolbar");
    QVERIFY(button && bar && button->isEnabled());
    revealStandardToolbarButton(button, bar);
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Symbol"));

    const auto openInsert = [&] {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
    };
    const auto openSpecialMenu = [&](QQuickItem *&entry) {
      openInsert();
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      entry = nullptr;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate =
            list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() ==
                             "classic-menu-entry-writer.insertSpecialCharacter")
          entry = candidate;
      }
      QVERIFY(entry);
    };
    capture("classic-special-character-control-" + mode);
    const auto triggerCount = triggered.size();
    if (activation == 0) {
      pressRenderedButton(button);
    } else {
      QQuickItem *entry = nullptr;
      openSpecialMenu(entry);
      auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      QVERIFY(!entry->property("displayLabel").toString().isEmpty());
      QCOMPARE(entryAccessible->text(QAccessible::Name),
               entry->property("displayLabel").toString());
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    }
    auto *dialog = window->findChild<QObject *>("specialCharacterDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.insertSpecialCharacter"));
    auto *field = findItem("specialCharacterText");
    auto *font = findItem("specialCharacterFont");
    QVERIFY(field && font);
    QTRY_VERIFY(field->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(field);
    QVERIFY(accessible && accessible->state().focused);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Special characters"));
    auto *fontAccessible = QAccessible::queryAccessibleInterface(font);
    QVERIFY(fontAccessible);
    QCOMPARE(fontAccessible->text(QAccessible::Name),
             QString("Special-character font"));
    pressRenderedButton(findItem("specialCharacterQuick-0"));
    pressRenderedButton(findItem("specialCharacterQuick-1"));
    QTRY_COMPARE(field->property("text").toString(), QString("Ω✓"));
    QTRY_VERIFY(field->hasActiveFocus());
    capture("classic-special-character-dialog-" + mode);
    const auto resultCount = finished.size();
    if (activation == 0)
      pressRenderedButton(findItem("specialCharacterAccept"));
    else
      QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), resultCount + 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    const QString expected = "MiΩ✓XeD 中文 LinkText SUF";
    QTRY_COMPARE(session->surroundingText(), expected);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-special-character-applied-" + mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(session->surroundingText(), QString("MiXeD 中文 LinkText SUF"));
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(session->surroundingText(), expected);
    auto count = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(session->surroundingText(), expected);
    QVERIFY(!session->dirty());

    // A dialog is tied to the document epoch and native text generation.
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->specialCharacterAvailable() && action->enabled);
    QVERIFY(commands->trigger("writer.insertSpecialCharacter"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(!session->dirty());

    if (activation == 0) {
      const auto readonly = prefix + " readonly.odt";
      QProcess copy;
      copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                     "/verify_table_insertion.py"),
                  "--readonly-copy", target, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_VERIFY(!action->enabled && !button->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible && accessible->state().disabled);
      QQuickItem *entry = nullptr;
      openSpecialMenu(entry);
      QVERIFY(!entry->isEnabled());
      auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-special-character-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicTableOfContentsWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("insert-menu-mouse") << QString("menu-mouse") << false;
    QTest::newRow("insert-menu-keyboard") << QString("menu-keyboard") << true;
  }
  void classicTableOfContentsWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc " + mode + " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("tableOfContentsDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    auto *action = commands->get("writer.insertTableOfContents");
    QVERIFY(action && action->uno == ".uno:InsertMultiIndex" &&
            !action->checkable && !action->requiresValue && action->enabled);

    const auto openInsert = [&] {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem("classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
    };
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate =
            list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openTocMenu = [&](QQuickItem *&entry) {
      openInsert();
      auto *submenu = findCurrentEntry("classic-menu-entry-.uno:IndexesMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTRY_VERIFY(list->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
      entry = nullptr;
      QTRY_VERIFY((entry = findItem(
                       "classic-menu-entry-writer.insertTableOfContents")) &&
                  entry->isVisible());
    };
    const auto activateEntry = [&](QQuickItem *entry) {
      if (!keyboard) {
        pressRenderedButton(entry);
        return;
      }
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    };

    QQuickItem *entry = nullptr;
    openTocMenu(entry);
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QVERIFY(!entry->property("displayLabel").toString().isEmpty());
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             entry->property("displayLabel").toString());
    const auto triggerCount = triggered.size();
    activateEntry(entry);
    auto *dialog = window->findChild<QObject *>("tableOfContentsDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.insertTableOfContents"));
    auto *accept = findItem("tableOfContentsAccept");
    QVERIFY(accept && accept->isEnabled());
    QTRY_VERIFY(accept->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Insert default table of contents"));
    capture("classic-table-of-contents-dialog-cancel-" + mode);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty() && finished.isEmpty());

    openTocMenu(entry);
    activateEntry(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(accept->hasActiveFocus());
    capture("classic-table-of-contents-dialog-" + mode);
    if (keyboard)
      QTest::keyClick(window, Qt::Key_Space);
    else
      pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-table-of-contents-applied-" + mode);

    if (!keyboard) {
      const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                                .dir().filePath(
                                    "readonly table of contents.odt");
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_VERIFY(!action->enabled && !session->tableOfContentsAvailable());
      openTocMenu(entry);
      QVERIFY(!entry->isEnabled());
      entryAccessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(entryAccessible && entryAccessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicTableOfContentsUpdateWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("update-menu-mouse") << QString("menu-mouse") << false;
    QTest::newRow("update-menu-keyboard") << QString("menu-keyboard") << true;
  }
  void classicTableOfContentsUpdateWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc update " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-update-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);

    auto *action = commands->get("writer.updateTableOfContents");
    QTRY_VERIFY(action && action->uno == ".uno:UpdateCurIndex" &&
                action->enabled &&
                session->tableOfContentsUpdateAvailable());
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::tableOfContentsUpdateFinished);
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openUpdateMenu = [&](QQuickItem *&entry) {
      if (auto *top = findItem("classic-menu-8"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *tools = nullptr;
        QTRY_VERIFY((tools = findItem(
                         "classic-menu-entry-.uno:ToolsMenu")) &&
                    tools->isVisible());
        pressRenderedButton(tools);
      }
      auto *submenu = findCurrentEntry("classic-menu-entry-.uno:UpdateMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      entry = nullptr;
      QTRY_VERIFY((entry = findCurrentEntry(
                       "classic-menu-entry-writer.updateTableOfContents")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    openUpdateMenu(entry);
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Update Index"));
    capture("classic-table-of-contents-update-" + mode);
    const auto triggerCount = triggered.size();
    if (keyboard) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.updateTableOfContents"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    if (!keyboard) {
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly = temporary.path() + "/UI readonly toc update.odt";
      QProcess copy;
      copy.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
           "--readonly-copy", source, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY(!action->enabled &&
                  !session->tableOfContentsUpdateAvailable());
      openUpdateMenu(entry);
      QVERIFY(!entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-update-readonly");
    }
  }
  void classicFieldUpdateWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<int>("activation");
    QTest::newRow("update-fields-menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("update-fields-menu-keyboard")
        << QString("menu-keyboard") << 1;
    QTest::newRow("update-fields-f9") << QString("shortcut") << 2;
  }
  void classicFieldUpdateWorkflow() {
    QFETCH(QString, mode);
    QFETCH(int, activation);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("field update validation.odt");
    const auto source = temporary.path() + "/UI fields " + mode + ".odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("field-update-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QVERIFY(!session->dirty());

    auto *action = commands->get("writer.updateFields");
    QTRY_VERIFY(action && action->uno == ".uno:UpdateFields" &&
                action->shortcut == "F9" && action->enabled &&
                session->fieldsUpdateAvailable());
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::fieldsUpdateFinished);
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openUpdateMenu = [&](QQuickItem *&entry) {
      if (auto *top = findItem("classic-menu-8"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *tools = nullptr;
        QTRY_VERIFY((tools = findItem(
                         "classic-menu-entry-.uno:ToolsMenu")) &&
                    tools->isVisible());
        pressRenderedButton(tools);
      }
      auto *submenu = findCurrentEntry("classic-menu-entry-.uno:UpdateMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      entry = nullptr;
      QTRY_VERIFY((entry = findCurrentEntry(
                       "classic-menu-entry-writer.updateFields")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    if (activation != 2) {
      openUpdateMenu(entry);
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && !accessible->state().disabled);
      QCOMPARE(accessible->text(QAccessible::Name), QString("Fields"));
      capture("classic-field-update-" + mode);
      if (activation == 1) {
        auto *list = findItem("classicMenuEntries");
        QVERIFY(list);
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(entry);
      }
    } else {
      capture("classic-field-update-shortcut");
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_F9);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[1].toBool(),
             qPrintable(finished.last()[2].toString()));
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.updateFields"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    if (activation == 0) {
      QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                                .dir().filePath("readonly field update.odt");
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QTRY_VERIFY(!action->enabled && !session->fieldsUpdateAvailable());
      openUpdateMenu(entry);
      QVERIFY(!entry->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-field-update-readonly");
    }
  }
  void classicTableOfContentsEditWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("toc-edit-context-mouse") << QString("mouse") << false;
    QTest::newRow("toc-edit-context-keyboard") << QString("keyboard") << true;
  }
  void classicTableOfContentsEditWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc edit " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-edit-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>(
              "tableOfContentsEditDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    auto *action = commands->get("writer.editTableOfContents");
    QTRY_VERIFY(action && action->enabled &&
                session->tableOfContentsEditAvailable());
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::tableOfContentsEditFinished);

    const auto openContextMenu = [&] {
      document->forceActiveFocus();
      if (keyboard) {
        QTest::keyClick(window, Qt::Key_Menu);
      } else {
        const auto caret =
            document->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
        QVERIFY(!caret.isEmpty());
        const auto point = document->mapToScene(
            caret.center() + QPointF(8, 0)).toPoint();
        QTest::mouseClick(window, Qt::RightButton, {}, point);
      }
    };
    openContextMenu();
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-writer.editTableOfContents")) &&
                entry->isVisible() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             QString("Edit Table of Contents..."));
    if (keyboard) {
      entry->forceActiveFocus();
      QTRY_VERIFY(entry->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }

    auto *dialog = window->findChild<QObject *>(
        "tableOfContentsEditDialog");
    auto *title = window->findChild<QQuickItem *>(
        "tableOfContentsEditTitle");
    auto *accept = window->findChild<QQuickItem *>(
        "tableOfContentsEditAccept");
    QVERIFY(dialog && title && accept);
    QTRY_VERIFY(dialog->property("visible").toBool() && title->hasActiveFocus());
    auto *titleAccessible = QAccessible::queryAccessibleInterface(title);
    QVERIFY(titleAccessible);
    QCOMPARE(titleAccessible->text(QAccessible::Name),
             QString("Table of contents title"));
    QCOMPARE(titleAccessible->text(QAccessible::Description),
             QString("Enter a new title for the current table of contents"));
    if (!keyboard) {
      configure(0, 0, false, false, "zh");
      QTRY_COMPARE(dialog->property("title").toString(), QString("编辑目录"));
      QTRY_COMPARE(titleAccessible->text(QAccessible::Name),
                   QString("目录标题"));
      QTRY_COMPARE(titleAccessible->text(QAccessible::Description),
                   QString("为当前目录输入新标题"));
      configure(0, 0, false, false, "en");
      QTRY_COMPARE(dialog->property("title").toString(),
                   QString("Edit Table of Contents"));
      QTRY_COMPARE(titleAccessible->text(QAccessible::Name),
                   QString("Table of contents title"));
    }
    title->setProperty("text", QString("UI Example Contents 中文"));
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-table-of-contents-edit-dialog-" + mode);
    if (keyboard)
      QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    else
      pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.editTableOfContents"));
    QTRY_VERIFY(!dialog->property("visible").toBool() &&
                document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-table-of-contents-edit-applied-" + mode);

    if (!keyboard) {
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly = temporary.path() + "/UI readonly toc edit.odt";
      QProcess copy;
      copy.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
           "--readonly-copy", source, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY(!action->enabled &&
                  !session->tableOfContentsEditAvailable());
      QTest::keyClick(window, Qt::Key_Menu);
      QTRY_VERIFY(window->findChild<QObject *>("classicReferenceMenu")
                      ->property("visible").toBool());
      QTRY_VERIFY(!(entry = findItem(
                        "classic-menu-entry-writer.editTableOfContents")) ||
                  !entry->isVisible());
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-edit-readonly");
    }
  }
  void classicTableOfContentsRemovalWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("toc-context-mouse") << QString("mouse") << false;
    QTest::newRow("toc-context-keyboard") << QString("keyboard") << true;
  }
  void classicTableOfContentsRemovalWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("table of contents validation.odt");
    const auto source = temporary.path() + "/UI toc removal " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-of-contents-removal-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->tableOfContentsAvailable());
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::tableOfContentsFinished);
    QVERIFY(session->insertTableOfContents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 15000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    auto *action = commands->get("writer.removeTableOfContents");
    QTRY_VERIFY(action && action->enabled &&
                session->tableOfContentsRemovalAvailable());
    if (!keyboard) {
      configure(0, 0, false, false, "zh");
      QVERIFY(!session->removeTableOfContents(
          session->documentEpoch(), session->textContextGeneration() - 1));
      QVERIFY(session->error().contains(QStringLiteral("删除目录需要当前可写目录")));
      QVERIFY(!session->dirty());
      configure(0, 0, false, false, "en");
    }
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::tableOfContentsRemovalFinished);

    const auto openContextMenu = [&] {
      document->forceActiveFocus();
      if (keyboard) {
        QTest::keyClick(window, Qt::Key_Menu);
      } else {
        const auto caret =
            document->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
        QVERIFY(!caret.isEmpty());
        const auto point = document->mapToScene(
            caret.center() + QPointF(8, 0)).toPoint();
        QTest::mouseClick(window, Qt::RightButton, {}, point);
      }
    };
    openContextMenu();
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-writer.removeTableOfContents")) &&
                entry->isVisible() && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Delete Table of Contents"));
    capture("classic-table-of-contents-removal-" + mode);
    if (keyboard) {
      entry->forceActiveFocus();
      QTRY_VERIFY(entry->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 15000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.removeTableOfContents"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!action->enabled &&
                !session->tableOfContentsRemovalAvailable());

    if (!keyboard) {
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      QTRY_VERIFY(session->dirty());
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto readonly =
          temporary.path() + "/UI readonly toc removal.odt";
      QProcess copy;
      copy.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
           "--readonly-copy", source, readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
      const auto readonlyBytes = bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      document->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      QTRY_VERIFY(!action->enabled &&
                  !session->tableOfContentsRemovalAvailable());
      QTest::keyClick(window, Qt::Key_Menu);
      QTRY_VERIFY(window->findChild<QObject *>("classicReferenceMenu")
                      ->property("visible").toBool());
      QTRY_VERIFY(!(entry = findItem(
                        "classic-menu-entry-writer.removeTableOfContents")) ||
                  !entry->isVisible());
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-table-of-contents-removal-readonly");
    }
  }
  void classicFormulaObjectWorkflow_data() {
    QTest::addColumn<QString>("mode");
    QTest::addColumn<bool>("keyboard");
    QTest::newRow("object-menu-mouse") << QString("menu-mouse") << false;
    QTest::newRow("object-menu-keyboard") << QString("menu-keyboard") << true;
  }
  void classicFormulaObjectWorkflow() {
    QFETCH(QString, mode);
    QFETCH(bool, keyboard);
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI formula " + mode +
                        " source.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::formulaObjectFinished);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("formula-object-failure-" + mode);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (session->ready()) {
        session->key(LOK_KEYEVENT_KEYINPUT, 0, 1281);
        QTest::qWait(100);
      }
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(session->formulaObjectAvailable());
    auto *action = commands->get("writer.insertFormulaObject");
    QVERIFY(action && action->uno == ".uno:InsertObjectStarMath" &&
            !action->checkable && !action->requiresValue && action->enabled);

    const auto openInsert = [&] {
      if (auto *top = findItem("classic-menu-3"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *insert = nullptr;
        QTRY_VERIFY((insert = findItem(
                         "classic-menu-entry-.uno:InsertMenu")) &&
                    insert->isVisible());
        pressRenderedButton(insert);
      }
    };
    const auto findEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openFormulaMenu = [&](QQuickItem *&entry) {
      openInsert();
      auto *objectMenu = findEntry("classic-menu-entry-.uno:ObjectMenu");
      QVERIFY(objectMenu && objectMenu->isVisible() &&
              objectMenu->isEnabled());
      if (keyboard) {
        auto *list = findItem("classicMenuEntries");
        QVERIFY(list);
        list->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_Return);
      } else {
        pressRenderedButton(objectMenu);
      }
      entry = nullptr;
      QTRY_VERIFY((entry = findItem(
                       "classic-menu-entry-writer.insertFormulaObject")) &&
                  entry->isVisible());
    };

    QQuickItem *entry = nullptr;
    openFormulaMenu(entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Formula Object..."));
    capture("classic-formula-object-entry-" + mode);
    const auto triggerCount = triggered.size();
    if (keyboard) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
    } else {
      pressRenderedButton(entry);
    }
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[2].toBool(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.insertFormulaObject"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-formula-object-inserted-" + mode);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1281);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(), 10000);
    QTRY_VERIFY(session->formulaObjectAvailable());

    if (!keyboard) {
      const auto readonly =
          QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
              .dir().filePath("readonly text case.odt");
      const auto readonlyBytes = bytes(readonly);
      QVERIFY(!readonlyBytes.isEmpty());
      session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
      QVERIFY(!action->enabled && !session->formulaObjectAvailable());
      openFormulaMenu(entry);
      QVERIFY(entry);
      QVERIFY(!entry->isEnabled());
      accessible = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(accessible && accessible->state().disabled);
      auto *list = findItem("classicMenuEntries");
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QVERIFY(!session->dirty());
      QCOMPARE(bytes(readonly), readonlyBytes);
      capture("classic-formula-object-readonly");
    }
    QCOMPARE(bytes(source), original);
  }
  void classicCommentWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar-mouse") << 0;
    QTest::newRow("insert-menu-return") << QString("insert-menu-return") << 1;
  }
  void classicCommentWorkflow() {
    QFETCH(QString,mode);QFETCH(int,activation);
    configure(0,activation,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI comment "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered),
        finished(session.get(),&lm::DocumentSession::commentInsertionFinished);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("comment-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      if(auto *dialog=window->findChild<QObject *>("commentInsertionDialog"))QMetaObject::invokeMethod(dialog,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    auto *action=commands->get("writer.insertComment");QVERIFY(action && action->uno==".uno:InsertAnnotation" && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->commentInsertionAvailable());
    auto *button=findItem("tool-writer.insertComment");QVERIFY(button && button->isEnabled());
    QAccessibleInterface *accessible=nullptr;
    if(activation==0){
      QVERIFY(button->mapToScene(QPointF()).x()>=0 && button->mapToScene(QPointF(button->width(),0)).x()<=window->width());
      accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Comment"));
      QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    }
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else{pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    capture("classic-comment-control-"+mode);const auto triggerCount=triggered.size();
    if(activation==0)pressRenderedButton(button);
    else{
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);QQuickItem *entry=nullptr;
      for(int i=0;i<list->property("count").toInt() && !entry;++i){list->setProperty("currentIndex",i);QCoreApplication::processEvents();auto *candidate=list->property("currentItem").value<QQuickItem *>();if(candidate && candidate->objectName()=="classic-menu-entry-writer.insertComment")entry=candidate;}
      QVERIFY(entry && entry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);
      list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    auto *dialog=window->findChild<QObject *>("commentInsertionDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),QString("writer.insertComment"));
    auto *text=findItem("commentInsertionText"),*author=findItem("commentInsertionAuthor");QVERIFY(text && author);QTRY_VERIFY(text->hasActiveFocus());
    accessible=QAccessible::queryAccessibleInterface(text);QVERIFY(accessible && accessible->state().focused);QCOMPARE(accessible->text(QAccessible::Name),QString("Comment text"));
    auto *authorAccessible=QAccessible::queryAccessibleInterface(author);QVERIFY(authorAccessible);QCOMPARE(authorAccessible->text(QAccessible::Name),QString("Comment author"));
    const auto body=QStringLiteral("UI comment 中文 ")+mode;
    QGuiApplication::clipboard()->setText(body);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(text->property("text").toString(),body);
    QTest::keyClick(window,Qt::Key_Tab);QTRY_VERIFY(author->hasActiveFocus());
    const auto name=QStringLiteral("UI Author 中文");QGuiApplication::clipboard()->setText(name);QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTRY_COMPARE(author->property("text").toString(),name);
    capture("classic-comment-dialog-"+mode);const auto count=finished.size();const auto paintedBefore=session->paintedTiles();pressRenderedButton(findItem("commentInsertionAccept"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(),count+1,12000);QVERIFY2(finished.last()[4].toBool(),qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->paintedTiles()>paintedBefore && session->pendingTileCount()==0,10000);
    capture("classic-comment-applied-"+mode);
    auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),1,10000);
    window->setProperty("inspectorOpen",false);QQuickItem *sidebar=nullptr;
    auto *commentsDeck=findItem("classicSidebarRail-CommentsDeck");
    QVERIFY(commentsDeck && commentsDeck->isVisible() && commentsDeck->isEnabled());
    pressRenderedButton(commentsDeck);
    QTRY_VERIFY((sidebar=findItem("classicSidebar")) && sidebar->isVisible());
    QCOMPARE(sidebar->property("deck").toInt(),4);
    const auto commentId=session->comments().first().toMap().value("id").toString();QVERIFY(!commentId.isEmpty());
    QQuickItem *commentButton=nullptr;QTRY_VERIFY((commentButton=findItem("classicComment-"+commentId)) && commentButton->isVisible() && commentButton->isEnabled());
    accessible=QAccessible::queryAccessibleInterface(commentButton);QVERIFY(accessible && !accessible->state().disabled);
    QVERIFY(accessible->text(QAccessible::Name).contains(name) && accessible->text(QAccessible::Name).contains(body));
    capture("classic-comment-list-"+mode);QSignalSpy navigated(session.get(),&lm::DocumentSession::commentNavigationFinished);
    // Saving preserves the insertion in Writer's Undo history. Wait for the
    // native state callback before taking the navigation invariant baseline;
    // otherwise a late enabled callback can be mistaken for navigation work.
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTRY_VERIFY(!commands->get("edit.redo")->enabled);
    const bool undoBefore=commands->get("edit.undo")->enabled,redoBefore=commands->get("edit.redo")->enabled;
    if(activation==0)pressRenderedButton(commentButton);
    else{commentButton->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY2(navigated.last()[4].toString().isEmpty(),qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(document->hasActiveFocus());QVERIFY(!session->dirty());QCOMPARE(commands->get("edit.undo")->enabled,undoBefore);QCOMPARE(commands->get("edit.redo")->enabled,redoBefore);
    capture("classic-comment-navigated-"+mode);
    auto *deleteAction=commands->get("writer.deleteComment");QVERIFY(deleteAction && deleteAction->uno==".uno:DeleteComment" && !deleteAction->checkable && !deleteAction->requiresValue);
    QTRY_VERIFY(deleteAction->enabled && session->commentDeletionAvailable() && session->selectedCommentId()==commentId);
    QQuickItem *deleteButton=nullptr;QTRY_VERIFY((deleteButton=findItem("classicCommentDelete-"+commentId)) && deleteButton->isVisible() && deleteButton->isEnabled());
    auto *deleteAccessible=QAccessible::queryAccessibleInterface(deleteButton);QVERIFY(deleteAccessible && !deleteAccessible->state().disabled);
    QVERIFY(deleteAccessible->text(QAccessible::Name).contains(name) && deleteAccessible->text(QAccessible::Name).contains(body));
    QSignalSpy deleted(session.get(),&lm::DocumentSession::commentDeletionFinished);const auto deleteTriggerCount=triggered.size();
    if(activation==0)pressRenderedButton(deleteButton);
    else{
      pressRenderedButton(findItem("classic-menu-1"));
      auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(chrome && popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);int commentsIndex=-1;
      const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:EditCommentsMenu"){commentsIndex=i;break;}
      QVERIFY(commentsIndex>=0);list->setProperty("currentIndex",commentsIndex);QQuickItem *commentsMenu=nullptr;
      QTRY_VERIFY((commentsMenu=list->property("currentItem").value<QQuickItem *>()) && commentsMenu->objectName()=="classic-menu-entry-.uno:EditCommentsMenu");
      QVERIFY(commentsMenu->isEnabled());list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Comment"));
      list=findItem("classicMenuEntries");QVERIFY(list);int deleteIndex=-1;
      const auto commentItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<commentItems.size();++i)if(commentItems[i].toMap().value("registryId").toString()=="writer.deleteComment"){deleteIndex=i;break;}
      QVERIFY(deleteIndex>=0);list->setProperty("currentIndex",deleteIndex);QQuickItem *deleteEntry=nullptr;
      QTRY_VERIFY((deleteEntry=list->property("currentItem").value<QQuickItem *>()) && deleteEntry->objectName()=="classic-menu-entry-writer.deleteComment");
      QVERIFY(deleteEntry && deleteEntry->isEnabled());auto *entryAccessible=QAccessible::queryAccessibleInterface(deleteEntry);QVERIFY(entryAccessible && !entryAccessible->state().disabled);QCOMPARE(entryAccessible->text(QAccessible::Name),QString("Delete Comment"));
      list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(deleted.size(),1,12000);QVERIFY2(deleted.last()[3].toBool(),qPrintable(deleted.last()[4].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),0,10000);QVERIFY(session->dirty() && !session->dirtyStateUnknown());QVERIFY(!deleteAction->enabled);
    QTRY_VERIFY(document->hasActiveFocus());QCOMPARE(triggered.size(),deleteTriggerCount+(activation==1?1:0));
    if(activation==1)QCOMPARE(triggered.last()[0].toString(),QString("writer.deleteComment"));
    capture("classic-comment-deleted-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),1,10000);QTRY_VERIFY(!session->dirty());
    if(activation==0){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);
      QTRY_COMPARE_WITH_TIMEOUT(session->comments().size(),1,10000);const auto readonlyId=session->comments().first().toMap().value("id").toString();
      QTRY_VERIFY((commentButton=findItem("classicComment-"+readonlyId)) && commentButton->isVisible() && commentButton->isEnabled());
      navigated.clear();pressRenderedButton(commentButton);QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY(navigated.last()[4].toString().isEmpty());QVERIFY(!session->dirty());
      QTRY_VERIFY((deleteButton=findItem("classicCommentDelete-"+readonlyId)) && deleteButton->isVisible() && !deleteButton->isEnabled());
      deleteAccessible=QAccessible::queryAccessibleInterface(deleteButton);QVERIFY(deleteAccessible && deleteAccessible->state().disabled);
      QVERIFY(!commands->get("writer.deleteComment")->enabled && !session->commentDeletionAvailable());
      QTRY_VERIFY(!action->enabled && !button->isEnabled());accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible && accessible->state().disabled);
      QVERIFY(!commands->trigger("writer.insertComment"));QVERIFY(!dialog->property("visible").toBool());QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);capture("classic-comment-readonly");
    }
    QCOMPARE(bytes(source),original);
  }
  void classicRedlineWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("menuDecision");
    QTest::newRow("sidebar-accept-mouse") << true << false;
    QTest::newRow("classic-reject-keyboard") << false << true;
  }
  void classicFormattingMarksWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() +
        "/UI formatting marks source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::formattingMarksFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("formatting-marks-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *bar = findItem("classicStandardToolbar");
    auto *button = findItem("tool-view.formattingMarks");
    auto *action = commands->get("view.formattingMarks");
    QVERIFY(document && bar && button && action);
    QVERIFY(action->uno == ".uno:ControlCodes" &&
            action->shortcut == "Ctrl+F10" && action->checkable);
    QTRY_VERIFY(action->stateObserved && action->enabled && button->isEnabled() &&
                session->formattingMarksAvailable());
    revealStandardToolbarButton(button, bar);
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Formatting Marks"));
    const bool initial = session->formattingMarksVisible();
    QCOMPARE(button->property("checked").toBool(), initial);
    QCOMPARE(accessible->state().checked, initial);

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    const auto toolbarFinished = finished.size();
    const auto toolbarTriggered = triggered.size();
    capture("classic-formatting-marks-hidden");
    pressRenderedButton(button);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), toolbarFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), !initial);
    QTRY_COMPARE(button->property("checked").toBool(), !initial);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(), toolbarTriggered + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("view.formattingMarks"));
    capture("classic-formatting-marks-shown");

    pressRenderedButton(findItem("classic-menu-2"));
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("View"));
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    int actionIndex = -1;
    const auto viewItems =
        scriptVariant(chrome->property("currentItems")).toList();
    for (int i = 0; i < viewItems.size(); ++i)
      if (viewItems[i].toMap().value("registryId").toString() ==
          "view.formattingMarks") {
        actionIndex = i;
        break;
      }
    QVERIFY(actionIndex >= 0);
    list->setProperty("currentIndex", actionIndex);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-view.formattingMarks");
    QVERIFY(entry->isEnabled());
    QCOMPARE(entry->property("checked").toBool(), !initial);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->state().checked, !initial);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Formatting Marks"));
    const auto menuFinished = finished.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), menuFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), initial);
    QTRY_VERIFY(document->hasActiveFocus());

    const auto shortcutFinished = finished.size();
    QTest::keyClick(window, Qt::Key_F10, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), !initial);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());
  }
  void classicSpellOnlineWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        "/UI automatic spellcheck source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"),
                        source));
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::spellcheckFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("automatic-spellcheck-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, i), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openTools = [&] {
      pressRenderedButton(findItem("classic-menu-8"));
      auto *chrome = findItem("classicChrome");
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      QTRY_VERIFY(popup && popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Tools"));
    };
    const auto spellEntry = [&] {
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.spellOnline"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.spellOnline");
    QVERIFY(document && action);
    QVERIFY(action->uno == ".uno:SpellOnline" &&
            action->shortcut == "Shift+F7" && action->checkable &&
            !action->requiresValue);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    openTools();
    auto *entry = spellEntry();
    QVERIFY(entry);
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Auto Spellcheck"));

    if (!session->spellcheckDictionaryAvailable()) {
      // The general Design Lab suite intentionally has no private dictionary.
      // Keep the official slot visible, but fail closed before dispatch.
      QVERIFY(!action->enabled && !session->spellcheckAvailable());
      QVERIFY(!entry->isEnabled() && accessible->state().disabled);
      const auto triggerCount = triggered.size();
      entry->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTest::keyClick(window, Qt::Key_Space);
      QCOMPARE(triggered.size(), triggerCount);
      QVERIFY(!session->dirty());
      return;
    }

    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckKnown() &&
                                 session->spellcheckAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    const bool initial = session->spellcheckEnabled();
    QCOMPARE(entry->property("checked").toBool(), initial);
    QCOMPARE(accessible->state().checked, initial);
    const auto mouseFinished = finished.size();
    const auto mouseTriggered = triggered.size();
    capture("classic-automatic-spellcheck-menu");
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinished + 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_COMPARE(session->spellcheckEnabled(), !initial);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(), mouseTriggered + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.spellOnline"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    openTools();
    entry = spellEntry();
    QVERIFY(entry && entry->isEnabled());
    QCOMPARE(entry->property("checked").toBool(), !initial);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    const auto keyboardFinished = finished.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), keyboardFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->spellcheckEnabled(), initial);
    QTRY_VERIFY(document->hasActiveFocus());

    const auto shortcutFinished = finished.size();
    QTest::keyClick(window, Qt::Key_F7, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->spellcheckEnabled(), !initial);
    QVERIFY(!session->dirty());
    capture("classic-automatic-spellcheck-toggled");

    const auto readonly = temporary.path() +
        "/UI automatic spellcheck readonly 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly spelling validation.odt"), readonly));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckAvailable() && action->enabled,
                             10000);
    openTools();
    entry = spellEntry();
    QVERIFY(entry && entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    const auto readonlyFinished = finished.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), readonlyFinished + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty() && !session->dirty());
    capture("classic-automatic-spellcheck-readonly");
  }
  void classicSpellingDialogWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        "/UI spelling correction source 中文.odt";
    const auto pristine = temporary.path() +
        "/UI spelling correction keyboard.odt";
    const auto readonly = temporary.path() +
        "/UI spelling correction readonly.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("spelling suggestions validation.odt"),
                        source));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("spelling suggestions validation.odt"),
                        pristine));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly spelling validation.odt"), readonly));
    QSignalSpy prepared(
        session.get(), &lm::DocumentSession::spellingDialogPrepared),
        applied(session.get(),
                &lm::DocumentSession::spellingSuggestionApplied),
        triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("spelling-dialog-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("spellingDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, i), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem("classic-menu-8"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.spellingGrammar"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckDictionaryAvailable() &&
                                 session->spellingDialogAvailable(),
                             10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.spellingGrammar");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:SpellingAndGrammarDialog" &&
            action->shortcut == "F7" && action->arguments.isEmpty() &&
            !action->checkable && !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QVERIFY(accessible->text(QAccessible::Name).startsWith("Spelling"));
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.spellingGrammar"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("spellingDialog");
    auto *change = findItem("spellingChange");
    auto *close = findItem("spellingClose");
    auto *suggestions = findItem("spellingSuggestions");
    auto *sentence = findItem("spellingErrorSentence");
    QVERIFY(dialog && change && close && suggestions && sentence);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(suggestions->hasActiveFocus());
    QVERIFY(suggestions->property("count").toInt() > 1);
    QCOMPARE(suggestions->property("currentIndex").toInt(), 0);
    QCOMPARE(dialog->property("suggestion").toString(), QString("the"));
    QVERIFY(sentence->property("source").toString().startsWith(
        QStringLiteral("data:image/png;base64,")));
    accessible = QAccessible::queryAccessibleInterface(suggestions);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->text(QAccessible::Name) ==
                QString("Suggested corrections"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(suggestions)
                     ->text(QAccessible::Name),
                 QString("建议的更正"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(suggestions)
                     ->text(QAccessible::Name),
                 QString("Suggested corrections"));
    accessible = QAccessible::queryAccessibleInterface(sentence);
    QVERIFY(accessible &&
            accessible->text(QAccessible::Name) ==
                QString("Sentence containing the spelling error"));
    capture("classic-spelling-dialog");
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(suggestions->property("currentIndex").toInt(), 1);
    QCOMPARE(dialog->property("suggestion").toString(), QString("eh"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(change->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(change);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled &&
            accessible->text(QAccessible::Name).contains("eh"));
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 20000);
    QVERIFY2(applied.last()[3].toBool(),
             qPrintable(applied.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    session->open(QUrl::fromLocalFile(pristine), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->spellingDialogAvailable(),
                             30000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(suggestions->hasActiveFocus());
    auto *secondSuggestion = findItem("spellingSuggestion-1");
    QVERIFY(secondSuggestion && secondSuggestion->isVisible());
    pressRenderedButton(secondSuggestion);
    QCOMPARE(suggestions->property("currentIndex").toInt(), 1);
    QCOMPARE(dialog->property("suggestion").toString(), QString("eh"));
    close->forceActiveFocus();
    accessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    document->forceActiveFocus();
    const auto shortcutTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_F7);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), shortcutTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 3, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QMetaObject::invokeMethod(dialog, "close");
    QTRY_VERIFY(document->hasActiveFocus());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->spellingDialogAvailable() &&
                                 !action->enabled,
                             10000);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto readonlyTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::keyClick(window, Qt::Key_F7);
    QCOMPARE(triggered.size(), readonlyTriggerCount);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    capture("classic-spelling-dialog-readonly");
  }
  void classicThesaurusWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() +
        "/UI thesaurus source 中文.odt";
    const auto shortcutSource = temporary.path() +
        "/UI thesaurus shortcut 中文.odt";
    const auto readonly = temporary.path() +
        "/UI thesaurus readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("thesaurus validation.odt"),
                        source));
    QVERIFY(QFile::copy(fixtureDir.filePath("thesaurus validation.odt"),
                        shortcutSource));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly thesaurus validation.odt"), readonly));
    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::thesaurusPrepared),
        applied(session.get(),
                &lm::DocumentSession::thesaurusAlternativeApplied),
        triggered(commands.get(), &lm::CommandRegistry::triggered),
        saved(session.get(), &lm::DocumentSession::saved);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("thesaurus-dialog-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("thesaurusDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, i), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem("classic-menu-8"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.thesaurus"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(session->spellcheckDictionaryAvailable() &&
                                 session->thesaurusAvailable(),
                             10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.thesaurus");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:ThesaurusDialog" &&
            action->shortcut == "Ctrl+F7" && action->arguments.isEmpty() &&
            !action->checkable && !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->text(QAccessible::Name).startsWith("Thesaurus"));
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.thesaurus"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("thesaurusDialog");
    auto *alternatives = findItem("thesaurusAlternatives");
    auto *currentWord = findItem("thesaurusCurrentWord");
    auto *language = findItem("thesaurusLanguage");
    auto *replace = findItem("thesaurusReplace");
    QVERIFY(dialog && alternatives && currentWord && language && replace);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(alternatives->hasActiveFocus());
    QVERIFY(alternatives->property("count").toInt() > 3);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 0);
    QCOMPARE(currentWord->property("text").toString(), QString("fast"));
    QCOMPARE(language->property("text").toString(), QString("English (USA)"));
    accessible = QAccessible::queryAccessibleInterface(alternatives);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->text(QAccessible::Name) ==
                QString("Thesaurus alternatives"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(alternatives)
                     ->text(QAccessible::Name),
                 QString("同义词替代项"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(QAccessible::queryAccessibleInterface(alternatives)
                     ->text(QAccessible::Name),
                 QString("Thesaurus alternatives"));
    capture("classic-thesaurus-dialog");

    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 1);
    QTest::keyClick(window, Qt::Key_Home);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 0);
    auto *firstAlternative = findItem("thesaurusAlternative-0");
    QVERIFY(firstAlternative && firstAlternative->isVisible());
    pressRenderedButton(firstAlternative);
    QCOMPARE(alternatives->property("currentIndex").toInt(), 0);
    replace->forceActiveFocus();
    accessible = QAccessible::queryAccessibleInterface(replace);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled &&
            accessible->text(QAccessible::Name) ==
                QString("Replace with selected alternative"));
    pressRenderedButton(replace);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 20000);
    QVERIFY2(applied.last()[3].toBool(),
             qPrintable(applied.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_spelling_correction.py"),
                  source, QStringLiteral("fast"),
                  QStringLiteral("accelerated")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    session->open(QUrl::fromLocalFile(shortcutSource), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->thesaurusAvailable(),
                             30000);
    document->forceActiveFocus();
    const auto shortcutTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_F7, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), shortcutTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 30000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->thesaurusAvailable() &&
                                 !action->enabled,
                             10000);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto readonlyTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::keyClick(window, Qt::Key_F7, Qt::ControlModifier);
    QCOMPARE(triggered.size(), readonlyTriggerCount);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    capture("classic-thesaurus-readonly");
  }
  void classicFormatPaintbrushEntryWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() +
        "/UI clone formatting source 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::formatPaintbrushStateFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("clone-formatting-entry-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *bar = findItem("classicStandardToolbar");
    auto *button = findItem("tool-writer.formatPaintbrush");
    auto *action = commands->get("writer.formatPaintbrush");
    QVERIFY(document && bar && button && action);
    QVERIFY(action->uno == ".uno:FormatPaintbrush" && action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(action->stateObserved && action->enabled &&
                                 button->isEnabled() &&
                                 session->formatPaintbrushAvailable(),
                             10000);
    revealStandardToolbarButton(button, bar);
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable &&
            !accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Clone Formatting"));

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    auto count = finished.size();
    pressRenderedButton(button);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_VERIFY(session->formatPaintbrushActive() &&
                button->property("checked").toBool());
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.formatPaintbrush"));
    QVERIFY(document->hasActiveFocus() && !session->dirty());
    capture("classic-clone-formatting-active");

    button->forceActiveFocus();
    QTRY_VERIFY(button->hasActiveFocus());
    count = finished.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
    QTRY_VERIFY(!session->formatPaintbrushActive() &&
                !button->property("checked").toBool());

    pressRenderedButton(findItem("classic-menu-4"));
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Format"));
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    int actionIndex = -1;
    const auto items = scriptVariant(chrome->property("currentItems")).toList();
    for (int i = 0; i < items.size(); ++i)
      if (items[i].toMap().value("registryId").toString() ==
          "writer.formatPaintbrush") {
        actionIndex = i;
        break;
      }
    QVERIFY(actionIndex >= 0);
    list->setProperty("currentIndex", actionIndex);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-writer.formatPaintbrush");
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Clone Formatting"));
    count = finished.size();
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
    QTRY_VERIFY(session->formatPaintbrushActive());
    QTRY_VERIFY(!popup->property("visible").toBool() &&
                document->hasActiveFocus());
    QVERIFY(!session->dirty());
    QVERIFY(session->setFormatPaintbrushActive(
        false, false, session->documentEpoch()));
    QTRY_VERIFY(!session->formatPaintbrushActive());
  }
  void classicTrackChangesToolbarStructure() {
    configure(0, 0, false, false, "en");
    window->resize(3000, 900);
    window->setProperty("designMode", true);
    window->setProperty("designScenario", 8);
    auto *chrome = findItem("classicChrome");
    auto *standard = findItem("classicStandardToolbar");
    auto *toggle = findItem("classic-reference-.uno:TrackChangesBar");
    QVERIFY(chrome && standard && toggle);
    auto restoreToolbarState = qScopeGuard([&] {
      chrome->setProperty("trackChangesToolbarVisible", false);
      window->resize(1440, 900);
    });
    const auto bandHeight = chrome->property("bandHeight").toReal();
    QVERIFY(!chrome->property("trackChangesToolbarVisible").toBool());
    auto *changes = findItem("classicTrackChangesToolbar");
    QVERIFY(changes && !changes->isVisible() && changes->height() == 0);
    // configure() changes density synchronously, while ColumnLayout applies
    // the new three-band implicit height on its next polish pass.
    QTRY_VERIFY(qFuzzyCompare(chrome->height(), 3 * bandHeight));
    const auto closedHeight = chrome->height();
    revealStandardToolbarButton(toggle, standard);
    QTRY_VERIFY(toggle->isVisible() && toggle->isEnabled());
    QVERIFY(!toggle->property("checked").toBool());
    auto *accessible = QAccessible::queryAccessibleInterface(toggle);
    QVERIFY(accessible && accessible->state().checkable &&
            !accessible->state().checked &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Track Changes Functions"));

    // The production ToolBox button toggles the official fourth toolbar row.
    pressRenderedButton(toggle);
    QTRY_VERIFY(chrome->property("trackChangesToolbarVisible").toBool());
    QTRY_VERIFY(changes->isVisible() && changes->height() == bandHeight);
    // In the complete matrix an earlier popup may leave a pending polish;
    // the row state changes synchronously, while the parent implicit-height
    // propagation is queued for the next layout pass.
    QTRY_VERIFY(qFuzzyCompare(chrome->height(), closedHeight + bandHeight));
    QVERIFY(toggle->property("checked").toBool());
    accessible = QAccessible::queryAccessibleInterface(toggle);
    QVERIFY(accessible && accessible->state().checked);
    QCOMPARE(toolbarSequence("classicTrackChangesToolbar"),
             QStringList({".uno:ShowTrackedChanges", ".uno:TrackChanges", "|",
                          ".uno:PreviousTrackedChange", ".uno:NextTrackedChange",
                          ".uno:AcceptTrackedChange", ".uno:RejectTrackedChange",
                          ".uno:AcceptAllTrackedChanges", ".uno:RejectAllTrackedChanges",
                          ".uno:AcceptTrackedChangeToNext",
                          ".uno:RejectTrackedChangeToNext",
                          ".uno:AcceptTrackedChanges", "|",
                          ".uno:InsertAnnotation", ".uno:CommentChangeTracking", "|",
                          ".uno:ProtectTraceChangeMode", ".uno:CompareDocuments",
                          ".uno:MergeDocuments"}));
    checkToolbarGroups("classicTrackChangesToolbar",
                       {".uno:TrackChanges", ".uno:AcceptTrackedChanges",
                        ".uno:CommentChangeTracking"});
    checkChangesIcons();
    for (const auto &uno : {".uno:TrackChanges", ".uno:AcceptTrackedChanges",
                            ".uno:CommentChangeTracking",
                            ".uno:ProtectTraceChangeMode", ".uno:CompareDocuments",
                            ".uno:MergeDocuments"}) {
      auto *button = findItem(QString("classic-reference-") + uno);
      QVERIFY(button && !button->isEnabled());
      auto *iface = QAccessible::queryAccessibleInterface(button);
      QVERIFY(iface && iface->state().disabled);
      QVERIFY(iface->text(QAccessible::Name).contains("not implemented"));
    }
    window->resize(1440, 900);
    capture("classic-track-changes-toolbar-open");
    configure(0, 1, true, false, "en");
    checkChangesIcons();
    capture("classic-track-changes-toolbar-dark-standard");

    // Return mirrors VCL ToolBox keyboard activation and closes the row.
    configure(0, 0, false, false, "en");
    window->resize(3000, 900);
    revealStandardToolbarButton(toggle, standard);
    toggle->forceActiveFocus();
    QTRY_VERIFY(toggle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!chrome->property("trackChangesToolbarVisible").toBool());
    QTRY_VERIFY(!changes->isVisible() && changes->height() == 0);
    QTRY_VERIFY(qFuzzyCompare(chrome->height(), closedHeight));

    // At phone width the same official toggle remains reachable from the
    // Standard ToolBox overflow; opening the fourth row must not depend on a
    // hidden delegate or a test-only property.
    chrome->forceActiveFocus();
    QTRY_VERIFY(chrome->hasActiveFocus());
    window->resize(390, 760);
    QQuickItem *standardOverflow = nullptr;
    QTRY_VERIFY((standardOverflow = findItem("classicStandardOverflow")) &&
                standardOverflow->isVisible());
    pressRenderedButton(standardOverflow);
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    const auto overflowItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int toggleIndex = -1;
    for (int i = 0; i < overflowItems.size(); ++i)
      if (overflowItems[i].toMap().value("uno").toString() ==
          ".uno:TrackChangesBar") {
        toggleIndex = i;
        break;
      }
    QVERIFY(toggleIndex >= 0);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->setProperty("currentIndex", toggleIndex);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-.uno:TrackChangesBar");
    QVERIFY(entry->isEnabled() && !entry->property("checked").toBool());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible && entryAccessible->state().checkable &&
            !entryAccessible->state().checked);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(chrome->property("trackChangesToolbarVisible").toBool());
    changes = findItem("classicTrackChangesToolbar");
    QQuickItem *changesOverflow = nullptr;
    QTRY_VERIFY(changes &&
                (changesOverflow = findItem("classicTrackChangesOverflow")) &&
                changesOverflow->isVisible());
    pressRenderedButton(changesOverflow);
    QTRY_VERIFY(popup->property("visible").toBool());
    QVERIFY(popup->property("toolbarPresentation").toBool());
    capture("classic-track-changes-toolbar-phone-overflow");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    // Keep subsequent production workflows independent of this shell state.
    chrome->forceActiveFocus();
    QTRY_VERIFY(chrome->hasActiveFocus());
    window->resize(3000, 900);
    toggle = findItem("classic-reference-.uno:TrackChangesBar");
    standard = findItem("classicStandardToolbar");
    QVERIFY(toggle && standard);
    revealStandardToolbarButton(toggle, standard);
    QTRY_VERIFY(toggle->isVisible() && toggle->isEnabled());
    pressRenderedButton(toggle);
    QTRY_VERIFY(!chrome->property("trackChangesToolbarVisible").toBool());
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
  }
  void classicTrackedChangesVisibilityWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = temporary.path() + "/UI tracked visibility";
    const auto source = prefix + " source 中文.odt";
    const auto target = prefix + " owned 中文.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy states(session.get(), &lm::DocumentSession::commandState);
    QSignalSpy finished(
        session.get(),
        &lm::DocumentSession::trackedChangesVisibilityFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("tracked-visibility-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto stateObserved = [&](const QString &uno, const QString &value) {
      for (const auto &row : states)
        if (row[0].toString() == uno && row[1].toString() == value)
          return true;
      return false;
    };
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->saveAs(QUrl::fromLocalFile(target), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    session->command(".uno:TrackChanges");
    QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges", "true"),
                             10000);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    session->paste("LM_UI_VISIBILITY_45A1");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    session->command(".uno:TrackChanges");
    QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges", "false"),
                             10000);
    auto saves = saved.size();
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saves + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 1, 10000);
    const auto trackedBytes = bytes(target);
    QVERIFY(!trackedBytes.isEmpty());
    auto *action = commands->get("writer.showTrackedChanges");
    QVERIFY(action && action->checkable &&
            action->uno == ".uno:ShowTrackedChanges");
    QTRY_VERIFY(action->stateObserved && action->enabled &&
                session->trackedChangesVisibilityAvailable());

    // Expose the official changes.xml ToolBox through the real Standard
    // toolbar toggle, then dispatch the already-verified typed action from
    // that product surface rather than from a test helper.
    auto *chromeShell = findItem("classicChrome");
    auto *standardToolbar = findItem("classicStandardToolbar");
    auto *trackToolbarToggle =
        findItem("classic-reference-.uno:TrackChangesBar");
    QVERIFY(chromeShell && standardToolbar && trackToolbarToggle);
    QQuickItem *standardOverflow = nullptr;
    QTRY_VERIFY((standardOverflow = findItem("classicStandardOverflow")) &&
                standardOverflow->isVisible());
    pressRenderedButton(standardOverflow);
    auto *toolbarPopup =
        window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(toolbarPopup && toolbarPopup->property("visible").toBool());
    auto *toolbarList = findItem("classicMenuEntries");
    QVERIFY(toolbarList);
    const auto toolbarItems =
        scriptVariant(chromeShell->property("currentItems")).toList();
    int toolbarToggleIndex = -1;
    for (int i = 0; i < toolbarItems.size(); ++i)
      if (toolbarItems[i].toMap().value("uno").toString() ==
          ".uno:TrackChangesBar") {
        toolbarToggleIndex = i;
        break;
      }
    QVERIFY(toolbarToggleIndex >= 0);
    toolbarList->setProperty("currentIndex", toolbarToggleIndex);
    toolbarList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!toolbarPopup->property("visible").toBool());
    QTRY_VERIFY(chromeShell->property("trackChangesToolbarVisible").toBool());
    auto *visibilityButton = findItem("tool-writer.showTrackedChanges");
    QVERIFY(visibilityButton && visibilityButton->isVisible() &&
            visibilityButton->isEnabled());

    QQuickItem *entry = nullptr;
    auto openVisibilityEntry = [&] {
      pressRenderedButton(findItem("classic-menu-1"));
      auto *chrome = findItem("classicChrome");
      auto *popup =
          window->findChild<QObject *>("classicReferenceMenu");
      QTRY_VERIFY(popup && popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Edit"));
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      int changesIndex = -1;
      const auto editItems =
          scriptVariant(chrome->property("currentItems")).toList();
      for (int i = 0; i < editItems.size(); ++i)
        if (editItems[i].toMap().value("uno").toString() ==
            ".uno:ChangesMenu") {
          changesIndex = i;
          break;
        }
      QVERIFY(changesIndex >= 0);
      list->setProperty("currentIndex", changesIndex);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Track Changes"));
      list = findItem("classicMenuEntries");
      int actionIndex = -1;
      const auto changeItems =
          scriptVariant(chrome->property("currentItems")).toList();
      for (int i = 0; i < changeItems.size(); ++i)
        if (changeItems[i].toMap().value("registryId").toString() ==
            "writer.showTrackedChanges") {
          actionIndex = i;
          break;
        }
      QVERIFY(actionIndex >= 0);
      list->setProperty("currentIndex", actionIndex);
      entry = nullptr;
      QTRY_VERIFY((entry = list->property("currentItem")
                               .value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-writer.showTrackedChanges");
    };

    const bool initial = session->trackedChangesVisible();
    QCOMPARE(visibilityButton->property("checked").toBool(), initial);
    auto *accessible = QAccessible::queryAccessibleInterface(visibilityButton);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    QCOMPARE(accessible->state().checked, initial);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Show Track Changes"));
    const auto triggerCount = triggered.size();
    const auto finishCount = finished.size();
    visibilityButton->forceActiveFocus();
    QTRY_VERIFY(visibilityButton->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finishCount + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->trackedChangesVisible(), !initial);
    QTRY_VERIFY(visibilityButton->hasActiveFocus());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.showTrackedChanges"));
    capture("classic-tracked-changes-visibility-toggled");

    openVisibilityEntry();
    QCOMPARE(entry->property("checked").toBool(), !initial);
    const auto mouseFinish = finished.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), mouseFinish + 1, 12000);
    QTRY_COMPARE(session->trackedChangesVisible(), initial);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-tracked-changes-visibility-restored");
    QVERIFY(!session->dirty());

    const auto readonly = prefix + " readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", target, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(action->enabled &&
                session->trackedChangesVisibilityAvailable());
    openVisibilityEntry();
    QVERIFY(entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable);
    const auto readonlyFinish = finished.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), readonlyFinish + 1, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-tracked-changes-visibility-readonly");
    chromeShell->forceActiveFocus();
    window->resize(3000, 900);
    trackToolbarToggle =
        findItem("classic-reference-.uno:TrackChangesBar");
    standardToolbar = findItem("classicStandardToolbar");
    QVERIFY(trackToolbarToggle && standardToolbar);
    revealStandardToolbarButton(trackToolbarToggle, standardToolbar);
    QTRY_VERIFY(trackToolbarToggle->isVisible() &&
                trackToolbarToggle->isEnabled());
    pressRenderedButton(trackToolbarToggle);
    QTRY_VERIFY(!chromeShell->property("trackChangesToolbarVisible").toBool());
    QCOMPARE(bytes(source), sourceBytes);
    QCOMPARE(bytes(target), trackedBytes);
  }
  void classicRedlineWorkflow() {
    QFETCH(bool,accept);QFETCH(bool,menuDecision);
    const auto mode=accept?QStringLiteral("accept"):QStringLiteral("reject");
    configure(0,menuDecision?1:0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI redline "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved),states(session.get(),&lm::DocumentSession::commandState),
        navigated(session.get(),&lm::DocumentSession::redlineNavigationFinished),
        decided(session.get(),&lm::DocumentSession::redlineDecisionFinished),
        triggered(commands.get(),&lm::CommandRegistry::triggered);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("redline-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);window->setProperty("inspectorOpen",false);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto stateObserved=[&](const QString &uno,const QString &value){
      for(const auto &row:states)if(row[0].toString()==uno && row[1].toString()==value)return true;
      return false;
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","true"),10000);
    session->paste("LM_UI_TRACKED_REVISION_91E2");QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","false"),10000);
    auto saves=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saves+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QVERIFY(!session->dirty());const auto trackedBytes=bytes(target);QVERIFY(!trackedBytes.isEmpty());

    auto *previous=commands->get("writer.previousTrackedChange"),*next=commands->get("writer.nextTrackedChange"),
         *acceptAction=commands->get("writer.acceptTrackedChange"),*rejectAction=commands->get("writer.rejectTrackedChange");
    QVERIFY(previous && next && acceptAction && rejectAction);QTRY_VERIFY(previous->enabled && next->enabled);
    QVERIFY(!acceptAction->enabled && !rejectAction->enabled);
    window->setProperty("inspectorOpen",true);QQuickItem *sidebar=nullptr;
    QTRY_VERIFY((sidebar=findItem("classicSidebar")) && sidebar->isVisible());sidebar->setProperty("deck",5);
    const auto id=session->redlines().first().toMap().value("id").toString();QVERIFY(!id.isEmpty());
    QQuickItem *redline=nullptr;QTRY_VERIFY((redline=findItem("classicRedline-"+id)) && redline->isVisible() && redline->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(redline);QVERIFY(accessible && !accessible->state().disabled);
    QVERIFY(accessible->text(QAccessible::Name).contains("tracked change",Qt::CaseInsensitive));
    capture("classic-redline-list-"+mode);
    if(menuDecision){redline->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    else pressRenderedButton(redline);
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY2(navigated.last()[4].toString().isEmpty(),qPrintable(navigated.last()[4].toString()));
    QTRY_VERIFY(document->hasActiveFocus());QCOMPARE(session->selectedRedlineId(),id);QVERIFY(!session->dirty());
    QTRY_VERIFY(acceptAction->enabled && rejectAction->enabled && session->redlineDecisionAvailable());
    auto *acceptButton=findItem("classicRedlineAccept-"+id),*rejectButton=findItem("classicRedlineReject-"+id);
    QVERIFY(acceptButton && rejectButton && acceptButton->isEnabled() && rejectButton->isEnabled());
    for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface && !iface->state().disabled);QVERIFY(iface->text(QAccessible::Name).contains("tracked change",Qt::CaseInsensitive));}
    const auto triggerCount=triggered.size();
    if(!menuDecision)pressRenderedButton(accept?acceptButton:rejectButton);
    else{
      pressRenderedButton(findItem("classic-menu-1"));auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(chrome && popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);int changesIndex=-1;
      const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:ChangesMenu"){changesIndex=i;break;}
      QVERIFY(changesIndex>=0);list->setProperty("currentIndex",changesIndex);QQuickItem *changesMenu=nullptr;
      QTRY_VERIFY((changesMenu=list->property("currentItem").value<QQuickItem *>()) && changesMenu->objectName()=="classic-menu-entry-.uno:ChangesMenu");
      QVERIFY(changesMenu->isEnabled());list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));
      list=findItem("classicMenuEntries");QVERIFY(list);const auto wanted=accept?QStringLiteral("writer.acceptTrackedChange"):QStringLiteral("writer.rejectTrackedChange");int actionIndex=-1;
      const auto changeItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<changeItems.size();++i)if(changeItems[i].toMap().value("registryId").toString()==wanted){actionIndex=i;break;}
      QVERIFY(actionIndex>=0);list->setProperty("currentIndex",actionIndex);QQuickItem *entry=nullptr;
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>()) && entry->objectName()=="classic-menu-entry-"+wanted);
      QVERIFY(entry->isEnabled());auto *iface=QAccessible::queryAccessibleInterface(entry);QVERIFY(iface && !iface->state().disabled);
      list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(),1,12000);QVERIFY2(decided.last()[4].toBool(),qPrintable(decided.last()[5].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),0,10000);QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());QCOMPARE(triggered.size(),triggerCount+(menuDecision?1:0));
    if(menuDecision)QCOMPARE(triggered.last()[0].toString(),accept?QString("writer.acceptTrackedChange"):QString("writer.rejectTrackedChange"));
    capture("classic-redline-decided-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);QTRY_VERIFY(!session->dirty());
    QCOMPARE(session->selectedRedlineId(),QString());
    if(!menuDecision){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
      session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
      const auto readonlyId=session->redlines().first().toMap().value("id").toString();sidebar->setProperty("deck",5);
      QTRY_VERIFY((redline=findItem("classicRedline-"+readonlyId)) && redline->isVisible() && redline->isEnabled());pressRenderedButton(redline);
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),2,12000);QVERIFY(navigated.last()[4].toString().isEmpty() && !session->dirty());
      QTRY_VERIFY((acceptButton=findItem("classicRedlineAccept-"+readonlyId)) && (rejectButton=findItem("classicRedlineReject-"+readonlyId)));
      QVERIFY(!acceptButton->isEnabled() && !rejectButton->isEnabled() && !acceptAction->enabled && !rejectAction->enabled);
      for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface && iface->state().disabled);}
      QCOMPARE(bytes(readonly),roBytes);capture("classic-redline-readonly");
    }
    QCOMPARE(bytes(source),original);QCOMPARE(bytes(target),trackedBytes);
  }
  void classicRedlineToNextWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("mouseActivation");
    QTest::newRow("classic-accept-next-mouse") << true << true;
    QTest::newRow("classic-reject-next-keyboard") << false << false;
  }
  void classicRedlineToNextWorkflow() {
    QFETCH(bool,accept);QFETCH(bool,mouseActivation);
    const auto mode=accept?QStringLiteral("accept-next"):QStringLiteral("reject-next");
    configure(0,mouseActivation?0:1,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI redline "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved),states(session.get(),&lm::DocumentSession::commandState),
        navigated(session.get(),&lm::DocumentSession::redlineNavigationFinished),
        decided(session.get(),&lm::DocumentSession::redlineDecisionFinished),
        triggered(commands.get(),&lm::CommandRegistry::triggered);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("redline-to-next-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);window->setProperty("inspectorOpen",false);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto stateObserved=[&](const QString &uno,const QString &value){for(const auto &row:states)if(row[0].toString()==uno&&row[1].toString()==value)return true;return false;};
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","true"),10000);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);session->paste("LM_UI_NEXT_START_6C2A");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);session->paste("LM_UI_NEXT_END_D7B4");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","false"),10000);
    auto saves=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saves+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    const auto trackedBytes=bytes(target);QVERIFY(!trackedBytes.isEmpty());
    const auto firstId=session->redlines().first().toMap().value("id").toString();
    const auto nextId=session->redlines().last().toMap().value("id").toString();
    window->setProperty("inspectorOpen",true);QQuickItem *sidebar=nullptr,*row=nullptr;
    QTRY_VERIFY((sidebar=findItem("classicSidebar"))&&sidebar->isVisible());sidebar->setProperty("deck",5);
    QTRY_VERIFY((row=findItem("classicRedline-"+firstId))&&row->isVisible()&&row->isEnabled());
    if(mouseActivation)pressRenderedButton(row);else{row->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space);}
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),1,12000);QVERIFY(navigated.last()[4].toString().isEmpty());
    QTRY_COMPARE(session->selectedRedlineId(),firstId);QTRY_VERIFY(session->redlineDecisionToNextAvailable());

    pressRenderedButton(findItem("classic-menu-1"));auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome&&popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
    auto *list=findItem("classicMenuEntries");QVERIFY(list);int changesIndex=-1;const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
    for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:ChangesMenu"){changesIndex=i;break;}
    QVERIFY(changesIndex>=0);list->setProperty("currentIndex",changesIndex);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));list=findItem("classicMenuEntries");QVERIFY(list);
    const auto wanted=accept?QStringLiteral("writer.acceptTrackedChangeToNext"):QStringLiteral("writer.rejectTrackedChangeToNext");int actionIndex=-1;
    const auto changeItems=scriptVariant(chrome->property("currentItems")).toList();for(int i=0;i<changeItems.size();++i)if(changeItems[i].toMap().value("registryId").toString()==wanted){actionIndex=i;break;}
    QVERIFY(actionIndex>=0);list->setProperty("currentIndex",actionIndex);QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-"+wanted&&entry->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&!accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),accept?QString("Accept and Move to Next"):QString("Reject and Move to Next"));
    const auto triggerCount=triggered.size();if(mouseActivation)pressRenderedButton(entry);else{list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(),1,12000);QVERIFY2(decided.last()[4].toBool(),qPrintable(decided.last()[5].toString()));
    QCOMPARE(decided.last()[6].toString(),nextId);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QCOMPARE(session->selectedRedlineId(),nextId);QVERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(),triggerCount+1);QCOMPARE(triggered.last()[0].toString(),wanted);capture("classic-redline-to-next-decided-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);QTRY_VERIFY(!session->dirty());
    if(mouseActivation){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);sidebar->setProperty("deck",5);
      const auto readonlyId=session->redlines().first().toMap().value("id").toString();QTRY_VERIFY((row=findItem("classicRedline-"+readonlyId))&&row->isEnabled());pressRenderedButton(row);
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(),2,12000);QTRY_VERIFY(!session->redlineDecisionToNextAvailable());
      pressRenderedButton(findItem("classic-menu-1"));QTRY_VERIFY(popup->property("visible").toBool());list=findItem("classicMenuEntries");list->setProperty("currentIndex",changesIndex);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));list=findItem("classicMenuEntries");list->setProperty("currentIndex",actionIndex);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-"+wanted&&!entry->isEnabled());
      accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);QCOMPARE(bytes(readonly),roBytes);capture("classic-redline-to-next-readonly");
    }
    QCOMPARE(bytes(source),original);QCOMPARE(bytes(target),trackedBytes);
  }
  void classicRedlineBulkWorkflow_data() {
    QTest::addColumn<bool>("accept");
    QTest::addColumn<bool>("menuDecision");
    QTest::newRow("sidebar-accept-all-mouse") << true << false;
    QTest::newRow("classic-reject-all-keyboard") << false << true;
  }
  void classicRedlineBulkWorkflow() {
    QFETCH(bool,accept);QFETCH(bool,menuDecision);
    const auto mode=accept?QStringLiteral("accept-all"):QStringLiteral("reject-all");
    configure(0,menuDecision?1:0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI redline bulk "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved),states(session.get(),&lm::DocumentSession::commandState),
        decided(session.get(),&lm::DocumentSession::redlineDecisionFinished),
        triggered(commands.get(),&lm::CommandRegistry::triggered);
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("redline-bulk-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);window->setProperty("inspectorOpen",false);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto stateObserved=[&](const QString &uno,const QString &value){
      for(const auto &row:states)if(row[0].toString()==uno && row[1].toString()==value)return true;
      return false;
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","true"),10000);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);session->paste("LM_UI_BULK_START_E21A");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),1,10000);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);session->paste("LM_UI_BULK_END_7FC4");
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    session->command(".uno:TrackChanges");QTRY_VERIFY_WITH_TIMEOUT(stateObserved(".uno:TrackChanges","false"),10000);
    auto saves=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),saves+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);
    QVERIFY(!session->dirty());const auto trackedBytes=bytes(target);QVERIFY(!trackedBytes.isEmpty());

    auto *acceptAction=commands->get("writer.acceptAllTrackedChanges"),*rejectAction=commands->get("writer.rejectAllTrackedChanges");
    QVERIFY(acceptAction&&rejectAction);QTRY_VERIFY(acceptAction->enabled&&rejectAction->enabled&&session->redlineBulkDecisionAvailable());
    window->setProperty("inspectorOpen",true);QQuickItem *sidebar=nullptr;
    QTRY_VERIFY((sidebar=findItem("classicSidebar"))&&sidebar->isVisible());sidebar->setProperty("deck",5);
    QQuickItem *acceptButton=nullptr,*rejectButton=nullptr;
    QTRY_VERIFY((acceptButton=findItem("classicRedlineAcceptAll"))&&acceptButton->isVisible()&&acceptButton->isEnabled());
    QTRY_VERIFY((rejectButton=findItem("classicRedlineRejectAll"))&&rejectButton->isVisible()&&rejectButton->isEnabled());
    for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface&&!iface->state().disabled);QVERIFY(iface->text(QAccessible::Name).contains("all tracked changes",Qt::CaseInsensitive));}
    capture("classic-redline-bulk-list-"+mode);const auto triggerCount=triggered.size();
    if(!menuDecision)pressRenderedButton(accept?acceptButton:rejectButton);
    else{
      pressRenderedButton(findItem("classic-menu-1"));auto *chrome=findItem("classicChrome");auto *popup=window->findChild<QObject *>("classicReferenceMenu");
      QVERIFY(chrome&&popup);QTRY_VERIFY(popup->property("visible").toBool());QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Edit"));
      auto *list=findItem("classicMenuEntries");QVERIFY(list);int changesIndex=-1;const auto editItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<editItems.size();++i)if(editItems[i].toMap().value("uno").toString()==".uno:ChangesMenu"){changesIndex=i;break;}
      QVERIFY(changesIndex>=0);list->setProperty("currentIndex",changesIndex);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Track Changes"));list=findItem("classicMenuEntries");QVERIFY(list);
      const auto wanted=accept?QStringLiteral("writer.acceptAllTrackedChanges"):QStringLiteral("writer.rejectAllTrackedChanges");int actionIndex=-1;
      const auto changeItems=scriptVariant(chrome->property("currentItems")).toList();for(int i=0;i<changeItems.size();++i)if(changeItems[i].toMap().value("registryId").toString()==wanted){actionIndex=i;break;}
      QVERIFY(actionIndex>=0);list->setProperty("currentIndex",actionIndex);QQuickItem *entry=nullptr;
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-"+wanted&&entry->isEnabled());
      auto *iface=QAccessible::queryAccessibleInterface(entry);QVERIFY(iface&&!iface->state().disabled);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_COMPARE_WITH_TIMEOUT(decided.size(),1,12000);QVERIFY2(decided.last()[4].toBool(),qPrintable(decided.last()[5].toString()));
    QVERIFY(decided.last()[2].toString().isEmpty());QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),0,10000);
    QVERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(triggered.size(),triggerCount+(menuDecision?1:0));if(menuDecision)QCOMPARE(triggered.last()[0].toString(),accept?QString("writer.acceptAllTrackedChanges"):QString("writer.rejectAllTrackedChanges"));
    QVERIFY(!acceptButton->isEnabled()&&!rejectButton->isEnabled());capture("classic-redline-bulk-decided-"+mode);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);QTRY_VERIFY(!session->dirty());
    if(!menuDecision){
      const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",target,readonly});
      QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);session->open(QUrl::fromLocalFile(readonly));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(),2,10000);sidebar->setProperty("deck",5);
      QTRY_VERIFY((acceptButton=findItem("classicRedlineAcceptAll"))&&(rejectButton=findItem("classicRedlineRejectAll")));
      QVERIFY(!acceptButton->isEnabled()&&!rejectButton->isEnabled()&&!acceptAction->enabled&&!rejectAction->enabled&&!session->redlineBulkDecisionAvailable());
      for(auto *button:{acceptButton,rejectButton}){auto *iface=QAccessible::queryAccessibleInterface(button);QVERIFY(iface&&iface->state().disabled);}
      QCOMPARE(bytes(readonly),roBytes);capture("classic-redline-bulk-readonly");
    }
    QCOMPARE(bytes(source),original);QCOMPARE(bytes(target),trackedBytes);
  }
  void classicLineBreakWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("shift-return") << QString("shortcut") << 2;
  }
  void classicLineBreakWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI linebreak "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("linebreak-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openLineBreakMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:BreaksMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("More Breaks"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.lineBreak"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.lineBreak");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Shift+Return"));
    QTRY_VERIFY(action->enabled&&session->lineBreakAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openLineBreakMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Manual Row Break"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-linebreak-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return,Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\n"));QCOMPARE(session->cursorPosition(),11);capture("classic-linebreak-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\n"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_line_break.py")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->lineBreakAvailable());openLineBreakMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-linebreak-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();auto *readonlyMenu=window->findChild<QObject *>("classicReferenceMenu");QVERIFY(readonlyMenu);QTRY_VERIFY(!readonlyMenu->property("visible").toBool());QTest::keyClick(window,Qt::Key_Return,Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openLineBreakMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicNonBreakingSpaceWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-shift-space") << QString("shortcut") << 2;
  }
  void classicNonBreakingSpaceWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI nonbreakingspace "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("nonbreakingspace-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openNonBreakingSpaceMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:FormattingMarkMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Formatting Mark"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.nonBreakingSpace"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.nonBreakingSpace");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+Shift+Space"));
    QTRY_VERIFY(action->enabled&&session->nonBreakingSpaceAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openNonBreakingSpaceMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert No-break Space"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-nonbreakingspace-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space,Qt::ControlModifier|Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\u00a0"));QCOMPARE(session->cursorPosition(),11);capture("classic-nonbreakingspace-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。\u00a0"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_special_whitespace.py"),QStringLiteral("non-breaking-space")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->nonBreakingSpaceAvailable());openNonBreakingSpaceMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-nonbreakingspace-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Space,Qt::ControlModifier|Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openNonBreakingSpaceMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicNonBreakingHyphenWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-shift-minus") << QString("shortcut") << 2;
  }
  void classicNonBreakingHyphenWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI nonbreakinghyphen "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("nonbreakinghyphen-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openNonBreakingHyphenMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:FormattingMarkMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Formatting Mark"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",1);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.nonBreakingHyphen"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.nonBreakingHyphen");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+Shift+-"));
    QTRY_VERIFY(action->enabled&&session->nonBreakingHyphenAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openNonBreakingHyphenMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Non-breaking Hyphen"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-nonbreakinghyphen-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier|Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));QCOMPARE(session->cursorPosition(),11);capture("classic-nonbreakinghyphen-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_special_whitespace.py"),QStringLiteral("non-breaking-hyphen")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->nonBreakingHyphenAvailable());openNonBreakingHyphenMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-nonbreakinghyphen-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier|Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openNonBreakingHyphenMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicSoftHyphenWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-minus") << QString("shortcut") << 2;
  }
  void classicSoftHyphenWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI softhyphen "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("softhyphen-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openSoftHyphenMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:FormattingMarkMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Formatting Mark"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",2);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.softHyphen"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.softHyphen");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+-"));
    QTRY_VERIFY(action->enabled&&session->softHyphenAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openSoftHyphenMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Soft Hyphen"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-softhyphen-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));QCOMPARE(session->cursorPosition(),11);capture("classic-softhyphen-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。"));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_COMPARE(session->surroundingText(),QStringLiteral("Beta 字体测试。-"));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_special_whitespace.py"),QStringLiteral("soft-hyphen")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->softHyphenAvailable());openSoftHyphenMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-softhyphen-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Minus,Qt::ControlModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openSoftHyphenMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicColumnBreakWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("menu-mouse") << QString("menu-mouse") << 0;
    QTest::newRow("menu-return") << QString("menu-return") << 1;
    QTest::newRow("ctrl-shift-return") << QString("shortcut") << 2;
  }
  void classicColumnBreakWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(0,activation,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI columnbreak "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("columnbreak-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    const auto openColumnBreakMenu=[&](QQuickItem *&entry){
      pressRenderedButton(findItem("classic-menu-3"));auto *chrome=findItem("classicChrome");auto *list=findItem("classicMenuEntries");QVERIFY(chrome&&list);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("Insert"));
      int more=-1;const auto insertItems=scriptVariant(chrome->property("currentItems")).toList();
      for(int i=0;i<insertItems.size();++i)if(insertItems[i].toMap().value("uno").toString()==".uno:BreaksMenu"){more=i;break;}
      QVERIFY(more>=0);list->setProperty("currentIndex",more);list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),QString("More Breaks"));list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",1);
      QTRY_VERIFY((entry=list->property("currentItem").value<QQuickItem *>())&&entry->objectName()=="classic-menu-entry-writer.columnBreak"&&entry->isVisible());
    };
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.columnBreak");QVERIFY(action&&!action->checkable&&!action->requiresValue);QCOMPARE(action->shortcut,QString("Ctrl+Shift+Return"));
    QTRY_VERIFY(action->enabled&&session->columnBreakAvailable()&&session->cursorPosition()==10&&session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    QStringList snapshots;const auto savePhase=[&](const QString &phase){const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}};
    savePhase("baseline");QQuickItem *entry=nullptr;openColumnBreakMenu(entry);auto *accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Insert Column Break"));QVERIFY(!accessible->state().disabled&&!accessible->state().checkable);capture("classic-columnbreak-control-"+mode);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0)pressRenderedButton(entry);else if(activation==1){auto *list=findItem("classicMenuEntries");list->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);}else{QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier|Qt::ShiftModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty()&&!session->dirtyStateUnknown());capture("classic-columnbreak-applied-"+mode);savePhase("applied");
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));savePhase("redo");
    session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_column_break.py")};args.append(snapshots);oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->readOnly(),20000);QVERIFY(!action->enabled&&!session->columnBreakAvailable());openColumnBreakMenu(entry);accessible=QAccessible::queryAccessibleInterface(entry);QVERIFY(accessible&&accessible->state().disabled);capture("classic-columnbreak-readonly-"+mode);
    n=results.size();const auto oldTriggers=triggered.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Escape);document->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier|Qt::ShiftModifier);QCOMPARE(results.size(),n);QCOMPARE(triggered.size(),oldTriggers+1);QCOMPARE(triggered.last()[0].toString(),action->id);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);
    if(activation==1){session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);openColumnBreakMenu(entry);auto *chrome=findItem("classicChrome");QVERIFY(chrome);const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());}
    QCOMPARE(bytes(source),original);
  }
  void classicPageBreakWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<int>("activation");
    QTest::newRow("toolbar-mouse") << QString("toolbar") << 0;
    QTest::newRow("insert-return") << QString("menu") << 1;
    QTest::newRow("ctrl-return") << QString("shortcut") << 2;
  }
  void classicPageBreakWorkflow() {
    QFETCH(QString,mode); QFETCH(int,activation);
    configure(activation==2?1:0,activation,activation==2,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto fixture=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI pagebreak "+mode,source=prefix+" source 中文.odt",target=prefix+" owned 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved),triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("pagebreak-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    session->saveAs(QUrl::fromLocalFile(target),"odt",session->documentEpoch());QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool());
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    auto *action=commands->get("writer.pageBreak");QVERIFY(action && !action->checkable && !action->requiresValue);
    QTRY_VERIFY(action->enabled && session->cursorPosition()==10 && session->surroundingText()==QStringLiteral("Beta 字体测试。"));
    const auto height=session->documentSize().height();QVERIFY(height>0);QStringList snapshots;
    const auto savePhase=[&](const QString &phase){
      const auto n=saved.size();session->save();QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto path=prefix+" "+phase+".odt";QVERIFY(QFile::copy(target,path));snapshots.append(path);
      if(const auto evidence=qEnvironmentVariable("LM_FORMATTING_EVIDENCE");!evidence.isEmpty()){QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));}
    };
    savePhase("baseline");QTRY_VERIFY(session->pendingTileCount()==0);capture("classic-pagebreak-initial-"+mode);
    const auto openInsert=[&]{
      if(auto *top=findItem("classic-menu-3");top && top->isVisible())pressRenderedButton(top);
      else {pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *insert=nullptr;QTRY_VERIFY((insert=findItem("classic-menu-entry-.uno:InsertMenu")) && insert->isVisible());pressRenderedButton(insert);}
    };
    auto *button=findItem("tool-writer.pageBreak");QVERIFY(button && button->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(button);QVERIFY(accessible);QCOMPARE(accessible->text(QAccessible::Name),QString("Page Break"));QVERIFY(!accessible->state().disabled && !accessible->state().checkable);
    const auto count=results.size(),activated=triggered.size();
    if(activation==0){
      auto *bar=findItem("classicStandardToolbar");QVERIFY(bar);
      for(int i=0;i<32 && (button->mapToScene(QPointF()).x()<0 || button->mapToScene(QPointF(button->width(),0)).x()>window->width());++i){
        const auto scene=bar->mapToScene(QPointF(bar->width()/2,bar->height()/2));
        const int direction=button->mapToScene(QPointF()).x()<0?120:-120;
        QWheelEvent wheel(scene,window->mapToGlobal(scene.toPoint()),QPoint(),QPoint(direction,0),Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QGuiApplication::sendEvent(window,&wheel);QTRY_VERIFY(!bar->property("moving").toBool());
      }
      QVERIFY(button->mapToScene(QPointF()).x()>=0 && button->mapToScene(QPointF(button->width(),0)).x()<=window->width());
      capture("classic-pagebreak-control-"+mode);pressRenderedButton(button);
    } else if(activation==1){
      openInsert();auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),QString("classic-menu-entry-writer.pageBreak"));
      capture("classic-pagebreak-control-"+mode);QTest::keyClick(window,Qt::Key_Return);
    } else {capture("classic-pagebreak-control-"+mode);QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier);}
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,count),10000);QCOMPARE(triggered.size(),activated+1);QCOMPARE(triggered.last()[0].toString(),action->id);
    QTRY_VERIFY(document->hasActiveFocus());QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5 && session->pendingTileCount()==0,10000);
    auto *view=qobject_cast<lm::ModernDocumentView *>(document);QVERIFY(view);
    QTRY_VERIFY2(view->boundingRect().contains(view->caretItemRectangle().center()), "The new-page typing cursor must actually be visible without manual scrolling");
    capture("classic-pagebreak-applied-"+mode);savePhase("applied");
    // Type immediately into the new page without repairing focus in the test.
    QTest::keyClick(window,'Z');QTRY_COMPARE(session->surroundingText(),QString("Z"));QVERIFY(session->dirty());
    QTRY_VERIFY(session->pendingTileCount()==0);capture("classic-pagebreak-typing-"+mode);
    auto n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_VERIFY(session->surroundingText().isEmpty());
    n=results.size();QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Undo",n));QTRY_COMPARE_WITH_TIMEOUT(session->documentSize().height(),height,10000);savePhase("undo");
    n=results.size();QTest::keyClick(window,Qt::Key_Y,Qt::ControlModifier);QTRY_VERIFY(receipt(".uno:Redo",n));QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5,10000);savePhase("redo");
    session->close();QTRY_VERIFY(!session->ready() && !action->enabled);session->open(QUrl::fromLocalFile(target));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->documentSize().height()>height*1.5 && session->pendingTileCount()==0,10000);QVERIFY(!session->dirty());capture("classic-pagebreak-reopened-"+mode);savePhase("reopened");
    QProcess oracle;QStringList args{QStringLiteral(LM_TEST_SCRIPTS "/verify_page_break.py"),"end",source};args.append(snapshots);
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),args);QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    const auto readonly=prefix+" readonly.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",snapshots.first(),readonly});QVERIFY(copy.waitForFinished(10000) && copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());emit session->commandState(action->uno,"enabled");QVERIFY(!action->enabled);
    configure(1,2,true,true,"zh");window->resize(390,760);openInsert();QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.pageBreak")) && entry->isVisible());
    QVERIFY(!entry->isEnabled() && QAccessible::queryAccessibleInterface(entry)->state().disabled);checkLabels(window->contentItem());
    n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);capture("classic-pagebreak-readonly-"+mode);
    if(activation==1){
      // Actual QML menu deferral must retain the document identity captured
      // at activation, rather than applying to a different document later.
      QTest::keyClick(window,Qt::Key_Escape);session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY(action->enabled);
      configure(0,0,false,false,"en");window->resize(1440,900);openInsert();auto *chrome=findItem("classicChrome");QVERIFY(chrome);
      const auto old=triggered.size();QVariantMap item{{"registryId",action->id},{"uno",action->uno}};
      QVERIFY(QMetaObject::invokeMethod(chrome,"activate",Q_ARG(QVariant,QVariant(item))));session->open(QUrl::fromLocalFile(target));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QCOMPARE(triggered.size(),old);QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);
    }
  }
  void classicImageWrapWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<QString>("id"); QTest::addColumn<int>("activation");
    QTest::newRow("none-mouse") << QString("none") << QString("writer.imageWrapNone") << 0;
    QTest::newRow("before-return") << QString("before") << QString("writer.imageWrapBefore") << 1;
    QTest::newRow("after-space") << QString("after") << QString("writer.imageWrapAfter") << 2;
    QTest::newRow("through-palette") << QString("through") << QString("writer.imageWrapThrough") << 3;
  }
  void classicImageWrapWorkflow() {
    QFETCH(QString,mode); QFETCH(QString,id); QFETCH(int,activation);
    configure(0,0,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt"),prefix=temporary.path()+"/UI wrap "+mode;
    const auto source=prefix+" source 中文.odt",png=prefix+" image 中文.png";
    QVERIFY(QFile::copy(fixture,source));
    QImage image(240,120,QImage::Format_ARGB32); image.fill(QColor(220,32,48));
    for(int y=0;y<120;++y)for(int x=120;x<240;++x)image.setPixelColor(x,y,QColor(32,180,96));
    QVERIFY(image.save(png,"PNG"));
    const auto bytes=[](const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source); QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult),saved(session.get(),&lm::DocumentSession::saved);
    const auto receipt=[&](const QString &uno,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==uno)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("image-wrap-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true); configure(0,0,false,false,"en"); window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->imageInsertionAvailable(),20000);
    auto *action=commands->get(id); QVERIFY(action && action->arguments.isEmpty() && !action->checkable && !action->enabled);
    QVERIFY(!commands->trigger(id)); QVERIFY(!session->dirty());
    auto *document=findItem("documentView"); QVERIFY(document); document->forceActiveFocus(); QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(session->surroundingText()==QStringLiteral("Beta 字体测试。") && session->cursorPosition()==10 && session->imageInsertionAvailable());
    auto n=results.size(); QVERIFY(session->insertImage(QUrl::fromLocalFile(png),session->documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic",n)); QTRY_VERIFY(action->enabled);
    const auto hasImagePixels=[&] {
      const auto frame=window->grabWindow(); if(frame.isNull())return false;
      const auto rect=document->mapRectToScene(document->boundingRect()); const auto dpr=window->devicePixelRatio();
      const auto crop=QRect(qRound(rect.x()*dpr),qRound(rect.y()*dpr),qRound(rect.width()*dpr),qRound(rect.height()*dpr)).intersected(frame.rect());
      int red=0,green=0;
      for(int y=crop.top();y<=crop.bottom();++y)for(int x=crop.left();x<=crop.right();++x){const auto c=frame.pixelColor(x,y);red+=c.red()>180 && c.green()<100 && c.blue()<100;green+=c.green()>120 && c.red()<80 && c.blue()<130;}
      return red>1000 && green>1000;
    };
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt",undone=prefix+" undo.odt",redone=prefix+" redo.odt",reopened=prefix+" reopened.odt";
    session->save(QUrl::fromLocalFile(baseline)); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty()); QTRY_VERIFY(action->enabled); capture("classic-image-wrap-initial-"+mode);
    const auto openMenu=[&] {
      if(auto *top=findItem("classic-menu-4");top && top->isVisible())pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu")); QQuickItem *format=nullptr;
        QTRY_VERIFY((format=findItem("classic-menu-entry-.uno:FormatMenu")) && format->isVisible()); pressRenderedButton(format);
      }
      // Format has 33 official entries; Wrap is below the first viewport.
      // Scroll with actual list navigation before clicking rendered geometry.
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int i=0;i<29;++i)QTest::keyClick(window,Qt::Key_Down);
      QTRY_COMPARE(list->property("currentIndex").toInt(),29);
      QQuickItem *wrap=nullptr;QTRY_VERIFY((wrap=findItem("classic-menu-entry-.uno:WrapMenu")) && wrap->isVisible());
      QTRY_VERIFY(wrap->mapToItem(list,QPointF(wrap->width()/2,wrap->height()/2)).y()>0 && wrap->mapToItem(list,QPointF(wrap->width()/2,wrap->height()/2)).y()<list->height());
      pressRenderedButton(wrap);
    };
    openMenu(); QQuickItem *entry=nullptr; QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible() && entry->isEnabled());
    const auto labels=QStringList{"None","Parallel","Optimal","Before","After","Through"};
    const auto ids=QStringList{"writer.imageWrapNone","writer.imageWrapParallel","writer.imageWrapOptimal","writer.imageWrapBefore","writer.imageWrapAfter","writer.imageWrapThrough"};
    for(int i=0;i<ids.size();++i){auto *item=findItem("classic-menu-entry-"+ids[i]);QVERIFY(item && item->isEnabled());auto *a=QAccessible::queryAccessibleInterface(item);QVERIFY(a);QCOMPARE(a->text(QAccessible::Name),labels[i]);QVERIFY(!a->state().disabled && !a->state().checkable && !a->state().checked);}
    for(const auto &uno:QStringList{".uno:WrapThroughTransparencyToggle",".uno:WrapContour",".uno:ContourDialog",".uno:WrapAnchorOnly",".uno:TextWrap"}){auto *item=findItem("classic-menu-entry-"+uno);QVERIFY(item && !item->isEnabled());}
    checkLabels(window->contentItem()); capture("classic-image-wrap-menu-"+mode); n=results.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1){auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();for(int i=0;i<3;++i)QTest::keyClick(window,Qt::Key_Down);QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);QTest::keyClick(window,Qt::Key_Return);}
    else if(activation==2){entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);}
    else {
      auto *menu=window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade=window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(menu && cascade);
      QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!cascade->property("visible").toBool() &&
                  menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_Escape);
      QTRY_VERIFY(!menu->property("visible").toBool());
      QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
      QGuiApplication::clipboard()->setText(action->label);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
      QTRY_VERIFY(findItem("palette-"+id) && findItem("palette-"+id)->isVisible() && findItem("palette-"+id)->isEnabled());
      // "Through" also matches the disabled "Strikethrough" result. Exact
      // labels rank first so Return activates the intended enabled command.
      auto *palette=window->findChild<QObject *>("commandPalette");QVERIFY(palette);
      auto *list=palette->property("commandList").value<QQuickItem *>();QVERIFY(list);
      QTRY_COMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"palette-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    }
    QTRY_VERIFY_WITH_TIMEOUT(receipt(action->uno,n),10000); QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    auto *notice=findItem("documentErrorNotice");QVERIFY(notice);QTRY_VERIFY(!notice->isVisible());QVERIFY(session->error().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels() && session->pendingTileCount()==0,10000); capture("classic-image-wrap-applied-"+mode);
    n=saved.size();session->save(QUrl::fromLocalFile(applied));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY(receipt(".uno:Undo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(undone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);n=results.size();QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY(receipt(".uno:Redo",n));
    n=saved.size();session->save(QUrl::fromLocalFile(redone));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready() && !action->enabled);session->open(QUrl::fromLocalFile(redone));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels() && session->pendingTileCount()==0,10000);capture("classic-image-wrap-reopened-"+mode);
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_wrap.py"),mode,fixture,png,baseline,applied,undone,redone,reopened});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());QCOMPARE(bytes(source),original);
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()){
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,png,baseline,applied,undone,redone,reopened})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/ui-wrap-"+mode+".json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=prefix+" readonly image.odt";QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
    QVERIFY(copy.waitForFinished(10000));QVERIFY(copy.exitCode()==0);const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
    emit session->commandState(action->uno,"enabled");QVERIFY(!action->enabled && !commands->trigger(id));
    configure(1,2,true,true,"zh");window->resize(390,760);openMenu();QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id)) && entry->isVisible());
    QVERIFY(!entry->isEnabled());QVERIFY(QAccessible::queryAccessibleInterface(entry)->state().disabled);checkLabels(window->contentItem());
    n=results.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    QCOMPARE(results.size(),n);QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);capture("classic-image-wrap-readonly-"+mode);
  }
  void classicImageAnchorWorkflow_data() {
    QTest::addColumn<QString>("mode"); QTest::addColumn<QString>("id");
    QTest::addColumn<QString>("uno"); QTest::addColumn<int>("activation");
    QTest::newRow("paragraph-mouse") << QString("paragraph")
        << QString("writer.imageAnchorParagraph")
        << QString(".uno:SetAnchorToPara") << 0;
    QTest::newRow("character-return") << QString("character")
        << QString("writer.imageAnchorCharacter")
        << QString(".uno:SetAnchorAtChar") << 1;
    QTest::newRow("as-character-space") << QString("as-character")
        << QString("writer.imageAnchorAsCharacter")
        << QString(".uno:SetAnchorToChar") << 2;
  }
  void classicImageAnchorWorkflow() {
    QFETCH(QString,mode); QFETCH(QString,id); QFETCH(QString,uno);
    QFETCH(int,activation);
    configure(0,0,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode",false); window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto prefix=temporary.path()+"/UI anchor "+mode;
    const auto source=prefix+" source 中文.odt",png=prefix+" image 中文.png";
    QVERIFY(QFile::copy(fixture,source));
    QImage image(240,120,QImage::Format_ARGB32); image.fill(QColor(62,92,212));
    for(int y=20;y<100;++y)for(int x=120;x<220;++x)
      image.setPixelColor(x,y,QColor(242,174,38));
    QVERIFY(image.save(png,"PNG"));
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult);
    QSignalSpy anchors(session.get(),&lm::DocumentSession::imageAnchorFinished);
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved);
    QSignalSpy triggered(commands.get(),&lm::CommandRegistry::triggered);
    const auto receipt=[&](const QString &name,int from){for(int i=from;i<results.size();++i)if(QJsonDocument::fromJson(results[i][0].toByteArray()).object().value("commandName")==name)return true;return false;};
    const auto cleanup=qScopeGuard([&]{
      if(QTest::currentTestFailed())capture("image-anchor-ui-failure-"+mode);
      if(auto *menu=window->findChild<QObject *>("classicReferenceMenu"))QMetaObject::invokeMethod(menu,"close");
      session->close(true);configure(0,0,false,false,"en");window->resize(1440,900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready()&&session->imageInsertionAvailable(),20000);
    auto *document=findItem("documentView");QVERIFY(document);document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText()==QStringLiteral("Beta 字体测试。")&&
                             session->cursorPosition()==10&&
                             session->imageInsertionAvailable(),10000);
    auto n=results.size();QVERIFY(session->insertImage(QUrl::fromLocalFile(png),session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:InsertGraphic",n),10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->imageAnchorAvailable(uno),10000);
    if(mode=="character"){
      const auto from=anchors.size();
      QVERIFY(session->imageAnchor(".uno:SetAnchorToPara",session->documentEpoch(),session->graphicSelectionGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(anchors.size(),from+1,10000);QVERIFY(anchors.last()[4].toBool());
    }
    const auto baseline=prefix+" baseline.odt",applied=prefix+" applied.odt";
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    auto *action=commands->get(id);QVERIFY(action&&action->uno==uno&&action->enabled);
    QVERIFY(!action->checkable&&!action->checked&&!action->stateObserved);
    const auto openAnchor=[&]{
      if(auto *top=findItem("classic-menu-4");top&&top->isVisible())pressRenderedButton(top);
      else{
        pressRenderedButton(findItem("classicCollapsedMenu"));QQuickItem *format=nullptr;
        QTRY_VERIFY((format=findItem("classic-menu-entry-.uno:FormatMenu"))&&format->isVisible());pressRenderedButton(format);
      }
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->forceActiveFocus();list->setProperty("currentIndex",0);
      for(int i=0;i<28;++i)QTest::keyClick(window,Qt::Key_Down);
      QTRY_COMPARE(list->property("currentIndex").toInt(),28);
      QQuickItem *anchor=nullptr;QTRY_VERIFY((anchor=findItem("classic-menu-entry-.uno:AnchorMenu"))&&anchor->isVisible());
      QTRY_VERIFY(anchor->mapToItem(list,QPointF(anchor->width()/2,anchor->height()/2)).y()>0&&
                  anchor->mapToItem(list,QPointF(anchor->width()/2,anchor->height()/2)).y()<list->height());
      pressRenderedButton(anchor);
    };
    openAnchor();QQuickItem *entry=nullptr;
    capture("classic-image-anchor-menu-"+mode,true);
    QTRY_VERIFY((entry=findItem("classic-menu-entry-"+id))&&entry->isVisible());
    QVERIFY2(entry->isEnabled(),qPrintable(QString("entry disabled: action=%1 available=%2 generation=%3 error=%4")
        .arg(action->enabled).arg(session->imageAnchorAvailable(uno))
        .arg(session->graphicSelectionGeneration())
        .arg(session->imageAnchorError())));
    const auto ids=QStringList{"writer.imageAnchorParagraph","writer.imageAnchorCharacter","writer.imageAnchorAsCharacter"};
    const auto labels=QStringList{"To Paragraph","To Character","As Character"};
    for(int i=0;i<ids.size();++i){
      auto *item=findItem("classic-menu-entry-"+ids[i]);QVERIFY(item&&item->isEnabled());
      auto *accessible=QAccessible::queryAccessibleInterface(item);QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name),labels[i]);
      QVERIFY(!accessible->state().disabled&&!accessible->state().checkable&&!accessible->state().checked);
    }
    auto *frame=findItem("classic-menu-entry-.uno:SetAnchorToFrame");
    QVERIFY(frame&&!frame->isEnabled());
    auto *frameAccessible=QAccessible::queryAccessibleInterface(frame);
    QVERIFY(frameAccessible&&frameAccessible->state().disabled);
    QCOMPARE(frameAccessible->text(QAccessible::Name),
             QString("To Frame — not implemented"));
    checkLabels(window->contentItem());
    const auto from=anchors.size(),triggerFrom=triggered.size();
    if(activation==0)pressRenderedButton(entry);
    else if(activation==1){
      auto *list=findItem("classicMenuEntries");QVERIFY(list);list->setProperty("currentIndex",0);list->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Down);
      QCOMPARE(list->property("currentItem").value<QQuickItem *>()->objectName(),"classic-menu-entry-"+id);
      QTest::keyClick(window,Qt::Key_Return);
    }else{
      entry->forceActiveFocus();QTRY_VERIFY(entry->hasActiveFocus());QTest::keyClick(window,Qt::Key_Space);
    }
    QTRY_COMPARE_WITH_TIMEOUT(anchors.size(),from+1,10000);QVERIFY(anchors.last()[4].toBool());
    QTRY_COMPARE(triggered.size(),triggerFrom+1);QCOMPARE(triggered.last()[0].toString(),id);
    QTRY_VERIFY(document->hasActiveFocus());QVERIFY(session->dirty()&&!session->dirtyStateUnknown());
    capture("classic-image-anchor-applied-"+mode);
    session->save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000);QVERIFY(saved.last()[0].toBool()&&!session->dirty());
    if(mode=="paragraph"){
      const auto readonly=prefix+" readonly.odt";
      QProcess copy;copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),"--readonly-copy",baseline,readonly});
      QVERIFY(copy.waitForFinished(10000)&&copy.exitCode()==0);
      session->open(QUrl::fromLocalFile(readonly),true);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly());
      openAnchor();
      for(const auto &commandId:ids){auto *item=findItem("classic-menu-entry-"+commandId);QVERIFY(item&&!item->isEnabled());QVERIFY(QAccessible::queryAccessibleInterface(item)->state().disabled);}
      entry=findItem("classic-menu-entry-"+id);const auto rejected=anchors.size();pressRenderedButton(entry);entry->forceActiveFocus();QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
      QCOMPARE(anchors.size(),rejected);QVERIFY(!session->dirty());capture("classic-image-anchor-readonly");
    }
  }
  void classicEmbeddedImageWorkflow() {
    configure(0,1,false,false,"en",0);window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto fixture=dir.filePath("mixed script formatting.odt");
    const auto source=temporary.path()+"/Image UI source 中文.odt";
    QVERIFY(QFile::copy(fixture,source));
    const auto bytes=[](const QString &path) {QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);QVERIFY(!original.isEmpty());
    const auto png=temporary.path()+"/UI 图像 sample.png";
    QImage image(240,120,QImage::Format_ARGB32);image.fill(QColor(220,32,48));
    for(int y=0;y<120;++y)for(int x=120;x<240;++x)image.setPixelColor(x,y,QColor(32,180,96));
    QVERIFY(image.save(png,"PNG"));
    QFile invalid(temporary.path()+"/UI invalid.png");QVERIFY(invalid.open(QIODevice::WriteOnly));invalid.write("Controlled invalid PNG");invalid.close();
    QSignalSpy rejected(session.get(),&lm::DocumentSession::imageInsertionRejected);
    QSignalSpy results(session.get(),&lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved);
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->imageInsertionAvailable(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QPointer<QObject> picker;
    const auto currentPicker=[&] {return window->property("imageInsertionDialog").value<QObject *>();};
    const auto selectedFile=[&] {
      auto *current=currentPicker();
      return current ? current->property("selectedFile").toUrl() : QUrl();
    };
    const auto cleanup=qScopeGuard([&] {
      if(QTest::currentTestFailed())capture("image-insertion-failure");
      if(auto *dialog=currentPicker())QMetaObject::invokeMethod(dialog,"close");
      session->close(true);QCoreApplication::processEvents();
    });
    auto *action=commands->get("writer.insertImage");QVERIFY(action && action->enabled);
    auto *tool=findItem("tool-writer.insertImage");QVERIFY(tool && tool->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(tool);QVERIFY(accessible);
    QVERIFY(!accessible->text(QAccessible::Name).isEmpty());QVERIFY(accessible->text(QAccessible::Description).contains("PNG"));
    pressRenderedButton(tool);QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QQuickItem *fileList=nullptr;
    const auto renderedList=[&]() -> QQuickItem * {
      for(auto *item:window->findChildren<QQuickItem *>("fileDialogListView"))
        if(item->isVisible() && item->window()==window) {waitForFilePickerModel(item);return item;}
      return nullptr;
    };
    const auto rowNamed=[&](QQuickItem *list,const QString &name)->QQuickItem * {
      const auto visit=[&](auto &&self,QQuickItem *item)->QQuickItem * {
        if(item->isVisible() && item->objectName().startsWith("fileDialogDelegate") && item->property("fileName").toString()==name)return item;
        for(auto *child:item->childItems())if(auto *found=self(self,child))return found;
        return nullptr;
      };return visit(visit,list);
    };
    QTRY_VERIFY((fileList=renderedList()));
    QCOMPARE(fileList->window(),window);QCOMPARE(picker->property("fileMode").toInt(),0);
    QCOMPARE(picker->property("nameFilters").toStringList(),QStringList{"PNG images (*.png)"});
    capture("classic-image-picker",true);
    QQuickItem *folder=nullptr;QTRY_VERIFY((folder=rowNamed(fileList,"profile")));QVERIFY(folder->property("fileIsDir").toBool());
    pressRenderedButton(folder);QTRY_VERIFY(folder->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE(picker->property("currentFolder").toUrl().toLocalFile(),temporary.path()+"/profile");
    QTRY_VERIFY((fileList=renderedList()));QTest::keyClick(window,Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!session->dirty());QCOMPARE(bytes(source),original);QCOMPARE(saved.size(),0);
    // Existing official Insert menu and palette must route to the same chooser.
    auto *chrome=findItem("classicChrome");QVERIFY(chrome);
    const auto menus=scriptVariant(chrome->property("menus")).toList();int insertIndex=-1;
    for(int i=0;i<menus.size();++i)if(menus[i].toMap()["uno"]==QString(".uno:InsertMenu"))insertIndex=i;
    QVERIFY(insertIndex>=0);auto *insertMenu=findItem(QString("classic-menu-%1").arg(insertIndex));QVERIFY(insertMenu);
    pressRenderedButton(insertMenu);QQuickItem *entry=nullptr;
    QTRY_VERIFY((entry=findItem("classic-menu-entry-writer.insertImage")) && entry->isVisible());QVERIFY(entry->isEnabled());
    capture("classic-image-official-menu");pressRenderedButton(entry);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());QTRY_VERIFY((fileList=renderedList()));
    QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
    auto *search=findItem("paletteSearch");QVERIFY(search);QTRY_VERIFY(search->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Insert Image");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    const auto oldEpoch=session->documentEpoch();session->open(QUrl::fromLocalFile(source),true);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());QTRY_VERIFY_WITH_TIMEOUT(session->ready() && action->enabled,20000);QVERIFY(session->documentEpoch()!=oldEpoch);
    const auto chooseName=[&](const QString &name) {
      QVERIFY(commands->trigger("writer.insertImage"));QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());QTRY_VERIFY((fileList=renderedList()));
      const auto expected=QUrl::fromLocalFile(temporary.path()+"/"+name);
      QQuickItem *row=nullptr;QTRY_VERIFY((row=rowNamed(fileList,name)));
      // Qt's public AbstractButton::click() exercises the rendered delegate's
      // clicked -> highlightFile path without carrying QTest's synthetic
      // double-click state across earlier picker rows. A doubleClicked signal
      // would choose the file and destroy the dialog before the explicit
      // accept-button keyboard/mouse paths below can be verified.
      if(selectedFile()!=expected) {
        row->ensurePolished();
        QVERIFY(row->isVisible() && row->width()>0 && row->height()>0);
        QVERIFY(QMetaObject::invokeMethod(row,"click"));
      }
      QTRY_COMPARE(selectedFile(),expected);
    };
    auto n=rejected.size();chooseName(QFileInfo(invalid.fileName()).fileName());if(QTest::currentTestFailed())return;
    auto *accept=standardRoleButton(window->contentItem(),0);QVERIFY(accept);pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(rejected.size(),n+1,10000);QTRY_VERIFY(!session->dirty());QVERIFY(session->ready());QCOMPARE(bytes(source),original);
    auto *notice=findItem("documentErrorNotice");QVERIFY(notice);QTRY_VERIFY(notice->isVisible());QCOMPARE(notice->property("severity").toString(),QString("error"));capture("classic-image-invalid-notice");
    const auto hasImagePixels=[&] {
      const auto frame=window->grabWindow();if(frame.isNull())return false;
      const auto r=document->mapRectToScene(document->boundingRect());const auto scale=window->devicePixelRatio();
      const auto crop=QRect(qRound(r.x()*scale),qRound(r.y()*scale),qRound(r.width()*scale),qRound(r.height()*scale)).intersected(frame.rect());
      int red=0,green=0;for(int y=crop.top();y<=crop.bottom();++y)for(int x=crop.left();x<=crop.right();++x) {const auto c=frame.pixelColor(x,y);red+=c.red()>180 && c.green()<100 && c.blue()<100;green+=c.green()>120 && c.red()<80 && c.blue()<130;}
      return red>1000 && green>1000;
    };
    int from=results.size();chooseName(QFileInfo(png).fileName());if(QTest::currentTestFailed())return;
    // OpenFile has no filename editor: select the actual rendered PNG row,
    // then Tab to its standard accept button and Return.
    QTRY_COMPARE(selectedFile(),QUrl::fromLocalFile(png));
    accept=standardRoleButton(window->contentItem(),0);QVERIFY(accept);
    for(int i=0;i<8 && !accept->hasActiveFocus();++i)QTest::keyClick(window,Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());QTest::keyClick(window,Qt::Key_Return);
    const auto insertedReceipt=[&] {for(int i=from;i<results.size();++i){const auto r=QJsonDocument::fromJson(results[i][0].toByteArray()).object();if(r["commandName"]==QString(".uno:InsertGraphic") && r["success"]==true)return true;}return false;};
    QTRY_VERIFY_WITH_TIMEOUT(insertedReceipt(),10000);QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->graphicSelectionSizeAvailable(),10000);
    auto *sizeStatus=findItem("statusObjectSize");QVERIFY(sizeStatus);
    QTRY_VERIFY(sizeStatus->isVisible());
    auto *sizeText=findItem("statusObjectSizeText");QVERIFY(sizeText);
    const auto selectedBounds=session->graphicSelectionBounds();
    const auto selectedUnit=session->horizontalRulerUnit();
    QVERIFY(selectedUnit==QStringLiteral("cm") ||
            selectedUnit==QStringLiteral("\""));
    const auto metric=[&](qreal twips) {
      const auto value=selectedUnit==QStringLiteral("cm")
          ? twips*2.54/1440.0 : twips/1440.0;
      return QLocale().toString(value,'f',2);
    };
    const auto expectedSizeText=metric(selectedBounds.width())+
        QStringLiteral(" x ")+metric(selectedBounds.height());
    QTRY_COMPARE(sizeText->property("text").toString(),expectedSizeText);
    const auto sizeAccessible=QAccessible::queryAccessibleInterface(sizeStatus);
    QVERIFY(sizeAccessible);
    QVERIFY(sizeAccessible->text(QAccessible::Name).startsWith("Object size: "));
    QVERIFY(sizeAccessible->text(QAccessible::Name).endsWith(" in") ||
            sizeAccessible->text(QAccessible::Name).endsWith(" cm"));
    QVERIFY(sizeStatus->width()>=96 && sizeStatus->width()<=160);
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_VERIFY(sizeAccessible->text(QAccessible::Name)
                    .startsWith(QString::fromUtf8("对象尺寸：")));
    QVERIFY(sizeAccessible->text(QAccessible::Name)
                .endsWith(selectedUnit==QStringLiteral("cm")
                              ? QString::fromUtf8("厘米")
                              : QString::fromUtf8("英寸")));
    QTRY_COMPARE(sizeText->property("text").toString(),expectedSizeText);
    capture("classic-image-size-status-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_VERIFY(sizeAccessible->text(QAccessible::Name)
                    .startsWith(QStringLiteral("Object size: ")));
    QTRY_VERIFY(!action->enabled && !tool->isEnabled());QVERIFY(!commands->trigger("writer.insertImage"));QCOMPARE(saved.size(),0);
    QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);capture("classic-image-inserted");QTRY_VERIFY(document->hasActiveFocus());
    const auto inserted=temporary.path()+"/image UI inserted.odt",undo=temporary.path()+"/image UI undo.odt",redo=temporary.path()+"/image UI redo.odt",reopened=temporary.path()+"/image UI reopened.odt";
    n=saved.size();session->save(QUrl::fromLocalFile(inserted));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());QCOMPARE(bytes(source),original);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);QVERIFY(commands->trigger("edit.undo"));QTRY_VERIFY_WITH_TIMEOUT(!hasImagePixels(),10000);
    n=saved.size();session->save(QUrl::fromLocalFile(undo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);QVERIFY(commands->trigger("edit.redo"));QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);
    n=saved.size();session->save(QUrl::fromLocalFile(redo));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    session->close();QTRY_VERIFY(!session->ready());const auto retired=temporary.path()+"/UI retired.png";QVERIFY(QFile::rename(png,retired));QVERIFY(!QFile::exists(png));
    session->open(QUrl::fromLocalFile(redo));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);capture("classic-image-offline-reopened");
    n=saved.size();session->save(QUrl::fromLocalFile(reopened));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool());
    // Continue ordinary typing after the image workflow, using actual keys.
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());QTest::keyClick(window,Qt::Key_Escape);QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTRY_VERIFY(!session->graphicSelectionSizeAvailable());
    QTRY_VERIFY(!sizeStatus->isVisible());
    QTRY_VERIFY(session->imageInsertionAvailable());QGuiApplication::clipboard()->setText(" Continue 中文");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());const auto continued=temporary.path()+"/image UI continued.odt";
    n=saved.size();session->save(QUrl::fromLocalFile(continued));QTRY_COMPARE_WITH_TIMEOUT(saved.size(),n+1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(continued));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QTRY_VERIFY_WITH_TIMEOUT(hasImagePixels(),10000);capture("classic-image-continued-typing");
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_image_insertion.py"),fixture,retired,inserted,undo,redo,reopened,continued});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if(const auto evidence=qEnvironmentVariable("LM_IMAGE_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));for(const auto &path:{source,retired,inserted,undo,redo,reopened,continued})QVERIFY(QFile::copy(path,evidence+"/"+QFileInfo(path).fileName()));
      QFile result(evidence+"/ui-odf-check.json");QVERIFY(result.open(QIODevice::WriteOnly));result.write(oracle.readAllStandardOutput());
    }
    const auto readonly=temporary.path()+"/readonly Image UI.odt";QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),readonly));const auto roBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !action->enabled && !tool->isEnabled());emit session->commandState(".uno:InsertGraphic","enabled");QVERIFY(!action->enabled && !commands->trigger("writer.insertImage"));
    QVERIFY(!session->dirty());QCOMPARE(bytes(readonly),roBytes);capture("classic-image-readonly");
  }
  void classicReplaceImageEntry() {
    configure(0, 1, false, false, "en", 0);
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/Replace Image UI source.odt";
    const auto png = temporary.path() + "/Replace Image UI original.png";
    QVERIFY(QFile::copy(fixture, source));
    QImage image(160, 96, QImage::Format_ARGB32);
    image.fill(QColor(196, 46, 68));
    QVERIFY(image.save(png, "PNG"));
    session->open(QUrl::fromLocalFile(source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-replace-image-failure", true);
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
    });
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->imageInsertionAvailable(),
                             20000);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == name)
          return true;
      return false;
    };
    auto from = results.size();
    session->command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    from = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY(receipt(".uno:InsertGraphic", from));
    auto *action = commands->get("writer.replaceImage");
    QTRY_VERIFY_WITH_TIMEOUT(action && action->enabled &&
                                 session->imageReplacementAvailable(),
                             10000);
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    const auto menus = scriptVariant(chrome->property("menus")).toList();
    int formatIndex = -1;
    for (int i = 0; i < menus.size(); ++i)
      if (menus[i].toMap()["uno"] == QString(".uno:FormatMenu"))
        formatIndex = i;
    QVERIFY(formatIndex >= 0);
    const auto openReplaceEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem(QString("classic-menu-%1").arg(formatIndex)));
      auto *list = findItem("classicMenuEntries");
      if (!list)
        return nullptr;
      const auto formatItems = scriptVariant(chrome->property("currentItems")).toList();
      int imageMenuIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (formatItems[i].toMap()["uno"] ==
            QString(".uno:FormatImageMenu"))
          imageMenuIndex = i;
      if (imageMenuIndex < 0)
        return nullptr;
      list->setProperty("currentIndex", imageMenuIndex);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      QElapsedTimer wait;
      wait.start();
      while (chrome->property("menuTitle").toString() != QString("Image") &&
             wait.elapsed() < 5000) {
        QCoreApplication::processEvents();
        QTest::qWait(10);
      }
      if (chrome->property("menuTitle").toString() != QString("Image"))
        return nullptr;
      return findItem("classic-menu-entry-writer.replaceImage");
    };
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = openReplaceEntry()) && entry->isVisible());
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Replace Image"));
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    const auto imageItems = scriptVariant(chrome->property("currentItems")).toList();
    int replaceIndex = -1;
    for (int i = 0; i < imageItems.size(); ++i)
      if (imageItems[i].toMap()["registryId"] ==
          QString("writer.replaceImage"))
        replaceIndex = i;
    QVERIFY(replaceIndex >= 0);
    menuList->setProperty("currentIndex", replaceIndex);
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QPointer<QObject> picker;
    QTRY_VERIFY((picker = window->property("imageInsertionDialog")
                              .value<QObject *>()) &&
                picker->property("visible").toBool());
    QCOMPARE(picker->objectName(), QString("imageReplacementDialog"));
    QCOMPARE(picker->property("title").toString(), QString("Replace Image"));
    QCOMPARE(picker->property("requestEpoch").toULongLong(),
             session->documentEpoch());
    QCOMPARE(picker->property("requestGraphicGeneration").toULongLong(),
             session->graphicSelectionGeneration());
    configure(0, 1, false, false, "zh", 0);
    QTRY_COMPARE(picker->property("title").toString(), QString("替换图像"));
    configure(0, 1, false, false, "en", 0);
    QTRY_COMPARE(picker->property("title").toString(),
                 QString("Replace Image"));
    capture("classic-replace-image-picker-keyboard", true);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY((entry = openReplaceEntry()) && entry->isEnabled());
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = window->property("imageInsertionDialog")
                              .value<QObject *>()) &&
                picker->property("visible").toBool());
    capture("classic-replace-image-picker-mouse", true);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    auto *document = window->findChild<QQuickItem *>("documentView");
    QVERIFY(document);
    QTRY_VERIFY(document->hasActiveFocus());

    from = results.size();
    session->command(".uno:GoToEndOfDoc");
    QTRY_VERIFY(receipt(".uno:GoToEndOfDoc", from));
    QTRY_VERIFY(!action->enabled && !session->imageReplacementAvailable());
    QTRY_VERIFY((entry = openReplaceEntry()) && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    pressRenderedButton(entry);
    QTest::keyClick(window, Qt::Key_Return);
    QVERIFY(!window->property("imageInsertionDialog").value<QObject *>());
  }
  void classicDocumentInsertionWorkflow() {
    configure(0, 1, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto target = temporary.path() + "/Text from File target 中文.odt";
    const auto importedName = QStringLiteral("Imported document 中文.odt");
    const auto imported = temporary.path() + "/" + importedName;
    const auto rememberedFolder = temporary.path() + "/profile";
    const auto rememberedImported = rememberedFolder + "/" + importedName;
    QVERIFY(QDir().mkpath(rememberedFolder));
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        target));
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"),
                        imported));
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"),
                        rememberedImported));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(target);
    QVERIFY(!original.isEmpty());
    session->open(QUrl::fromLocalFile(target));
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentInsertionAvailable(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    auto *action = commands->get("writer.insertDocument");
    QVERIFY(action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:InsertDoc"));
    QCOMPARE(action->label, QString("Text from File..."));
    QSignalSpy inserted(session.get(),
                        &lm::DocumentSession::documentInsertionFinished);
    QPointer<QObject> picker;
    const auto currentPicker = [&] {
      return window->property("documentInsertionDialog").value<QObject *>();
    };
    const auto renderedList = [&]() -> QQuickItem * {
      for (auto *item : window->findChildren<QQuickItem *>(
               "fileDialogListView")) {
        if (item->isVisible() && item->window() == window) {
          waitForFilePickerModel(item);
          return item;
        }
      }
      return nullptr;
    };
    const auto rowNamed = [&](QQuickItem *list,
                              const QString &name) -> QQuickItem * {
      const auto visit = [&](auto &&self, QQuickItem *item) -> QQuickItem * {
        if (item->isVisible() &&
            item->objectName().startsWith("fileDialogDelegate") &&
            item->property("fileName").toString() == name)
          return item;
        for (auto *child : item->childItems())
          if (auto *found = self(self, child))
            return found;
        return nullptr;
      };
      return visit(visit, list);
    };
    const auto positionRowNamed = [&](QQuickItem *list,
                                      const QString &name) {
      auto *model = qobject_cast<QAbstractItemModel *>(
          list->property("model").value<QObject *>());
      QVERIFY(model);
      int fileNameRole = -1;
      const auto roles = model->roleNames();
      for (auto it = roles.cbegin(); it != roles.cend(); ++it) {
        if (it.value() == QByteArrayLiteral("fileName")) {
          fileNameRole = it.key();
          break;
        }
      }
      QVERIFY(fileNameRole >= 0);
      int targetIndex = -1;
      for (int row = 0; row < model->rowCount(); ++row) {
        if (model->data(model->index(row, 0), fileNameRole).toString() ==
            name) {
          targetIndex = row;
          break;
        }
      }
      QVERIFY(targetIndex >= 0);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, targetIndex),
                                        Q_ARG(int, 0)));
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-document-insertion-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    const auto menus = scriptVariant(chrome->property("menus")).toList();
    int insertIndex = -1;
    for (int i = 0; i < menus.size(); ++i)
      if (menus[i].toMap()["uno"] == QString(".uno:InsertMenu"))
        insertIndex = i;
    QVERIFY(insertIndex >= 0);
    auto *insertMenu = findItem(QString("classic-menu-%1").arg(insertIndex));
    QVERIFY(insertMenu);
    pressRenderedButton(insertMenu);
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertDocument")) &&
                entry->isVisible());
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Text from File..."));
    QVERIFY(!accessible->state().disabled);
    capture("classic-document-insertion-menu");
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    const auto currentItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int documentIndex = -1;
    for (int i = 0; i < currentItems.size(); ++i)
      if (currentItems[i].toMap()["registryId"] ==
          QString("writer.insertDocument"))
        documentIndex = i;
    QVERIFY(documentIndex >= 0);
    menuList->setProperty("currentIndex", documentIndex);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, documentIndex),
                                      Q_ARG(int, 0)));
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTRY_COMPARE(menuList->property("currentItem").value<QQuickItem *>(),
                 entry);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QCOMPARE(picker->property("fileMode").toInt(), 0);
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{"OpenDocument Text (*.odt)"});
    QCOMPARE(picker->property("title").toString(),
             QString("Text from File..."));
    // Qt's FileDialog remembers the last folder used by a previous chooser.
    // Keep an identical controlled ODT in both valid starting folders so this
    // workflow can test the rendered row without writing currentFolder on an
    // already-open dialog (unsupported and crash-prone in Qt 6.11.2).
    const auto currentFolder = QDir::cleanPath(
        picker->property("currentFolder").toUrl().toLocalFile());
    QVERIFY(currentFolder == QDir::cleanPath(temporary.path()) ||
            currentFolder == QDir::cleanPath(rememberedFolder));
    const auto selectedImport = QDir(currentFolder).filePath(importedName);
    QQuickItem *fileList = nullptr;
    QTRY_VERIFY((fileList = renderedList()));
    positionRowNamed(fileList, importedName);
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = rowNamed(fileList, importedName)));
    pressRenderedButton(row);
    QTRY_COMPARE(picker->property("selectedFile").toUrl(),
                 QUrl::fromLocalFile(selectedImport));
    capture("classic-document-insertion-picker", true);
    auto *accept = standardRoleButton(window->contentItem(), 0);
    QVERIFY(accept);
    for (int i = 0; i < 8 && !accept->hasActiveFocus(); ++i)
      QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(inserted.size(), 1, 20000);
    QVERIFY2(inserted.last()[2].toBool(),
             qPrintable(inserted.last()[3].toString()));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(bytes(target), original);
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-document-insertion-applied");

    const auto epoch = session->documentEpoch();
    QVERIFY(commands->trigger("writer.insertDocument"));
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    session->open(QUrl::fromLocalFile(target), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->documentEpoch() != epoch);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(inserted.size(), 1);

    const auto readonly = temporary.path() + "/readonly Text from File.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly mixed script.odt"),
                        readonly));
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!action->enabled &&
            !commands->trigger("writer.insertDocument"));
    pressRenderedButton(insertMenu);
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-writer.insertDocument")) &&
                entry->isVisible());
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    pressRenderedButton(entry);
    menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    menuList->setProperty("currentIndex", documentIndex);
    menuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!currentPicker());
    // A disabled menu entry deliberately keeps the Classic popup open. Close
    // it through the real keyboard path so the next workflow does not spend
    // its first toolbar click merely dismissing this test's popup.
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!entry || !entry->isVisible());
    QTRY_VERIFY(insertMenu->hasActiveFocus());
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-document-insertion-readonly");
  }
  void classicPdfExportWorkflow() {
    configure(0,0,false,false,"en");window->resize(1440,900);
    window->setProperty("designMode",false);window->setProperty("scaleMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source=temporary.path()+"/PDF UI source 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("mixed script formatting.odt"),source));
    const auto bytes=[](const QString &path) {QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();};
    const auto original=bytes(source);
    session->open(QUrl::fromLocalFile(source));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView");QVERIFY(document);
    document->forceActiveFocus();QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy exported(session.get(),&lm::DocumentSession::exportedPdf),saved(session.get(),&lm::DocumentSession::saved);
    QPointer<QObject> picker;
    const auto currentPicker=[&] {return window->property("pdfExportDialog").value<QObject *>();};
    const auto cleanup=qScopeGuard([&] {
      if (QTest::currentTestFailed()) capture("pdf-export-failure");
      if (auto *dialog=currentPicker()) QMetaObject::invokeMethod(dialog,"close");
      if (auto *dialog=window->findChild<QObject *>("unsavedDocumentDialog")) QMetaObject::invokeMethod(dialog,"close");
      session->close(true);QCoreApplication::processEvents();
    });
    auto *action=commands->get("file.exportPdf");QVERIFY(action && action->enabled);
    auto *tool=findItem("tool-file.exportPdf");QVERIFY(tool && tool->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(tool);QVERIFY(accessible);
    QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
    pressRenderedButton(tool);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QQuickItem *filename=nullptr;QTRY_VERIFY((filename=visibleFileNameField()));
    QCOMPARE(filename->window(),window);QCOMPARE(picker->property("fileMode").toInt(),2);
    QCOMPARE(picker->property("nameFilters").toStringList(),QStringList{"PDF Document (*.pdf)"});
    capture("classic-pdf-export-picker",true,filename->window());
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(exported.isEmpty() && saved.isEmpty() && !session->dirty());QCOMPARE(bytes(source),original);
    QSignalSpy selection(session.get(),&lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll");session->requestSelection();QTRY_VERIFY(!selection.isEmpty());
    session->paste("PDF export 中文\nSecond line");QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto url=session->documentUrl();const auto title=session->title();
    const auto target=temporary.path()+"/PDF UI exported 中文.pdf";
    const auto openPicker=[&] {
      QVERIFY(commands->trigger("file.exportPdf"));
      QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
      QTRY_VERIFY((filename=visibleFileNameField()));
    };
    const auto chooseName=[&](const QString &name) {
      filename->forceActiveFocus();QTRY_VERIFY(filename->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
      QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(),name);
    };
    const auto acceptPicker=[&] {
      auto *button=standardRoleButton(filename->window()->contentItem(),0);QVERIFY(button);
      pressRenderedButton(button);
    };
    openPicker();chooseName(QFileInfo(target).fileName());capture("classic-pdf-export-dirty-selection",true);
    acceptPicker();QTRY_COMPARE_WITH_TIMEOUT(exported.size(),1,10000);QVERIFY(exported.last()[0].toBool());
    QVERIFY(session->dirty() && !session->exportPending());QCOMPARE(saved.size(),0);QCOMPARE(bytes(source),original);
    QCOMPARE(session->documentUrl(),url);QCOMPARE(session->title(),title);QVERIFY(bytes(target).startsWith("%PDF-"));
    auto *notice=findItem("documentErrorNotice");QTRY_VERIFY(notice && notice->isVisible());
    QCOMPARE(notice->property("severity").toString(),QString("success"));
    QVERIFY(notice->property("text").toString().contains("Unsaved edits"));
    capture("classic-pdf-export-confirmed-unsaved");QTRY_VERIFY(document->hasActiveFocus());
    const auto before=bytes(target);
    openPicker();chooseName(QFileInfo(target).fileName());acceptPicker();
    QQuickItem *no=nullptr;QTRY_VERIFY((no=standardRoleButton(window->contentItem(),6)));
    capture("classic-pdf-export-overwrite",true);pressRenderedButton(no);
    QCOMPARE(bytes(target),before);QCOMPARE(exported.size(),1);QVERIFY(session->dirty());
    if (picker && picker->property("visible").toBool()) QMetaObject::invokeMethod(picker,"close");
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    // A real failure must reach the existing error notice without a Save ack.
    QFile blocker(temporary.path()+"/pdf-ui-blocker");QVERIFY(blocker.open(QIODevice::WriteOnly));blocker.write("owned blocker");blocker.close();
    openPicker();chooseName("pdf-ui-blocker/failure.pdf");acceptPicker();
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),2,10000);QVERIFY(!exported.last()[0].toBool());
    QVERIFY(session->dirty());QCOMPARE(saved.size(),0);QCOMPARE(bytes(source),original);
    QTRY_COMPARE(notice->property("severity").toString(),QString("error"));capture("classic-pdf-export-failure-notice");
    // Default export is independent of Save. Own helper signals make the busy
    // UI checks deterministic rather than racing a fast export completion.
#ifdef Q_OS_UNIX
    const auto pid=pid_t(session->engineProcessId());QVERIFY(pid>0);QVERIFY(::kill(pid,SIGSTOP)==0);
    const auto resume=qScopeGuard([&] {if(session->engineProcessId()==pid)::kill(pid,SIGCONT);});
#endif
    openPicker();chooseName(QFileInfo(target).fileName());acceptPicker();
    QQuickItem *yes=nullptr;QTRY_VERIFY((yes=standardRoleButton(window->contentItem(),5)));pressRenderedButton(yes);
#ifdef Q_OS_UNIX
    QTRY_VERIFY(session->exportPending());QVERIFY(!action->enabled && !commands->get("file.save")->enabled && !commands->get("file.saveAs")->enabled);
    session->close();auto *protection=window->findChild<QObject *>("unsavedDocumentDialog");QVERIFY(protection);
    QTRY_VERIFY(protection->property("visible").toBool());
    QVERIFY(!findItem("protectionSave")->isEnabled() && !findItem("protectionDiscard")->isEnabled());
    pressRenderedButton(findItem("protectionSave"));
    pressRenderedButton(findItem("protectionDiscard"));
    for(const auto name:{"protectionSave","protectionDiscard"}) {
      findItem(name)->forceActiveFocus();
      QTest::keyClick(window,Qt::Key_Return);QTest::keyClick(window,Qt::Key_Space);
    }
    QVERIFY(protection->property("visible").toBool() && session->ready() && session->dirty() && session->exportPending());
    QCOMPARE(saved.size(),0); QCOMPARE(exported.size(),2); QCOMPARE(bytes(source),original);
    QVERIFY(!window->property("waitingForSave").toBool());
    capture("classic-pdf-export-close-protection");pressRenderedButton(findItem("protectionCancel"));
    QTRY_VERIFY(!protection->property("visible").toBool());QVERIFY(session->ready());
    session->paste(" Later edit");QVERIFY(::kill(pid,SIGCONT)==0);
#else
    session->paste(" Later edit");
#endif
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(),3,10000);QVERIFY(exported.last()[0].toBool());
    QVERIFY(session->dirty());QCOMPARE(saved.size(),0);QCOMPARE(bytes(source),original);QCOMPARE(session->documentUrl(),url);
    QTRY_VERIFY(commands->get("file.save")->enabled);QVERIFY(commands->trigger("file.save"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000);QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),{QStringLiteral(LM_TEST_SCRIPTS "/verify_pdf_export.py"),target,source});
    QVERIFY(oracle.waitForFinished(10000));QVERIFY2(oracle.exitCode()==0,oracle.readAllStandardError().constData());
    if (const auto evidence=qEnvironmentVariable("LM_EXPORT_EVIDENCE");!evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));QVERIFY(QFile::copy(target,evidence+"/ui-pdf-export.pdf"));QVERIFY(QFile::copy(source,evidence+"/ui-save-after-pdf.odt"));
    }
    session->open(url);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(!session->dirty());
    selection.clear();commands->trigger("edit.selectAll");session->requestSelection();QTRY_VERIFY(!selection.isEmpty());
    QCOMPARE(selection.last()[0].toString().trimmed(),QString("PDF export 中文\nSecond line Later edit"));capture("classic-pdf-export-editable-reopened");
    // Palette and official nested menu use this Registry identity; the full
    // export-options command remains an explicitly disabled reference.
    document->forceActiveFocus();QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
    auto *search=findItem("paletteSearch");QTRY_VERIFY(search && search->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Export Directly as PDF");QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_Return);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());QTRY_VERIFY((filename=visibleFileNameField()));
    QTest::keyClick(filename->window(),Qt::Key_Escape);QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu=window->findChild<QObject *>("classicReferenceMenu");QVERIFY(menu);
    QTRY_VERIFY(menu->property("visible").toBool());
    auto *chrome=findItem("classicChrome");auto *entries=findItem("classicMenuEntries");QVERIFY(chrome && entries);
    // Derive the official row from the same immutable menu reference used by
    // the structural test; currentItems can be a converted QVariantList.
    const auto menus=chrome->property("menus").value<QJSValue>().toVariant().toList();QVERIFY(!menus.isEmpty());
    const auto list=menus.first().toMap()["children"].toList();int exportIndex=-1;
    for(int i=0;i<list.size();++i) if(list[i].toMap()["uno"].toString()==".uno:ExportAsMenu") exportIndex=i;
    QVERIFY(exportIndex>=0);QVERIFY(QMetaObject::invokeMethod(entries,"positionViewAtIndex",Q_ARG(int,exportIndex),Q_ARG(int,0)));
    QQuickItem *submenu=nullptr;QTRY_VERIFY((submenu=findItem("classic-menu-entry-.uno:ExportAsMenu")) && submenu->isVisible());pressRenderedButton(submenu);
    QQuickItem *entry=nullptr;QTRY_VERIFY((entry=findItem("classic-menu-entry-file.exportPdf")) && entry->isVisible());
    QVERIFY(!findItem("classic-menu-entry-.uno:ExportToPDF")->isEnabled());capture("classic-pdf-export-official-menu");pressRenderedButton(entry);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    const auto epoch=session->documentEpoch();session->open(url);QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->documentEpoch()!=epoch);QTRY_VERIFY(!picker || !picker->property("visible").toBool());QCOMPARE(exported.size(),3);
    const auto readonly=temporary.path()+"/readonly PDF UI.odt";QVERIFY(QFile::copy(dir.filePath("readonly formatting.odt"),readonly));
    const auto readonlyBytes=bytes(readonly);session->open(QUrl::fromLocalFile(readonly));QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);QVERIFY(session->readOnly() && action->enabled);
    openPicker();chooseName("readonly UI.pdf");acceptPicker();QTRY_COMPARE_WITH_TIMEOUT(exported.size(),4,10000);QVERIFY(exported.last()[0].toBool());
    QVERIFY(session->readOnly() && !session->dirty());QCOMPARE(bytes(readonly),readonlyBytes);QCOMPARE(session->documentUrl(),QUrl::fromLocalFile(readonly));capture("classic-pdf-export-readonly");
    for(const auto useEnter:{true,false}) {
      const auto name=useEnter ? QString("keyboard PDF Enter 中文.pdf") : QString("keyboard PDF Space 中文.pdf");
      const auto expected=QUrl::fromLocalFile(temporary.path()+"/"+name);
      openPicker();chooseName(name); const auto count=exported.size();
      if(useEnter) {
        QTest::keyClick(filename->window(),Qt::Key_Return);
        QTRY_COMPARE(picker->property("selectedFile").toUrl(),expected);
        QCOMPARE(exported.size(),count);
      }
      auto *saveButton=standardRoleButton(filename->window()->contentItem(),0);QVERIFY(saveButton);
      for(int i=0;i<8 && !saveButton->hasActiveFocus();++i) QTest::keyClick(filename->window(),Qt::Key_Tab);
      QTRY_VERIFY(saveButton->hasActiveFocus());
      QTest::keyClick(filename->window(),useEnter ? Qt::Key_Return : Qt::Key_Space);
      QTRY_COMPARE_WITH_TIMEOUT(exported.size(),count+1,10000);
      QVERIFY(exported.last()[0].toBool());QCOMPARE(exported.last()[1].toUrl(),expected);
      QVERIFY(bytes(expected.toLocalFile()).startsWith("%PDF-"));QCOMPARE(bytes(readonly),readonlyBytes);
      QCOMPARE(session->documentUrl(),QUrl::fromLocalFile(readonly));QVERIFY(session->readOnly() && !session->dirty());
    }
    session->close();QTRY_VERIFY(!session->ready());QVERIFY(!action->enabled);QTRY_VERIFY(currentPicker()==nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("pdfExportDialog").size(),0);
  }

  void classicEpubExportWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/EPUB UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *action = commands->get("file.exportEpub");
    QVERIFY(document && action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:ExportDirectToEPUB"));
    QVERIFY(!commands->get(".uno:ExportToEPUB"));
    QSignalSpy exported(session.get(), &lm::DocumentSession::exportedEpub);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QPointer<QObject> picker;
    const auto currentPicker = [&] {
      return window->property("epubExportDialog").value<QObject *>();
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("epub-export-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    QQuickItem *filename = nullptr;
    const auto openPicker = [&] {
      QVERIFY(commands->trigger("file.exportEpub"));
      QTRY_VERIFY((picker = currentPicker()) &&
                  picker->property("visible").toBool());
      QTRY_VERIFY((filename = visibleFileNameField()));
      QCOMPARE(filename->window(), window);
      QCOMPARE(picker->property("fileMode").toInt(), 2);
      QCOMPARE(picker->property("nameFilters").toStringList(),
               QStringList{uiLanguage->locale() == "zh_CN"
                               ? QString::fromUtf8(
                                     "EPUB 电子书文档 (*.epub)")
                               : QString("EPUB Document (*.epub)")});
      QCOMPARE(picker->property("defaultSuffix").toString(),
               QString("epub"));
    };
    const auto chooseName = [&](const QString &name) {
      filename->forceActiveFocus();
      QTRY_VERIFY(filename->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(), Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(filename->window(), Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(), name);
    };
    const auto acceptPicker = [&] {
      auto *button = standardRoleButton(filename->window()->contentItem(), 0);
      QVERIFY(button);
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible &&
              !accessible->text(QAccessible::Name).isEmpty());
      pressRenderedButton(button);
    };

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    openPicker();
    capture("classic-epub-export-picker", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(exported.isEmpty() && saved.isEmpty() && !session->dirty());
    QCOMPARE(bytes(source), original);

    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll");
    session->requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    session->paste("EPUB UI export 中文\nSecond line");
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto url = session->documentUrl();
    const auto title = session->title();
    const auto target = temporary.path() + "/EPUB UI exported 中文.epub";
    openPicker();
    chooseName(QFileInfo(target).fileName());
    capture("classic-epub-export-dirty-selection", true, filename->window());
    acceptPicker();
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(session->dirty() && !session->exportPending());
    QCOMPARE(saved.size(), 0);
    QCOMPARE(bytes(source), original);
    QCOMPARE(session->documentUrl(), url);
    QCOMPARE(session->title(), title);
    QVERIFY(bytes(target).startsWith("PK"));
    auto *notice = findItem("documentErrorNotice");
    QTRY_VERIFY(notice && notice->isVisible());
    QCOMPARE(notice->property("severity").toString(), QString("success"));
    QVERIFY(notice->property("text").toString().contains("Unsaved edits"));
    capture("classic-epub-export-confirmed-unsaved");
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_epub_export.py"),
                  target, QStringLiteral("--epub-only"),
                  QString::fromUtf8("EPUB UI export 中文 Second line")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // The official File > Export As submenu owns both EPUB commands. The
    // options dialog remains a disabled reference; the direct command opens
    // the application-owned typed picker and preserves focus on cancel.
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    auto *chrome = findItem("classicChrome");
    auto *entries = findItem("classicMenuEntries");
    QVERIFY(chrome && entries);
    const auto menus =
        chrome->property("menus").value<QJSValue>().toVariant().toList();
    QVERIFY(!menus.isEmpty());
    const auto fileItems = menus.first().toMap()["children"].toList();
    int exportIndex = -1;
    for (int i = 0; i < fileItems.size(); ++i)
      if (fileItems[i].toMap()["uno"].toString() == ".uno:ExportAsMenu")
        exportIndex = i;
    QVERIFY(exportIndex >= 0);
    QVERIFY(QMetaObject::invokeMethod(entries, "positionViewAtIndex",
                                      Q_ARG(int, exportIndex), Q_ARG(int, 0)));
    QQuickItem *submenu = nullptr;
    QTRY_VERIFY((submenu =
                     findItem("classic-menu-entry-.uno:ExportAsMenu")) &&
                submenu->isVisible());
    pressRenderedButton(submenu);
    auto *optionsEntry = findItem("classic-menu-entry-.uno:ExportToEPUB");
    QQuickItem *entry = nullptr;
    QTRY_VERIFY(optionsEntry && optionsEntry->isVisible() &&
                (entry = findItem("classic-menu-entry-file.exportEpub")) &&
                entry->isVisible());
    QVERIFY(!optionsEntry->isEnabled() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible &&
            !entryAccessible->text(QAccessible::Name).isEmpty());
    capture("classic-epub-export-official-menu");
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());

    // A picker opened for one epoch cannot export a replacement document.
    openPicker();
    const auto pickerEpoch = session->documentEpoch();
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != pickerEpoch,
                             20000);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(exported.size(), 1);

    const auto readOnly = temporary.path() + "/readonly EPUB UI.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly formatting.odt"),
                        readOnly));
    const auto readOnlyBytes = bytes(readOnly);
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(action->enabled);
    const auto readOnlyTarget = temporary.path() + "/readonly UI.epub";
    openPicker();
    chooseName(QFileInfo(readOnlyTarget).fileName());
    auto *saveButton = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    for (int i = 0; i < 8 && !saveButton->hasActiveFocus(); ++i)
      QTest::keyClick(filename->window(), Qt::Key_Tab);
    QTRY_VERIFY(saveButton->hasActiveFocus());
    QTest::keyClick(filename->window(), Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 2, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), QUrl::fromLocalFile(readOnlyTarget));
    QVERIFY(session->readOnly() && !session->dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(readOnly));
    QVERIFY(bytes(readOnlyTarget).startsWith("PK"));
    capture("classic-epub-export-readonly");
    configure(0, 0, false, false, "zh");
    QTRY_COMPARE(notice->property("text").toString(),
                 QString::fromUtf8("EPUB 已导出。"));
    configure(0, 0, false, false, "en");
    QTRY_COMPARE(notice->property("text").toString(),
                 QString("EPUB exported."));
    configure(0, 0, false, false, "zh");
    openPicker();
    QTRY_COMPARE(picker->property("title").toString(),
                 QString::fromUtf8("直接导出为 EPUB"));
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{QString::fromUtf8("EPUB 电子书文档 (*.epub)")});
    capture("classic-epub-export-zh-cn", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    configure(0, 0, false, false, "en");
    session->close();
    QTRY_VERIFY(!session->ready());
    QVERIFY(!action->enabled);
    QTRY_VERIFY(currentPicker() == nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("epubExportDialog").size(),
                 0);
  }

  void classicHtmlExportWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/HTML UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *action = commands->get("file.exportHtml");
    QVERIFY(document && chrome && action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:ExportTo"));
    QSignalSpy exported(session.get(), &lm::DocumentSession::exportedHtml);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy chooser(commands.get(),
                       &lm::CommandRegistry::exportHtmlRequested);
    QPointer<QObject> picker;
    QQuickItem *filename = nullptr;
    const auto currentPicker = [&] {
      return window->property("htmlExportDialog").value<QObject *>();
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("html-export-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    const auto openPicker = [&] {
      QVERIFY(commands->trigger("file.exportHtml"));
      QTRY_VERIFY((picker = currentPicker()) &&
                  picker->property("visible").toBool());
      QTRY_VERIFY((filename = visibleFileNameField()));
      QCOMPARE(filename->window(), window);
      QCOMPARE(picker->property("fileMode").toInt(), 2);
      QCOMPARE(picker->property("nameFilters").toStringList(),
               QStringList{uiLanguage->locale() == "zh_CN"
                               ? QString::fromUtf8("HTML 文档 (*.html)")
                               : QString("HTML Document (*.html)")});
      QCOMPARE(picker->property("defaultSuffix").toString(),
               QString("html"));
    };
    const auto chooseName = [&](const QString &name) {
      filename->forceActiveFocus();
      QTRY_VERIFY(filename->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(), Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(filename->window(), Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(), name);
    };

    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    openPicker();
    capture("classic-html-export-picker", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(exported.isEmpty() && saved.isEmpty() && !session->dirty());

    // The original Classic File > Export... row is the bounded HTML entry;
    // generated reference data and row order remain untouched.
    pressRenderedButton(findItem("classic-menu-0"));
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    const auto mappedItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int mappedIndex = -1;
    for (int i = 0; i < mappedItems.size(); ++i) {
      const auto item = mappedItems[i].toMap();
      if (item.value("uno").toString() == ".uno:ExportTo") {
        mappedIndex = i;
        QCOMPARE(item.value("registryId").toString(),
                 QString("file.exportHtml"));
        QCOMPARE(item.value("order").toInt(), 22);
        break;
      }
    }
    QVERIFY(mappedIndex >= 0);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, mappedIndex),
                                      Q_ARG(int, 0)));
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-file.exportHtml")) &&
                entry->isVisible() && entry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(entryAccessible);
    QCOMPARE(entryAccessible->text(QAccessible::Name), QString("Export..."));
    capture("classic-html-export-official-menu");
    pressRenderedButton(entry);
    QTRY_COMPARE(chooser.size(), 2); // direct picker, then Classic menu row
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());

    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    QVERIFY(commands->trigger("edit.selectAll"));
    session->requestSelection();
    QTRY_VERIFY(!selection.isEmpty());
    session->paste(QStringLiteral("HTML UI export 中文\nSecond line"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    const auto url = session->documentUrl();
    const auto title = session->title();
    const auto target = temporary.path() + "/HTML UI exported 中文.html";
    openPicker();
    chooseName(QFileInfo(target).fileName());
    auto *saveButton = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    auto *saveAccessible = QAccessible::queryAccessibleInterface(saveButton);
    QVERIFY(saveAccessible &&
            !saveAccessible->text(QAccessible::Name).isEmpty());
    for (int i = 0; i < 8 && !saveButton->hasActiveFocus(); ++i)
      QTest::keyClick(filename->window(), Qt::Key_Tab);
    QTRY_VERIFY(saveButton->hasActiveFocus());
    capture("classic-html-export-dirty-selection", true,
            filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 1, 10000);
    QVERIFY(exported.last()[0].toBool());
    QCOMPARE(exported.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(session->dirty() && !session->exportPending());
    QCOMPARE(saved.size(), 0);
    QCOMPARE(bytes(source), original);
    QCOMPARE(session->documentUrl(), url);
    QCOMPARE(session->title(), title);
    QVERIFY(bytes(target).contains("HTML UI export"));
    QVERIFY(bytes(target).contains(QStringLiteral("中文").toUtf8()));
    auto *notice = findItem("documentErrorNotice");
    QTRY_VERIFY(notice && notice->isVisible());
    QCOMPARE(notice->property("severity").toString(), QString("success"));
    QVERIFY(notice->property("text").toString().contains("Unsaved edits"));
    capture("classic-html-export-confirmed-unsaved");

    configure(0, 0, false, false, "zh");
    QTRY_COMPARE(notice->property("text").toString(),
                 QString::fromUtf8("HTML 已导出。可编辑文档中仍有未保存的更改。"));
    openPicker();
    QTRY_COMPARE(picker->property("title").toString(),
                 QString::fromUtf8("导出为 HTML"));
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{QString::fromUtf8("HTML 文档 (*.html)")});
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    configure(0, 0, false, false, "en");

    // An already-open picker belongs to its document epoch and must close
    // before a replacement document can be exported.
    openPicker();
    const auto pickerEpoch = session->documentEpoch();
    session->open(url, true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentEpoch() != pickerEpoch,
                             20000);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(exported.size(), 1);

    const auto readOnly = temporary.path() + "/readonly HTML UI.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly formatting.odt"),
                        readOnly));
    const auto readOnlyBytes = bytes(readOnly);
    session->open(QUrl::fromLocalFile(readOnly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(action->enabled);
    const auto readOnlyTarget = temporary.path() + "/readonly UI.html";
    openPicker();
    chooseName(QFileInfo(readOnlyTarget).fileName());
    saveButton = standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    pressRenderedButton(saveButton);
    QTRY_COMPARE_WITH_TIMEOUT(exported.size(), 2, 10000);
    QVERIFY(exported.last()[0].toBool());
    QVERIFY(session->readOnly() && !session->dirty());
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(readOnly));
    capture("classic-html-export-readonly");
    session->close();
    QTRY_VERIFY(!session->ready());
    QVERIFY(!action->enabled);
    QTRY_COMPARE(window->findChildren<QObject *>("htmlExportDialog").size(),
                 0);
  }

  void classicSaveCopyWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/Save Copy UI source 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(source);
    QVERIFY(!sourceBytes.isEmpty());
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *action = commands->get("file.saveCopy");
    QVERIFY(document && chrome && action && action->enabled);
    QCOMPARE(action->uno, QString(".uno:SaveACopy"));
    QCOMPARE(action->label, QString("Save a Copy..."));
    QVERIFY(action->shortcut.isEmpty());
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());

    QSignalSpy copied(session.get(), &lm::DocumentSession::savedCopy);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QPointer<QObject> picker;
    const auto currentPicker = [&]() -> QObject * {
      return window->property("saveCopyDialog").value<QObject *>();
    };
    const auto typeFileName = [&](QQuickItem *field, const QString &name) {
      field->forceActiveFocus();
      QTRY_VERIFY(field->hasActiveFocus());
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(field->window(), Qt::Key_A, Qt::ControlModifier);
      QTest::keyClick(field->window(), Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(field->property("text").toString(), name);
    };
    const auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-save-copy-failure");
      if (auto *dialog = currentPicker())
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
      QCoreApplication::processEvents();
    });

    // Preserve the generated official reference and prove that the display
    // mapping connects the original Writer row at its original order.
    const auto menus = scriptVariant(chrome->property("menus")).toList();
    int fileMenuIndex = -1;
    QVariantList fileItems;
    for (int i = 0; i < menus.size(); ++i) {
      const auto menu = menus[i].toMap();
      if (menu.value("uno").toString() == ".uno:PickList") {
        fileMenuIndex = i;
        fileItems = menu.value("children").toList();
        break;
      }
    }
    QVERIFY(fileMenuIndex >= 0);
    int officialIndex = -1;
    for (int i = 0; i < fileItems.size(); ++i) {
      const auto item = fileItems[i].toMap();
      if (item.value("uno").toString() == ".uno:SaveACopy") {
        officialIndex = i;
        QCOMPARE(item.value("order").toInt(), 15);
        QCOMPARE(item.value("label").toString(), QString("Save a Copy..."));
        QCOMPARE(item.value("attributes").toMap().value("style").toString(),
                 QString("text"));
        break;
      }
    }
    QVERIFY(officialIndex >= 0);
    auto *fileMenu = findItem(QString("classic-menu-%1").arg(fileMenuIndex));
    QVERIFY(fileMenu);
    pressRenderedButton(fileMenu);
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu && menu->property("visible").toBool());
    const auto mappedItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int mappedIndex = -1;
    for (int i = 0; i < mappedItems.size(); ++i) {
      const auto item = mappedItems[i].toMap();
      if (item.value("uno").toString() == ".uno:SaveACopy") {
        mappedIndex = i;
        QCOMPARE(item.value("registryId").toString(),
                 QString("file.saveCopy"));
        QCOMPARE(item.value("order").toInt(), 15);
        QCOMPARE(item.value("attributes").toMap().value("style").toString(),
                 QString("text"));
        break;
      }
    }
    QVERIFY(mappedIndex >= 0);
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, mappedIndex),
                                      Q_ARG(int, 0)));
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = findItem("classic-menu-entry-file.saveCopy")) &&
                entry->isVisible() && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Save a Copy..."));
    capture("classic-save-copy-menu");

    // Mouse activation opens a dedicated ODT-only SaveFile dialog. Escape is
    // a real cancellation path and must restore document focus without a
    // receipt or file write.
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QVERIFY(!window->property("saveAsDialog").value<QObject *>() &&
            !window->property("pdfExportDialog").value<QObject *>());
    QCOMPARE(picker->objectName(), QString("saveCopyDialog"));
    QCOMPARE(picker->property("title").toString(), QString("Save a Copy"));
    QCOMPARE(picker->property("fileMode").toInt(), 2);
    QCOMPARE(picker->property("nameFilters").toStringList(),
             QStringList{"OpenDocument Text (*.odt)"});
    QCOMPARE(picker->property("defaultSuffix").toString(), QString("odt"));
    QQuickItem *filename = nullptr;
    QTRY_VERIFY((filename = visibleFileNameField()));
    QCOMPARE(filename->window(), window);
    filename->forceActiveFocus();
    QTRY_VERIFY(filename->hasActiveFocus());
    auto *saveButton =
        standardRoleButton(filename->window()->contentItem(), 0);
    QVERIFY(saveButton);
    accessible = QAccessible::queryAccessibleInterface(saveButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             saveButton->property("text").toString());
    auto *cancelButton =
        standardRoleButton(filename->window()->contentItem(), 1);
    QVERIFY(cancelButton);
    accessible = QAccessible::queryAccessibleInterface(cancelButton);
    QVERIFY(accessible);
    QCOMPARE(accessible->text(QAccessible::Name),
             cancelButton->property("text").toString());
    const auto defaultTarget =
        temporary.path() + "/Save Copy UI source 中文-copy.odt";
    QTest::keyClick(filename->window(), Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(copied.isEmpty() && saved.isEmpty());
    QVERIFY(!QFile::exists(defaultTarget));
    QCOMPARE(bytes(source), sourceBytes);

    // Copy unsaved content through the actual keyboard menu and public picker
    // controls. Explicit editor input is the tested boundary; this does not
    // rely on Qt 6.11's known post-Ready selectedFile preselection behavior.
    session->paste(" Save a Copy UI edit 中文");
    QTRY_VERIFY(session->dirty());
    const auto editableUrl = session->documentUrl();
    const auto editableTitle = session->title();
    const auto editableEpoch = session->documentEpoch();
    pressRenderedButton(fileMenu);
    QTRY_VERIFY(menu->property("visible").toBool());
    menuList->setProperty("currentIndex", mappedIndex);
    QVERIFY(QMetaObject::invokeMethod(menuList, "positionViewAtIndex",
                                      Q_ARG(int, mappedIndex),
                                      Q_ARG(int, 0)));
    menuList->forceActiveFocus();
    QTRY_VERIFY(menuList->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    auto *palette = window->findChild<QObject *>("commandPalette");
    auto *openDocumentDialog =
        window->findChild<QObject *>("openDocumentDialog");
    QVERIFY(palette && openDocumentDialog);
    QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_P,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(picker->property("visible").toBool());
    QVERIFY(!openDocumentDialog->property("visible").toBool());
    QVERIFY(!palette->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    const auto target = temporary.path() + "/Save Copy keyboard 中文.odt";
    typeFileName(filename, QFileInfo(target).fileName());
    // Return commits the explicitly typed editor value without accepting the
    // dialog. The actual Save button remains a separate keyboard action.
    QTest::keyClick(filename->window(), Qt::Key_Return);
    QTRY_COMPARE(picker->property("selectedFile").toUrl(),
                 QUrl::fromLocalFile(target));
    QVERIFY(copied.isEmpty());
    QTRY_VERIFY((saveButton = standardRoleButton(
                     filename->window()->contentItem(), 0)));
    for (int i = 0; i < 8 && !saveButton->hasActiveFocus(); ++i)
      QTest::keyClick(filename->window(), Qt::Key_Tab);
    QTRY_VERIFY(saveButton->hasActiveFocus());
    capture("classic-save-copy-picker", true, filename->window());
    QTest::keyClick(filename->window(), Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 1, 10000);
    QVERIFY(copied.last()[0].toBool());
    QTRY_COMPARE(window->property("copyNotice").toString(),
                 QString("Copy saved. Unsaved edits remain in the editable document."));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(window->property("copyNotice").toString(),
                 QString::fromUtf8("副本已保存。可编辑文档仍有未保存的修改。"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(window->property("copyNotice").toString(),
                 QString("Copy saved. Unsaved edits remain in the editable document."));
    QCOMPARE(copied.last()[1].toUrl(), QUrl::fromLocalFile(target));
    QVERIFY(bytes(target).startsWith("PK"));
    QCOMPARE(session->documentUrl(), editableUrl);
    QCOMPARE(session->title(), editableTitle);
    QCOMPARE(session->documentEpoch(), editableEpoch);
    QVERIFY(session->dirty() && !session->copyPending());
    QVERIFY(saved.isEmpty());
    QCOMPARE(bytes(source), sourceBytes);
    QTRY_VERIFY(document->hasActiveFocus());

    // A picker is scoped to the document epoch. Commit a distinct editor
    // value, replace the document, and prove no stale target is written.
    QVERIFY(commands->trigger("file.saveCopy"));
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    const auto staleTarget = temporary.path() + "/stale copy 中文.odt";
    typeFileName(filename, QFileInfo(staleTarget).fileName());
    QTest::keyClick(filename->window(), Qt::Key_Return);
    QTRY_COMPARE(picker->property("selectedFile").toUrl(),
                 QUrl::fromLocalFile(staleTarget));
    const auto replacement = temporary.path() + "/Save Copy replacement.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("mixed script formatting.odt"),
                        replacement));
    session->open(QUrl::fromLocalFile(replacement), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->documentEpoch() != editableEpoch);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(copied.size(), 1);
    QVERIFY(!QFile::exists(staleTarget));
    QTRY_VERIFY(document->hasActiveFocus());

    // Save a Copy remains available for a read-only Writer document and
    // preserves its identity, bytes, readonly state, and clean state.
    const auto readonly = temporary.path() + "/Read only Save Copy 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly formatting.odt"),
                        readonly));
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(action->enabled && !session->dirty());
    const auto readonlyUrl = session->documentUrl();
    pressRenderedButton(fileMenu);
    QTRY_VERIFY(menu->property("visible").toBool());
    QTRY_VERIFY((entry = findItem("classic-menu-entry-file.saveCopy")) &&
                entry->isVisible() && entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    pressRenderedButton(entry);
    QTRY_VERIFY((picker = currentPicker()) &&
                picker->property("visible").toBool());
    QTRY_VERIFY((filename = visibleFileNameField()));
    const auto readonlyTarget =
        temporary.path() + "/readonly Save Copy result 中文.odt";
    typeFileName(filename, QFileInfo(readonlyTarget).fileName());
    QTRY_VERIFY((saveButton = standardRoleButton(
                     filename->window()->contentItem(), 0)));
    pressRenderedButton(saveButton);
    QTRY_COMPARE_WITH_TIMEOUT(copied.size(), 2, 10000);
    QVERIFY(copied.last()[0].toBool());
    QCOMPARE(copied.last()[1].toUrl(), QUrl::fromLocalFile(readonlyTarget));
    QVERIFY(bytes(readonlyTarget).startsWith("PK"));
    QCOMPARE(session->documentUrl(), readonlyUrl);
    QVERIFY(session->readOnly() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    QVERIFY(saved.isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());

    session->close();
    QTRY_VERIFY(!session->ready());
    QVERIFY(!action->enabled);
    QTRY_VERIFY(currentPicker() == nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("saveCopyDialog").size(), 0);
  }

  void classicSaveAsPickerWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900);
    window->setProperty("designMode", false); window->setProperty("scaleMode", false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source=temporary.path()+"/Save As UI 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("mixed script formatting.odt"),source));
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<QQuickItem *>("documentView"); QVERIFY(document);
    document->forceActiveFocus(); QTRY_VERIFY(document->hasActiveFocus());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved);
    // Failure evidence must survive, but a failed modal workflow must not
    // leave its window or document active in the rest of the shared suite.
    const auto cleanup = qScopeGuard([&] {
      auto *dialog=window->property("saveAsDialog").value<QObject *>();
      if (QTest::currentTestFailed()) {
        QJsonObject state{{"ready",session->ready()},{"dirty",session->dirty()},
                         {"savedSignals",saved.size()},{"pickerVisible",dialog && dialog->property("visible").toBool()}};
        if (dialog) state["selectedFileName"]=QFileInfo(dialog->property("selectedFile").toUrl().toLocalFile()).fileName();
        // Observe the original failed value and the first fully rendered,
        // Ready folder model separately. This never rewrites a filename or
        // retries the original assertion: the failure remains a failure.
        if (dialog && dialog->property("visible").toBool()) {
          if (auto *filename=visibleFileNameField()) {
            state["afterModelReadySelectedFileName"] = QFileInfo(dialog->property("selectedFile").toUrl().toLocalFile()).fileName();
            state["afterModelReadyEditorText"] = filename->property("text").toString();
            for (auto *item:filename->window()->findChildren<QQuickItem *>("fileDialogListView"))
              if (item->isVisible()) {
                state["afterModelReadyViewCount"] = item->property("count").toInt();
                if (auto *model=item->property("model").value<QObject *>())
                  state["afterModelReadyStatus"] = model->property("status").toInt();
                break;
              }
          }
        }
        QFile file(evidence+"/save-as-failure-state.json");
        if (file.open(QIODevice::WriteOnly)) file.write(QJsonDocument(state).toJson());
        for (auto *win:QGuiApplication::allWindows())
          if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
            capture(QString("save-as-failure-surface-%1").arg(quick==window ? "application" : "dialog"),true,quick);
      }
      if (dialog) QMetaObject::invokeMethod(dialog,"close");
      if (auto *warning=window->findChild<QObject *>("saveAsFormatWarning")) QMetaObject::invokeMethod(warning,"close");
      session->close(true);
      QCoreApplication::processEvents();
    });
    QPointer<QObject> picker;
    const auto currentPicker = [&]() -> QObject * {
      return window->property("saveAsDialog").value<QObject *>();
    };
    const auto filterIndex = [&]() {
      auto *current=picker ? picker->property("selectedNameFilter").value<QObject *>() : nullptr;
      return current ? current->property("index").toInt() : -1;
    };
    auto *action=commands->get("file.saveAs"); QVERIFY(action && action->enabled);
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QCOMPARE(picker->property("fileMode").toInt(),2);
    QCOMPARE(picker->property("selectedFile").toUrl(),QUrl::fromLocalFile(source));
    QQuickItem *filename=nullptr; QTRY_VERIFY((filename=visibleFileNameField()));
    auto *surface=filename->window(); QVERIFY(surface);
    // The public Item fallback shares the application window. A separate
    // quick dialog window can steal initial file selection on activation.
    QCOMPARE(picker->property("popupType").toInt(),0); // Popup.Item
    QCOMPARE(surface,window);
    capture("classic-save-as-picker",false,surface);
    QTest::keyClick(surface,Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QVERIFY(saved.isEmpty() && !session->dirty());
    QTRY_VERIFY(document->hasActiveFocus());
    const auto bytes = [](const QString &path) {
      QFile file(path); return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source); QVERIFY(!original.isEmpty());
    const auto target = temporary.path()+"/另存 UI.docx";
    // Select a real filter with keyboard input, then paste a Unicode filename
    // into the platform fallback's actual text field. Calling accept() would
    // bypass the behavior and overwrite confirmation this test must exercise.
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QQuickItem *filter=nullptr;
    for (auto *item:filename->parentItem()->childItems())
      if (QByteArray(item->metaObject()->className()).contains("ComboBox")) filter=item;
    QVERIFY(filter); filter->forceActiveFocus(); QTRY_VERIFY(filter->hasActiveFocus());
    QTest::keyClick(filter->window(),Qt::Key_End);
    QTRY_COMPARE(filterIndex(),1);
    waitForFilePickerModel(filename);
    filename->forceActiveFocus(); QGuiApplication::clipboard()->setText(QFileInfo(target).fileName());
    QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QFileInfo(target).fileName());
    QQuickItem *saveButton=nullptr; QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0)));
    capture("classic-save-as-docx-selection",true,filename->window());
    pressRenderedButton(saveButton);
    auto *warning=window->findChild<QObject *>("saveAsFormatWarning"); QVERIFY(warning);
    QTRY_VERIFY(warning->property("visible").toBool());
    QCOMPARE(saved.size(),0); QVERIFY(!QFile::exists(target));
    capture("classic-save-as-format-warning");
    for (const auto &config:QList<QList<int>>{{0,0,0,0,1440},{1,1,1,0,800},{0,2,0,0,390},{1,2,1,1,390}}) {
      configure(config[0],config[1],config[2],config[3],config[4]==390 ? "zh" : "en");
      window->resize(config[4],760);
      auto *keep=findItem("saveAsUseOdt"); auto *use=findItem("saveAsUseDocx");
      QVERIFY(keep && use); checkLabels(window->contentItem());
      for (auto *button:{keep,use,findItem("saveAsFormatCancel")}) {
        QVERIFY(button && button->isVisible() && button->isEnabled());
        QTRY_VERIFY(([&] {
          const auto bounds=button->mapRectToScene(QRectF(0,0,button->width(),button->height()));
          return bounds.left()>=0 && bounds.right()<=window->width() && bounds.top()>=0 && bounds.bottom()<=window->height();
        })());
        auto *accessible=QAccessible::queryAccessibleInterface(button); QVERIFY(accessible);
        QVERIFY(!accessible->text(QAccessible::Name).isEmpty());
      }
      capture(QString("classic-save-as-warning-%1-%2-%3-%4").arg(config[0]).arg(config[1]).arg(config[3]).arg(config[4]));
    }
    configure(0,0,false,false,"en"); window->resize(1440,900);
    auto *docxButton=findItem("saveAsUseDocx"); QVERIFY(docxButton); pressRenderedButton(docxButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),1,10000); QVERIFY(saved.last().first().toBool());
    QCOMPARE(QFileInfo(session->documentUrl().toLocalFile()).canonicalFilePath(),QFileInfo(target).canonicalFilePath());
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(source),original); QVERIFY(!bytes(target).isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());
    const auto targetBefore=bytes(target);
    // An existing destination must offer a separate overwrite choice. Reject
    // it first and prove neither the bytes nor the save acknowledgement change.
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    capture("classic-save-as-existing-target-before-confirm",true,filename->window());
    QTRY_VERIFY(picker->property("selectedFile").toUrl().isLocalFile());
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QQuickItem *noButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((noButton=standardRoleButton(quick->contentItem(),6))) return true;
      return false;
    })());
    capture("classic-save-as-overwrite-confirmation",true,noButton->window());
    pressRenderedButton(noButton);
    QCOMPARE(saved.size(),1); QCOMPARE(bytes(target),targetBefore);
    if (picker && picker->property("visible").toBool()) {
      QTRY_VERIFY((filename=visibleFileNameField()));
      QTest::keyClick(filename->window(),Qt::Key_Escape);
    }
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    // Confirm the same existing destination after an actual edit.
    session->paste(" UI overwrite 中文"); QVERIFY(session->dirty());
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QQuickItem *yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton);
    QTRY_VERIFY(warning->property("visible").toBool());
    // Cancelling the format warning is another no-save boundary, even after
    // the destination's overwrite choice has already been confirmed.
    auto *cancelFormat=findItem("saveAsFormatCancel"); QVERIFY(cancelFormat); pressRenderedButton(cancelFormat);
    QTRY_VERIFY(!warning->property("visible").toBool());
    QCOMPARE(saved.size(),1); QCOMPARE(bytes(target),targetBefore); QVERIFY(session->dirty());
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton); QTRY_VERIFY(warning->property("visible").toBool());
    docxButton=findItem("saveAsUseDocx"); QVERIFY(docxButton); pressRenderedButton(docxButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),2,10000); QVERIFY(saved.last().first().toBool());
    QVERIFY(!session->dirty()); QVERIFY(bytes(target)!=targetBefore); QCOMPARE(bytes(source),original);
    QTRY_VERIFY(document->hasActiveFocus());
    session->open(QUrl::fromLocalFile(target)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QSignalSpy selection(session.get(),&lm::DocumentSession::selectionReady);
    commands->trigger("edit.selectAll"); session->requestSelection(); QTRY_VERIFY(!selection.isEmpty());
    QVERIFY(selection.last().first().toString().contains(" UI overwrite 中文"));
    document->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs()>=0 && session->pendingTileCount()==0,10000);
    capture("classic-save-as-docx-reopened");
    // Choose ODT from the foreign-format warning. An existing ODT needs a NEW
    // overwrite confirmation; the old DOCX confirmation cannot authorize it.
    const auto odtTarget=temporary.path()+"/另存 UI.odt";
    QFile odtGuard(odtTarget); QVERIFY(odtGuard.open(QIODevice::WriteOnly));
    odtGuard.write("owned ODT destination guard"); odtGuard.close();
    const auto guardedOdt=bytes(odtTarget);
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton); QTRY_VERIFY(warning->property("visible").toBool());
    auto *odtButton=findItem("saveAsUseOdt"); QVERIFY(odtButton); pressRenderedButton(odtButton);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool()); QCOMPARE(saved.size(),2);
    QTRY_COMPARE(filterIndex(),0);
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTRY_COMPARE(filename->property("text").toString(),QFileInfo(odtTarget).fileName());
    // Qt 6.11.2's fallback can seed a filename while its unfiltered initial
    // index lies outside the filtered list. Preserve that negative evidence;
    // this path verifies a real user's explicit filename commit, not an
    // assertion that native automatic preselection works with mixed files.
    filename->forceActiveFocus();QTRY_VERIFY(filename->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QFileInfo(odtTarget).fileName());
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QFileInfo(odtTarget).fileName());QTest::keyClick(window,Qt::Key_Tab);
    QCOMPARE(picker->property("selectedFile").toUrl(),QUrl::fromLocalFile(odtTarget));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    noButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((noButton=standardRoleButton(quick->contentItem(),6))) return true;
      return false;
    })());
    pressRenderedButton(noButton); QCOMPARE(bytes(odtTarget),guardedOdt); QCOMPARE(saved.size(),2);
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    yesButton=nullptr;
    QTRY_VERIFY(([&] {
      for (auto *win:QGuiApplication::allWindows())
        if (auto *quick=qobject_cast<QQuickWindow *>(win); quick && quick->isVisible())
          if ((yesButton=standardRoleButton(quick->contentItem(),5))) return true;
      return false;
    })());
    pressRenderedButton(yesButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),3,10000); QVERIFY(saved.last().first().toBool());
    QCOMPARE(QFileInfo(session->documentUrl().toLocalFile()).canonicalFilePath(),odtTarget);
    QVERIFY(!session->dirty()); QCOMPARE(bytes(source),original); QVERIFY(bytes(odtTarget)!=guardedOdt);
    capture("classic-save-as-odt-return");
    // A pending dialog belongs to one document epoch, including reopening the
    // same filename. No stale target may be applied to the replacement document.
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    const auto epoch=session->documentEpoch();
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->documentEpoch()!=epoch); QTRY_VERIFY(!picker || !picker->property("visible").toBool());
    QCOMPARE(saved.size(),3); QCOMPARE(bytes(source),original);
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool()); QTRY_VERIFY((filename=visibleFileNameField()));
    const auto oldDocxBytes=bytes(target);
    filter=nullptr;
    for (auto *item:filename->parentItem()->childItems())
      if (QByteArray(item->metaObject()->className()).contains("ComboBox")) filter=item;
    QVERIFY(filter); filter->forceActiveFocus(); QTRY_VERIFY(filter->hasActiveFocus());
    QTest::keyClick(filter->window(),Qt::Key_End);
    QTRY_COMPARE(filterIndex(),1);
    waitForFilePickerModel(filename);
    filename->forceActiveFocus(); QTRY_VERIFY(filename->hasActiveFocus());
    QGuiApplication::clipboard()->setText("stale warning.docx");
    QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QString("stale warning.docx"));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QTRY_VERIFY(warning->property("visible").toBool());
    QCOMPARE(warning->property("target").toUrl(),QUrl::fromLocalFile(temporary.path()+"/stale warning.docx"));
    session->open(QUrl::fromLocalFile(source)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY(!warning->property("visible").toBool()); QCOMPARE(saved.size(),3);
    QVERIFY(!QFile::exists(temporary.path()+"/stale warning.docx"));
    QCOMPARE(bytes(target),oldDocxBytes);
    for (const auto useEnter : {true,false}) {
      QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
      QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
      QTRY_VERIFY((filename=visibleFileNameField())); filename->forceActiveFocus();
      QTRY_VERIFY(filename->hasActiveFocus());
      const auto name=useEnter ? QString("keyboard Enter 中文.odt") : QString("keyboard Tab Space 中文.odt");
      const auto expected=QUrl::fromLocalFile(temporary.path()+"/"+name);
      QGuiApplication::clipboard()->setText(name);
      QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
      QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
      QTRY_COMPARE(filename->property("text").toString(),name);
      const auto count=saved.size();
      if(useEnter) {
        // Qt's public fallback TextField commits on Return; it is not a
        // default Save button. Verify that commit independently, then use
        // actual Tab navigation and Return on the actual Save button.
        QTest::keyClick(filename->window(),Qt::Key_Return);
        QTRY_COMPARE(picker->property("selectedFile").toUrl(),expected);
        QCOMPARE(saved.size(),count);
      }
      QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0)));
      for(int i=0;i<8 && !saveButton->hasActiveFocus();++i) QTest::keyClick(filename->window(),Qt::Key_Tab);
      QTRY_VERIFY(saveButton->hasActiveFocus());
      QTest::keyClick(filename->window(),useEnter ? Qt::Key_Return : Qt::Key_Space);
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000); QVERIFY(saved.last()[0].toBool());
      QCOMPARE(session->documentUrl(),expected); QVERIFY(QFile::exists(expected.toLocalFile())); QVERIFY(!session->dirty());
      QCOMPARE(bytes(target),oldDocxBytes);
    }
    // The File menu is the official primary entry, including its unchanged
    // source order. A palette/menu launch must not steal the modal's focus.
    auto *fileMenu=findItem("classic-menu-0"); QVERIFY(fileMenu); pressRenderedButton(fileMenu);
    QQuickItem *menuEntry=nullptr; QTRY_VERIFY((menuEntry=findItem("classic-menu-entry-file.saveAs")) && menuEntry->isVisible());
    QVERIFY(menuEntry->isEnabled()); pressRenderedButton(menuEntry);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    fileMenu->forceActiveFocus(); QVERIFY(!document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool()); QTRY_VERIFY((filename=visibleFileNameField()));
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier|Qt::ShiftModifier);
    auto *paletteSearch=findItem("paletteSearch"); QTRY_VERIFY(paletteSearch && paletteSearch->hasActiveFocus());
    QGuiApplication::clipboard()->setText("Save As");
    QTest::keyClick(window,Qt::Key_V,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Return); QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    filename->forceActiveFocus(); QTRY_VERIFY(filename->hasActiveFocus());
    QTest::keyClick(filename->window(),Qt::Key_Escape);
    QTRY_VERIFY(!picker || !picker->property("visible").toBool()); QTRY_VERIFY(document->hasActiveFocus());
    // Read-only means no mutation/in-place save, but a genuine new copy is
    // still a usable Save As operation. The import's readonly flag stays true.
    const auto readonly=temporary.path()+"/Read only UI 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("readonly mixed script.odt"),readonly));
    const auto readonlyBytes=bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_VERIFY(session->readOnly()); QVERIFY(action->enabled); document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY((picker=currentPicker()) && picker->property("visible").toBool());
    QTRY_VERIFY((filename=visibleFileNameField()));
    filename->forceActiveFocus(); QGuiApplication::clipboard()->setText("readonly copy 中文.odt");
    QTest::keyClick(filename->window(),Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(filename->window(),Qt::Key_V,Qt::ControlModifier);
    QTRY_COMPARE(filename->property("text").toString(),QString("readonly copy 中文.odt"));
    QTRY_VERIFY((saveButton=standardRoleButton(filename->window()->contentItem(),0))); pressRenderedButton(saveButton);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(),6,10000); QVERIFY(saved.last().first().toBool());
    QVERIFY(session->readOnly() && !session->dirty()); QCOMPARE(bytes(readonly),readonlyBytes);
    QVERIFY(QFile::exists(temporary.path()+"/readonly copy 中文.odt"));
    session->close(); QTRY_VERIFY(!session->ready()); QVERIFY(!action->enabled);
    QTRY_VERIFY(currentPicker()==nullptr);
    QTRY_COMPARE(window->findChildren<QObject *>("saveAsDialog").size(),0);
  }
  void ownedWriterEvidence() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    QTest::qWait(30);
    auto *formatMenu = findItem("classic-menu-4");
    QVERIFY(formatMenu);
    const auto menuRect =
        formatMenu
            ->mapRectToScene(
                QRectF(2, 2, formatMenu->width() - 4, formatMenu->height() - 4))
            .toAlignedRect();
    const auto menuBefore = window->grabWindow().copy(
        QRect(menuRect.topLeft() * window->devicePixelRatio(),
              menuRect.size() * window->devicePixelRatio()));
    const auto owned = temporary.path() + "/owned-writer.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), owned));
    QSignalSpy nativeStates(session.get(), &lm::DocumentSession::commandState);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    QVERIFY(document->clip());
    qInfo() << "canvas scene" << document->mapToScene(QPointF()) << "size"
            << document->size() << "parent"
            << document->parentItem()->position() << "grandparent"
            << document->parentItem()->parentItem()->position();
    QVERIFY(document->mapToScene(QPointF()).y() >=
            findItem("classicFormatToolbar")->mapToScene(QPointF()).y() +
                findItem("classicFormatToolbar")->height());
    QTRY_VERIFY_WITH_TIMEOUT(
        session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("writer-live");
    checkOfficialToolbarGroups();
    const auto menuAfter = window->grabWindow().copy(
        QRect(menuRect.topLeft() * window->devicePixelRatio(),
              menuRect.size() * window->devicePixelRatio()));
    QCOMPARE(menuAfter, menuBefore); // Native tiles cannot overdraw chrome.
    for (const auto size :
         {QSize(1280, 800), QSize(2560, 1440), QSize(3840, 2160)}) {
      window->resize(size);
      for (double zoom : {.5, 1., 3.}) {
        document->setProperty("zoom", zoom);
        QTest::qWait(30);
        QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
        QVERIFY2(session->error().isEmpty(), qPrintable(session->error()));
        QVERIFY(session->ready());
        qInfo() << "actual Qt viewport" << size << "DPR"
                << window->devicePixelRatio() << "zoom" << zoom << "cacheKiB"
                << session->cacheKiB() << "paint requests"
                << session->paintRequests();
      }
    }
    window->resize(1280, 800);
    // Check the actual click route after separator removal, on an owned document.
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    // Observe candidate value contracts without dispatching an unregistered command.
    QJsonObject observations;
    for (const auto &uno : {".uno:FontHeight", ".uno:CharFontName", ".uno:StyleApply"}) {
      QJsonArray values;
      for (const auto &event : nativeStates)
        if (event[0].toString() == uno) values.append(event[1].toString());
      observations[uno] = QJsonObject{{"values", values},
                                     {"state", values.isEmpty() ? "NOT OBSERVED" : "OBSERVED"},
                                     {"commandDispatched", false}};
    }
    QFile contracts(evidence + "/formatting-command-observations.json");
    QVERIFY(contracts.open(QIODevice::WriteOnly));
    contracts.write(QJsonDocument(QJsonObject{
        {"sourceCommit", QStringLiteral(LM_SOURCE_COMMIT)},
        {"observations", observations},
        {"boundary", "Read-only native callback observation; not parameter/mixed-selection/feature acceptance"}}).toJson());
    QVERIFY(!commands->get("writer.bold")->checked);
    auto *bold = findItem("tool-writer.bold");
    QVERIFY(bold && bold->isEnabled());
    QVERIFY(findItem("classicFormatToolbar")->isAncestorOf(bold));
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    click("tool-writer.bold");
    QCOMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched[0][0].toString(), QString("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(),
                             10000);
    auto *undo = findItem("tool-edit.undo");
    QVERIFY(undo);
    QVERIFY(findItem("classicStandardToolbar")->isAncestorOf(undo));
    QTRY_VERIFY_WITH_TIMEOUT(undo->isEnabled(), 10000);
    click("tool-edit.undo");
    QCOMPARE(dispatched.size(), 2);
    QCOMPARE(dispatched[1][0].toString(), QString("edit.undo"));
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 10000);
    QVERIFY2(session->error().isEmpty(), qPrintable(session->error()));
    qInfo() << "Classic click dispatch: writer.bold -> native checked true;"
               " edit.undo -> native checked false";
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void classicFontSizeStepMenuWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/UI font step owned.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"),
                        source));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-font-size-step-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *size = commands->get("writer.fontSize");
    auto *increase = commands->get("writer.increaseFontSize");
    auto *decrease = commands->get("writer.decreaseFontSize");
    QVERIFY(document && chrome && popup && size && increase && decrease);
    document->forceActiveFocus();
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_VERIFY(increase->enabled && decrease->enabled);

    const auto openTextMenu = [&] {
      pressRenderedButton(findItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int textIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (formatItems[i].toMap().value("uno").toString() ==
            ".uno:FormatTextMenu")
          textIndex = i;
      QVERIFY(textIndex >= 0);
      list->setProperty("currentIndex", textIndex);
      QQuickItem *entry = nullptr;
      QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() ==
                      "classic-menu-entry-.uno:FormatTextMenu");
      pressRenderedButton(entry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));
      const auto textItems =
          scriptVariant(chrome->property("currentItems")).toList();
      QCOMPARE(textItems[13].toMap().value("registryId").toString(),
               increase->id);
      QCOMPARE(textItems[14].toMap().value("registryId").toString(),
               decrease->id);
    };
    const auto selectMenuEntry = [&](int index, const QString &id,
                                     QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->setProperty("currentIndex", index);
      QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + id);
    };

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::fontSizeStepFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    openTextMenu();
    QQuickItem *entry = nullptr;
    selectMenuEntry(13, increase->id, entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(!entry->property("displayLabel").toString().isEmpty());
    QVERIFY(accessible && accessible->text(QAccessible::Name) ==
                              entry->property("displayLabel").toString() &&
            !accessible->state().disabled);
    capture("classic-font-size-increase-menu");
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QCOMPARE(triggered.last()[0].toString(), increase->id);
    QTRY_COMPARE(size->value, QString("14"));
    QTRY_VERIFY(document->hasActiveFocus());

    QVERIFY(commands->trigger("edit.undo"));
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_VERIFY(!session->dirty() && increase->enabled && decrease->enabled);
    openTextMenu();
    selectMenuEntry(14, decrease->id, entry);
    auto *list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    list->setProperty("currentIndex", 14);
    QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-" + decrease->id);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QCOMPARE(triggered.last()[0].toString(), decrease->id);
    QTRY_COMPARE(size->value, QString("10"));
    QTRY_VERIFY(document->hasActiveFocus());

    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(size->indeterminate && !increase->enabled &&
                !decrease->enabled);
    openTextMenu();
    selectMenuEntry(13, increase->id, entry);
    QVERIFY(!entry->isEnabled());
    selectMenuEntry(14, decrease->id, entry);
    QVERIFY(!entry->isEnabled());
  }
  void classicTextCaseWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto source = temporary.path() + "/UI text case owned 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("text case validation.odt"),
                        source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::textCaseFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-text-case-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(document && chrome && popup);
    document->forceActiveFocus();

    const auto barrier = [&] {
      QSignalSpy selected(session.get(),
                          &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };
    const auto select = [&](const QString &text) {
      const auto count = found.size();
      QVERIFY(session->findLiteral(text, false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
      QVERIFY2(found.last()[2].toBool(),
               qPrintable(found.last()[5].toString()));
      barrier();
      QCOMPARE(session->hyperlinkSelectionText(), text);
      QTRY_VERIFY(session->textCaseAvailable());
    };
    const auto openTextMenu = [&] {
      pressRenderedButton(findItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Format"));
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int textIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (formatItems[i].toMap().value("uno").toString() ==
            ".uno:FormatTextMenu")
          textIndex = i;
      QVERIFY(textIndex >= 0);
      list->setProperty("currentIndex", textIndex);
      QQuickItem *textEntry = nullptr;
      QTRY_VERIFY((textEntry =
                       list->property("currentItem").value<QQuickItem *>()) &&
                  textEntry->objectName() ==
                      "classic-menu-entry-.uno:FormatTextMenu");
      pressRenderedButton(textEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));
      const auto textItems =
          scriptVariant(chrome->property("currentItems")).toList();
      QVERIFY(textItems.size() > 18);
      QCOMPARE(textItems[16].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseToUpper"));
      QCOMPARE(textItems[16].toMap().value("registryId").toString(),
               QString("writer.changeCaseUpper"));
      QCOMPARE(textItems[17].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseToLower"));
      QCOMPARE(textItems[17].toMap().value("registryId").toString(),
               QString("writer.changeCaseLower"));
      QCOMPARE(textItems[18].toMap().value("uno").toString(),
               QString(".uno:ChangeCaseRotateCase"));
    };
    const auto menuEntry = [&](int index, const QString &id,
                               QQuickItem *&entry) {
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->setProperty("currentIndex", index);
      QTRY_VERIFY((entry =
                       list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-" + id);
    };

    auto *upper = commands->get("writer.changeCaseUpper");
    auto *lower = commands->get("writer.changeCaseLower");
    QVERIFY(upper && lower && !upper->stateObserved && !lower->stateObserved);
    select("MiXeD 中文 LinkText");
    openTextMenu();
    QQuickItem *entry = nullptr;
    menuEntry(16, upper->id, entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("UPPERCASE"));
    capture("classic-text-case-menu");
    const auto upperTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.size(), upperTriggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), upper->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("MIXED 中文 LINKTEXT SUF"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-text-case-upper");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("MiXeD 中文 LinkText SUF"));
    QTRY_VERIFY(!session->dirty());
    QCOMPARE(triggered.last()[0].toString(), QString("edit.undo"));
    select("MiXeD 中文 LinkText");
    openTextMenu();
    menuEntry(17, lower->id, entry);
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("lowercase"));
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    const auto lowerTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.size(), lowerTriggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), lower->id);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("mixed 中文 linktext SUF"));
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-text-case-lower");
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                  source, QString("mixed 中文 linktext SUF")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto readonly = temporary.path() + "/UI text case readonly 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly text case.odt"),
                        readonly));
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!upper->enabled && !lower->enabled &&
                !session->textCaseAvailable());
    openTextMenu();
    menuEntry(16, upper->id, entry);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    const auto triggerCount = triggered.size();
    const auto finishedCount = finished.size();
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggerCount);
    QCOMPARE(finished.size(), finishedCount);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-text-case-readonly");
  }
  void classicMouseFormattingKeepsDocumentFocus() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto owned = temporary.path() + "/mouse-formatting.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    QVERIFY(QFile::copy(fixture, owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    auto *bold = findItem("tool-writer.bold");
    QVERIFY(bold && bold->isEnabled());
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    click("tool-writer.bold");
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    capture("classic-mouse-formatting-focus");
    QVERIFY2(document->hasActiveFocus(), "Mouse formatting must retain the document typing target");
    for (char c : QByteArray("Typed after formatting"))
      QTest::keyClick(window, c);
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    QCOMPARE(selected.last().first().toString().trimmed(), QString("Typed after formatting"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void classicKeyboardAndAccessibility() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto owned = temporary.path() + "/keyboard-writer.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    auto *bold = findItem("tool-writer.bold");
    auto *italic = findItem("tool-writer.italic");
    QVERIFY(bold && italic && bold->isEnabled() && italic->isEnabled());
    bold->forceActiveFocus();
    QTRY_VERIFY(bold->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(italic->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(bold->hasActiveFocus());
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    QTest::keyClick(window, Qt::Key_Space);
    QCOMPARE(dispatched.size(), 1);
    QCOMPARE(dispatched.last()[0].toString(), QString("writer.bold"));
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    auto *accessible = QAccessible::queryAccessibleInterface(bold);
    QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    QVERIFY(accessible->state().focused && !accessible->state().disabled);
    QVERIFY(accessible->state().checkable && accessible->state().checked);
    capture("classic-keyboard-checked");
    QTest::keyClick(window, Qt::Key_Return);
    QCOMPARE(dispatched.size(), 2);
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 10000);
    QVERIFY(accessible->state().checkable && !accessible->state().checked);
    auto *actions = accessible->actionInterface();
    QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(), 3);
    QTRY_VERIFY_WITH_TIMEOUT(commands->get("writer.bold")->checked, 10000);
    QTest::keyClick(window, Qt::Key_Enter);
    QCOMPARE(dispatched.size(), 4);
    QTRY_VERIFY_WITH_TIMEOUT(!commands->get("writer.bold")->checked, 10000);
    for (const auto &uno : {".uno:CharFontName", ".uno:FontHeight", ".uno:StyleApply"}) {
      auto *field = findItem(QString("classic-reference-") + uno);
      auto *a = QAccessible::queryAccessibleInterface(field);
      QTRY_VERIFY(field && field->isEnabled());
      QVERIFY(a && !a->state().disabled);
      QVERIFY(!a->text(QAccessible::Name).contains("not implemented"));
    }
    click("classic-menu-1");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(findItem("classic-menu-1")->hasActiveFocus());
    session->close(true);
    QTRY_VERIFY(!session->ready());
    const auto readonly = temporary.path() + "/readonly-keyboard.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("readonly validation.odt");
    QVERIFY(QFile::copy(fixture, readonly));
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    QTRY_VERIFY(!bold->isEnabled() && !italic->isEnabled());
    QVERIFY(accessible->state().disabled);
    const auto count = dispatched.size();
    click("tool-writer.bold");
    actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(), count);
    QVERIFY(!session->dirty());
    session->close(true);
    QTRY_VERIFY(!session->ready());
  }
  void documentSwitchReclampsViewport() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(document);
    const auto large = temporary.path() + "/viewport-large.odt";
    const auto small = temporary.path() + "/viewport-small.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), large));
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                           .dir().filePath("formatting validation.odt"), small));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(large));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->setZoom(3);
    document->setScrollY(1e8);
    document->setScrollX(1e8);
    QVERIFY(document->scrollY() > 10000 && document->scrollX() > 0);
    findItem("classic-menu-0")->forceActiveFocus();
    QTRY_VERIFY(!document->hasActiveFocus());
    session->open(QUrl::fromLocalFile(small));
    QCOMPARE(document->scrollY(), 0.);
    QCOMPARE(document->scrollX(), 0.);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    QVERIFY(document->scrollY() <= qMax(0., document->contentHeight() - document->height()));
    QVERIFY(!document->hasActiveFocus());
    capture("writer-document-switch-viewport");
    document->setZoom(1);
  }
  void classicMixedScriptFontSelectors() {
    configure(0, 0, false, false, "en"); window->resize(1440, 900); window->setProperty("designMode", false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/mixed-script 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("mixed script formatting.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); }); session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *family = findItem("classic-reference-.uno:CharFontName"), *size = findItem("classic-reference-.uno:FontHeight");
    QVERIFY(document && family && size); document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier); QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(family->isEnabled() && size->isEnabled() && commands->get("writer.fontName")->indeterminate && commands->get("writer.fontSize")->indeterminate);
    QTRY_COMPARE(family->property("editText").toString(), QString()); QTRY_COMPARE(size->property("editText").toString(), QString());
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady); session->requestSelection();
    QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString().trimmed(), QString("Alpha 中文样例。 Alpha formatting sample.\nBeta 字体测试。"));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && document->visibleTileCount() > 0 && session->pendingTileCount() == 0, 20000);
    const auto paper = (document->mapToScene(document->documentToItem(QPointF(0,0)) + QPointF(40,40)) * window->devicePixelRatio()).toPoint();
    QTRY_COMPARE_WITH_TIMEOUT(window->grabWindow().pixelColor(paper), QColor(Qt::white), 20000); capture("classic-cjk-font-before");
    const auto cursorState = [&](const QString &font, const QString &height) {
      QTRY_COMPARE(family->property("editText").toString(), font);
      QTRY_COMPARE(size->property("editText").toString(),
                   height.isEmpty() ? height : height + " pt");
      QVERIFY(family->isEnabled() && size->isEnabled() && document->hasActiveFocus());
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    };
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier); QTest::keyClick(window, Qt::Key_Right);
    cursorState("Liberation Serif", "12");
    for (int i = 0; i < 6; ++i) QTest::keyClick(window, Qt::Key_Right);
    cursorState("DejaVu Sans", "20"); QTest::keyClick(window, Qt::Key_Left, Qt::ShiftModifier);
    selected.clear(); session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), QString("中")); cursorState("DejaVu Sans", "20");
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier); cursorState("DejaVu Sans", "24");
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int i = 0; i < 13; ++i) QTest::keyClick(window, Qt::Key_Right);
    cursorState("Liberation Serif", "12"); QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_COMPARE(family->property("editText").toString(), QString());
    QTRY_COMPARE(size->property("editText").toString(), QString());
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    const auto enter = [&](const QString &id, const QByteArray &value) {
      const auto object = "fontSelectorEditor-" + id; auto *editor = findItem(object); QVERIFY(editor);
      auto *accessible = QAccessible::queryAccessibleInterface(editor); QVERIFY(accessible && accessible->role() == QAccessible::EditableText);
      QCOMPARE(accessible->text(QAccessible::Name), id == "writer.fontName" ? QString("Font family") : QString("Font size"));
      const auto count = dispatched.size(); click(object); QTRY_VERIFY(editor->hasActiveFocus());
      QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
      for (char ch : value) QTest::keyClick(window, ch);
      QTest::keyClick(window, Qt::Key_Return); QTRY_COMPARE(dispatched.size(), count + 1); QCOMPARE(dispatched.last()[0].toString(), id);
      QTRY_COMPARE(commands->get(id)->value, QString::fromLatin1(value)); QTRY_VERIFY(document->hasActiveFocus());
    };
    enter("writer.fontName", "Liberation Mono");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(family->property("editText").toString(), QString());
    QTRY_COMPARE(size->property("editText").toString(), QString()); QVERIFY(session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono"));
    QTRY_COMPARE(size->property("editText").toString(), QString()); QTRY_VERIFY(document->hasActiveFocus());
    enter("writer.fontSize", "18.5");
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000); capture("classic-cjk-font-edited");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate); QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved); QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!family->isEnabled() && !size->isEnabled()); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus(); QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier); QTest::keyClick(window, Qt::Key_Right);
    QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono")); QTRY_COMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier); selected.clear(); session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString().trimmed(), QString("Alpha 中文样例。 Alpha formatting sample.\nBeta 字体测试。"));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && document->visibleTileCount() > 0 && session->pendingTileCount() == 0, 20000); capture("classic-cjk-font-reopened");
    session->close(true); session->open(QUrl::fromLocalFile(dir.filePath("readonly mixed script.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !family->isEnabled() && !size->isEnabled());
    for (auto *field : {family, size}) QVERIFY(QAccessible::queryAccessibleInterface(field)->state().disabled);
    const auto count = dispatched.size(); QVERIFY(!commands->setValue("writer.fontName", "Liberation Mono") && !commands->setValue("writer.fontSize", "18.5"));
    QCOMPARE(dispatched.size(), count); QVERIFY(!session->dirty()); capture("classic-cjk-font-readonly");
  }
  void classicFontSelectors() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto owned = temporary.path() + "/font-selectors 中文.odt";
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("formatting validation.odt");
    QVERIFY(QFile::copy(fixture, owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *size = findItem("classic-reference-.uno:FontHeight");
    auto *family = findItem("classic-reference-.uno:CharFontName");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(size && family && document);
    QTRY_VERIFY(size->isEnabled() && family->isEnabled());
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Serif"));
    QVERIFY2(session->fontCatalogueError().isEmpty(), qPrintable(session->fontCatalogueError()));
    QTRY_COMPARE(family->property("model").toStringList(), session->fontFamilies());
    QCOMPARE(family->property("count").toInt(), session->fontFamilies().size());
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-fonts-uniform");
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate && commands->get("writer.fontName")->indeterminate);
    QTRY_COMPARE(size->property("editText").toString(), QString());
    QTRY_COMPARE(family->property("editText").toString(), QString());
    capture("classic-fonts-mixed");
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    auto *editor = findItem("fontSelectorEditor-writer.fontSize");
    QVERIFY(editor);
    click(editor->objectName());
    QTRY_VERIFY(editor->hasActiveFocus());
    auto *accessible = QAccessible::queryAccessibleInterface(editor);
    QVERIFY(accessible && accessible->role() == QAccessible::EditableText);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Font size"));
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("18.5")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontSize")->value, QString("18.5"), 10000);
    QTRY_COMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    click("fontSelectorEditor-writer.fontName");
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("Liberation Mono")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontName")->value, QString("Liberation Mono"), 10000);
    QCOMPARE(dispatched.size(), 2);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-fonts-edited");
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("12 pt")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(size->property("editText").toString(), QString("18.5 pt"));
    QCOMPARE(dispatched.size(), 2);
    QVERIFY(!session->dirty());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("1000")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(size->property("inputError").toBool());
    QVERIFY(editor->hasActiveFocus());
    QCOMPARE(dispatched.size(), 2);
    QVERIFY(!session->dirty());
    capture("classic-fonts-invalid");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    // A known preset must also dispatch exactly once (editable ComboBox emits
    // both accepted/activated on some entry paths).
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("12 pt")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontSize")->value, QString("12"), 10000);
    QTRY_COMPARE(size->property("editText").toString(), QString("12 pt"));
    QCOMPARE(dispatched.size(), 3);
    QTRY_VERIFY(document->hasActiveFocus());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    auto *familyEditor = findItem("fontSelectorEditor-writer.fontName");
    QVERIFY(familyEditor);
    QTRY_VERIFY(familyEditor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(editor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    // Exercise the actual popup/activation route separately from free typing.
    QTest::mouseClick(window, Qt::LeftButton, {},
        size->mapToScene(QPointF(size->width() - 10, size->height() / 2)).toPoint());
    auto *popup = size->property("popup").value<QObject *>();
    QVERIFY(popup);
    QTRY_VERIFY(popup->property("visible").toBool());
    capture("classic-fonts-popup");
    QTest::keyClick(window, Qt::Key_Down);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontSize")->value, QString("13"), 10000);
    QTRY_COMPARE(size->property("editText").toString(), QString("13 pt"));
    QCOMPARE(dispatched.size(), 4);
    QTRY_VERIFY(document->hasActiveFocus());
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (int dark = 0; dark < 2; ++dark) {
          configure(skin, density, dark, density == 2, density % 2 ? "zh" : "en");
          window->resize(density == 2 ? QSize(800, 800) : QSize(1280, 800));
          QTRY_COMPARE(size->property("editText").toString(),
                       density % 2 ? QString::fromUtf8("13 磅")
                                   : QString("13 pt"));
          QTRY_COMPARE(family->property("editText").toString(), QString("Liberation Mono"));
          checkOfficialToolbarGroups();
          capture(QString("classic-fonts-skin-%1-density-%2-dark-%3").arg(skin).arg(density).arg(dark));
        }
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    QTest::mouseClick(window, Qt::LeftButton, {},
        family->mapToScene(QPointF(family->width() - 10, family->height() / 2)).toPoint());
    auto *fontPopup = family->property("popup").value<QObject *>();
    QTRY_VERIFY(fontPopup && fontPopup->property("visible").toBool());
    capture("classic-native-font-catalogue");
    QTest::keyClick(window, Qt::Key_Down);
    const int choice = family->property("highlightedIndex").toInt();
    QVERIFY(choice >= 0 && choice < session->fontFamilies().size());
    const auto chosen = session->fontFamilies().at(choice);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.fontName")->value, chosen, 10000);
    QCOMPARE(dispatched.size(), 5);
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::mouseClick(window, Qt::LeftButton, {},
        family->mapToScene(QPointF(family->width() - 10, family->height() / 2)).toPoint());
    QTRY_VERIFY(fontPopup->property("visible").toBool());
    session->close(true);
    QTRY_VERIFY(!fontPopup->property("visible").toBool());
    QTRY_COMPARE(family->property("count").toInt(), 0);
    QVERIFY(!size->isEnabled() && !family->isEnabled());
    QVERIFY(size->property("editText").toString().isEmpty());
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    QVERIFY(!size->isEnabled() && !family->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(size)->state().disabled);
    capture("classic-fonts-readonly");
    QCOMPARE(dispatched.size(), 5);
    QVERIFY(!session->dirty());
  }
  void classicFontColorWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/font color UI 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("font color validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *picker = findItem("classic-reference-.uno:Color");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *color = commands->get("writer.fontColor");
    QVERIFY(picker && document && color);
    QTRY_VERIFY(picker->isEnabled() && color->stateObserved);
    QTRY_COMPARE(color->value, QString("#ff0000"));
    QCOMPARE(picker->property("selectedColor").toString(), QString("#ff0000"));
    QCOMPARE(picker->property("paletteCount").toInt(), 120);
    auto *accessible = QAccessible::queryAccessibleInterface(picker);
    QVERIFY(accessible && accessible->role() == QAccessible::Button);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Font Color"));
    QVERIFY(accessible->text(QAccessible::Description).contains("#ff0000"));

    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(color->indeterminate && color->value.isEmpty());
    QTRY_VERIFY(accessible->text(QAccessible::Description).contains("mixed"));
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    click(picker->objectName());
    auto *popup = picker->property("popup").value<QObject *>();
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    auto *green = findItem("fontColorSwatch-22");
    QVERIFY(green && green->isVisible());
    auto *greenAccessible = QAccessible::queryAccessibleInterface(green);
    QVERIFY(greenAccessible && greenAccessible->text(QAccessible::Name) ==
                                  QString("Green #00a933"));
    capture("classic-font-color-palette");
    click(green->objectName());
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(color->value, QString("#00a933"), 10000);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    capture("classic-font-color-applied");

    // Keyboard open/navigation applies one neighboring official swatch.
    picker->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Left);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(color->value, QString("#158466"), 10000);
    QCOMPARE(dispatched.size(), 2);
    QTRY_VERIFY(document->hasActiveFocus());
    picker->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY(picker->hasActiveFocus());
    QCOMPARE(dispatched.size(), 2);

    // A document switch invalidates the old native state and closes the popup.
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    session->close(true);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QVERIFY(!picker->isEnabled() && !color->stateObserved &&
            color->value.isEmpty());
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly font color.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(session->readOnly() && color->stateObserved && !picker->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(picker)->state().disabled);
    QCOMPARE(dispatched.size(), 2);
    QVERIFY(!session->dirty());
    capture("classic-font-color-readonly");
  }
  void classicParagraphStyleSelector() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/style selector 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("styles validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *field = findItem("classic-reference-.uno:StyleApply");
    auto *editor = findItem("fontSelectorEditor-writer.paragraphStyle");
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(field && editor && document);
    QTRY_VERIFY(field->isEnabled());
    QTRY_COMPARE(field->property("editText").toString(), QString("LMBodyA"));
    QCOMPARE(field->property("model").toStringList(), session->paragraphStyles());
    // This native document does not initially send font callbacks. An empty
    // native value must stay empty when the nonempty font model is installed.
    for (const auto &id : {"writer.fontName", "writer.fontSize"}) {
      if (!commands->get(id)->stateObserved) {
        auto *unknown = findItem(QString("classic-reference-") + (QString(id)=="writer.fontName" ? ".uno:CharFontName" : ".uno:FontHeight"));
        QVERIFY(!unknown->isEnabled());
        QTRY_VERIFY(unknown->property("editText").toString().isEmpty());
      }
    }
    auto *accessible = QAccessible::queryAccessibleInterface(editor);
    QVERIFY(accessible && accessible->role() == QAccessible::EditableText);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paragraph style"));
    auto *fieldAccessible = QAccessible::queryAccessibleInterface(field);
    QVERIFY(fieldAccessible && fieldAccessible->text(QAccessible::Description).contains("selected paragraphs"));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-style-initial");
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("Unknown style must not be created")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(field->property("inputError").toBool());
    QVERIFY(editor->hasActiveFocus() && !session->dirty());
    QCOMPARE(dispatched.size(), 0);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(field->property("editText").toString(), QString("LMBodyA"));
    // Native cursor changes establish font state; disabled fields are correctly
    // skipped by Qt traversal until that state is known.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyB"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyA"));
    QTRY_VERIFY(commands->get("writer.fontName")->enabled && commands->get("writer.fontSize")->enabled);
    auto *updateStyle = findItem("tool-writer.updateParagraphStyle");
    auto *createStyle = findItem("tool-writer.createParagraphStyle");
    QVERIFY(updateStyle && updateStyle->isEnabled() &&
            createStyle && createStyle->isEnabled());
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(updateStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(createStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(findItem("fontSelectorEditor-writer.fontName")->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(createStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(updateStyle->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(editor->hasActiveFocus());
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyB"));
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyA"));
    capture("classic-style-mixed-cursor");
    dispatched.clear();
    click(editor->objectName());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("Heading 1")) QTest::keyClick(window, ch);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.paragraphStyle")->value, QString("Heading 1"), 10000);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-style-heading");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1028 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyA"));
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("LMBodyB"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value, QString("Heading 1"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(field->property("editText").toString(), QString("Heading 1"));
    const auto count = dispatched.size();
    QTest::mouseClick(window, Qt::LeftButton, {},
        field->mapToScene(QPointF(field->width() - 10, field->height() / 2)).toPoint());
    auto *popup = field->property("popup").value<QObject *>();
    QTRY_VERIFY(popup && popup->property("visible").toBool());
    capture("classic-style-popup");
    QTest::keyClick(window, Qt::Key_Down);
    const int choice = field->property("highlightedIndex").toInt();
    QVERIFY(choice >= 0 && choice < session->paragraphStyles().size());
    const auto chosen = session->paragraphStyles().at(choice);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(commands->get("writer.paragraphStyle")->value, chosen, 10000);
    QCOMPARE(dispatched.size(), count + 1);
    QTRY_VERIFY(document->hasActiveFocus());
    session->close(true);
    QTRY_COMPARE(field->property("count").toInt(), 0);
    QVERIFY(!field->isEnabled() && field->property("editText").toString().isEmpty());
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !field->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(field)->state().disabled);
    capture("classic-style-readonly");
    QVERIFY(!session->dirty());
  }
  void classicParagraphStyleUpdateWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned =
        temporary.path() + "/style update UI 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("style update validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-style-update-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *button = findItem("tool-writer.updateParagraphStyle");
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *action = commands->get("writer.updateParagraphStyle");
    QVERIFY(button && document && action);
    QTRY_VERIFY(button->isVisible() && button->isEnabled() &&
                action->enabled && action->stateObserved &&
                action->value == "LMBodyA");
    auto *accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && accessible->role() == QAccessible::Button);
    // The official Formatting toolbar label from WriterCommands.xcu is
    // "Update"; the registry's longer palette label stays internal.
    QCOMPARE(accessible->text(QAccessible::Name), QString("Update"));
    QVERIFY(!accessible->state().disabled);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::paragraphStyleUpdateFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    capture("classic-style-update-ready");
    document->forceActiveFocus();
    QVERIFY(document->hasActiveFocus());
    pressRenderedButton(button);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.updateParagraphStyle"));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    capture("classic-style-update-applied");

    QVERIFY(commands->trigger("edit.undo"));
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(button->isEnabled());
    button->forceActiveFocus();
    QVERIFY(button->hasActiveFocus());
    const auto beforeKeyboard = finished.size();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), beforeKeyboard + 1, 10000);
    QVERIFY(finished.last()[3].toBool());
    QTRY_VERIFY(button->hasActiveFocus());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());

    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly style update.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!button->isEnabled() && !action->enabled);
    accessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && accessible->state().disabled);
    const auto dispatchCount = triggered.size();
    pressRenderedButton(button);
    QCOMPARE(triggered.size(), dispatchCount);
    QVERIFY(!session->dirty());
    capture("classic-style-update-readonly");
  }
  void classicParagraphStyleCreationWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned =
        temporary.path() + "/style creation UI 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("style update validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-style-creation-failure");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *button = findItem("tool-writer.createParagraphStyle");
    auto *action = commands->get("writer.createParagraphStyle");
    QVERIFY(document && button && action);
    QTRY_VERIFY(button->isVisible() && button->isEnabled() &&
                action->enabled &&
                session->paragraphStyleCreationAvailable());
    auto *buttonAccessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(buttonAccessible &&
            buttonAccessible->role() == QAccessible::Button);
    // WriterCommands.xcu supplies the official compact toolbar label.
    QCOMPARE(buttonAccessible->text(QAccessible::Name), QString("New"));
    QVERIFY(!buttonAccessible->state().disabled);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::paragraphStyleCreationFinished);

    // The original top-level Styles menu reaches the same typed action.
    auto *stylesMenu = findItem("classic-menu-5");
    QVERIFY(stylesMenu);
    pressRenderedButton(stylesMenu);
    QQuickItem *menuEntry = nullptr;
    QTRY_VERIFY((menuEntry = findItem(
                     "classic-menu-entry-writer.createParagraphStyle")) &&
                menuEntry->isVisible() && menuEntry->isEnabled());
    auto *entryAccessible = QAccessible::queryAccessibleInterface(menuEntry);
    QVERIFY(entryAccessible && !entryAccessible->state().disabled);
    QVERIFY(!menuEntry->property("displayLabel").toString().isEmpty());
    QCOMPARE(entryAccessible->text(QAccessible::Name),
             menuEntry->property("displayLabel").toString());
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    int createIndex = -1;
    for (int i = 0; i < menuList->property("count").toInt(); ++i) {
      menuList->setProperty("currentIndex", i);
      QCoreApplication::processEvents();
      auto *candidate =
          menuList->property("currentItem").value<QQuickItem *>();
      if (candidate && candidate->objectName() ==
                           "classic-menu-entry-writer.createParagraphStyle") {
        createIndex = i;
        break;
      }
    }
    QVERIFY(createIndex >= 0);
    menuList->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    auto *dialog =
        window->findChild<QObject *>("paragraphStyleCreationDialog");
    QVERIFY(dialog);
    QTRY_COMPARE(triggered.size(), 1);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *field = findItem("paragraphStyleCreationName");
    auto *accept = findItem("paragraphStyleCreationAccept");
    auto *cancel = findItem("paragraphStyleCreationCancel");
    QVERIFY(field && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                field->hasActiveFocus());
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.createParagraphStyle"));
    QVERIFY(!accept->isEnabled() && !session->dirty());
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    // Toolbar mouse activation, keyboard editing and Return submission
    // exercise the user-facing dialog while the typed API remains the
    // mutation owner.
    pressRenderedButton(button);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                field->hasActiveFocus());
    QCOMPARE(triggered.size(), 2);
    auto *fieldAccessible = QAccessible::queryAccessibleInterface(field);
    QVERIFY(fieldAccessible &&
            fieldAccessible->role() == QAccessible::EditableText);
    QCOMPARE(fieldAccessible->text(QAccessible::Name),
             QString("New paragraph style name"));
    const auto guardedEpoch = session->documentEpoch();
    QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_S,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_P,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(session->documentEpoch(), guardedEpoch);
    QVERIFY(dialog->property("visible").toBool() &&
            field->hasActiveFocus());
    for (char ch : QByteArray("LMBodyA"))
      QTest::keyClick(window, ch);
    QTRY_VERIFY(!accept->isEnabled());
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    for (char ch : QByteArray("LM UI Style"))
      QTest::keyClick(window, ch);
    QTRY_VERIFY(accept->isEnabled());
    capture("classic-style-creation-dialog");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value,
                 QString("LM UI Style"));
    QTRY_VERIFY(session->paragraphStyles().contains("LM UI Style"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-style-creation-applied");

    // A document switch invalidates the old request context and readonly
    // state disables both the original action and its rendered toolbar entry.
    button->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(dialog->property("visible").toBool());
    session->close(true);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly style update.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!button->isEnabled() && !action->enabled);
    buttonAccessible = QAccessible::queryAccessibleInterface(button);
    QVERIFY(buttonAccessible && buttonAccessible->state().disabled);
    QVERIFY(!session->dirty());
    capture("classic-style-creation-readonly");
  }
  void classicParagraphStyleSidebarWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("inspectorOpen", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/style sidebar UI 中文.odt";
    QVERIFY(QFile::copy(
        fixtureDir.filePath("style update validation.odt"), owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-style-sidebar-failure");
      session->close(true);
      window->setProperty("inspectorOpen", false);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document =
        window->findChild<lm::ModernDocumentView *>("documentView");
    auto *stylesDeck = findItem("classicSidebarRail-StyleListDeck");
    QVERIFY(document && stylesDeck && stylesDeck->isVisible());
    pressRenderedButton(stylesDeck);
    auto *list = findItem("classicParagraphStyleList");
    QVERIFY(list && list->isVisible());
    QTRY_COMPARE(list->property("count").toInt(),
                 session->paragraphStyles().size());
    auto *listAccessible = QAccessible::queryAccessibleInterface(list);
    QVERIFY(listAccessible);
    QCOMPARE(listAccessible->text(QAccessible::Name), QString("Style List"));
    const int bodyB = session->paragraphStyles().indexOf("LMBodyB");
    QVERIFY(bodyB >= 0);
    QVERIFY(QMetaObject::invokeMethod(
        list, "positionViewAtIndex", Q_ARG(int, bodyB), Q_ARG(int, 0)));
    QQuickItem *row = nullptr;
    QTRY_VERIFY((row = findItem(
        "classicParagraphStyle-" + QString::number(bodyB))) &&
        row->isVisible());
    auto *rowAccessible = QAccessible::queryAccessibleInterface(row);
    QVERIFY(rowAccessible);
    QCOMPARE(rowAccessible->text(QAccessible::Name), QString("LMBodyB"));
    capture("classic-style-sidebar-ready");

    // Official StyleList activates a style from the list. Select through the
    // real pointer surface and activate with its keyboard contract, then reset
    // the owned document before destructive work. Qt's offscreen synthetic
    // double-click does not drive this delegate reliably; the production
    // double-tap handler remains available for real pointer input.
    auto *styleCommand = commands->get("writer.paragraphStyle");
    QVERIFY(styleCommand);
    QTRY_VERIFY(styleCommand->enabled && session->textContextValid());
    const auto rowCenter =
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint();
    QTest::mouseClick(window, Qt::LeftButton, {}, rowCenter);
    QTRY_COMPARE(list->property("currentIndex").toInt(), bodyB);
    auto *sidebar = findItem("classicSidebar");
    QVERIFY(sidebar);
    QSignalSpy applicationRequested(
        sidebar, SIGNAL(paragraphStyleApplicationRequested(QString)));
    QSignalSpy registryTriggered(commands.get(),
                                 &lm::CommandRegistry::triggered);
    row->forceActiveFocus();
    QTRY_VERIFY(row->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(applicationRequested.size(), 1);
    QTRY_COMPARE(registryTriggered.size(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(
        commands->get("writer.paragraphStyle")->value,
        QString("LMBodyB"), 10000);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(commands->get("writer.paragraphStyle")->value,
                 QString("LMBodyA"));
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    const int freshBodyB = session->paragraphStyles().indexOf("LMBodyB");
    QVERIFY(freshBodyB >= 0);
    QVERIFY(QMetaObject::invokeMethod(
        list, "positionViewAtIndex", Q_ARG(int, freshBodyB), Q_ARG(int, 0)));
    QTRY_VERIFY((row = findItem(
        "classicParagraphStyle-" + QString::number(freshBodyB))) &&
        row->isVisible());

    // The official sidebar owns Delete in its row context menu. The bounded
    // Qt surface conservatively confirms every target because public LOK does
    // not expose IsUserDefined/IsUsed metadata.
    QTest::mouseClick(
        window, Qt::RightButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint());
    QQuickItem *deleteEntry = nullptr;
    QTRY_VERIFY((deleteEntry = findItem(
        "classicParagraphStyleDelete-" + QString::number(freshBodyB))) &&
        deleteEntry->isVisible() && deleteEntry->isEnabled());
    pressRenderedButton(deleteEntry);
    auto *dialog =
        window->findChild<QObject *>("paragraphStyleDeletionDialog");
    auto *accept = findItem("paragraphStyleDeletionAccept");
    auto *cancel = findItem("paragraphStyleDeletionCancel");
    QVERIFY(dialog && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool() &&
                cancel->hasActiveFocus());
    QCOMPARE(dialog->property("styleName").toString(), QString("LMBodyB"));
    auto *acceptAccessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(acceptAccessible && !acceptAccessible->state().disabled);
    QCOMPARE(acceptAccessible->text(QAccessible::Name), QString("Delete"));
    const auto guardedEpoch = session->documentEpoch();
    QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_O, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_F, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_P,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(session->documentEpoch(), guardedEpoch);
    QVERIFY(dialog->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::mouseClick(
        window, Qt::RightButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint());
    QTRY_VERIFY(deleteEntry->isVisible() && deleteEntry->isEnabled());
    pressRenderedButton(deleteEntry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QSignalSpy finished(
        session.get(), &lm::DocumentSession::paragraphStyleDeletionFinished);
    pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(!session->paragraphStyles().contains("LMBodyB"));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(document->hasActiveFocus());
    capture("classic-style-sidebar-deleted");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(session->paragraphStyles().contains("LMBodyB"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(!session->paragraphStyles().contains("LMBodyB"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(!session->paragraphStyles().contains("LMBodyB") &&
            !session->dirty());

    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly style update.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!session->paragraphStyleDeletionAvailable());
    const int title = session->paragraphStyles().indexOf("Title");
    QVERIFY(title >= 0);
    QTRY_VERIFY((row = findItem(
        "classicParagraphStyle-" + QString::number(title))) &&
        row->isVisible());
    QTest::mouseClick(
        window, Qt::RightButton, {},
        row->mapToScene(QPointF(row->width() / 2, row->height() / 2))
            .toPoint());
    QTRY_VERIFY((deleteEntry = findItem(
        "classicParagraphStyleDelete-" + QString::number(title))) &&
        deleteEntry->isVisible());
    QVERIFY(!deleteEntry->isEnabled());
    auto *readonlyAccessible = QAccessible::queryAccessibleInterface(deleteEntry);
    QVERIFY(readonlyAccessible);
    QCOMPARE(readonlyAccessible->text(QAccessible::Name), QString("Delete…"));
    QTRY_VERIFY(QAccessible::queryAccessibleInterface(deleteEntry)
                    ->state().disabled);
    QTest::keyClick(window, Qt::Key_Escape);
    QVERIFY(!session->dirty());
    capture("classic-style-sidebar-readonly");
    // Let the reused ListView release delegates before the shared QML engine
    // is destroyed; otherwise Qt can report an in-progress incubation item.
    session->close(true);
    QTRY_COMPARE(list->property("count").toInt(), 0);
    QCoreApplication::sendPostedEvents();
    QCoreApplication::processEvents();
  }
  void classicListWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/list selector 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *bullet = findItem("tool-writer.bullets");
    auto *number = findItem("tool-writer.numbering");
    QVERIFY(document && bullet && number);
    QTRY_VERIFY(bullet->isEnabled() && number->isEnabled());
    auto *a = QAccessible::queryAccessibleInterface(bullet);
    QVERIFY(a && a->state().checkable && !a->state().checked && !a->state().disabled);
    QCOMPARE(a->text(QAccessible::Name), QString("Unordered List"));
    auto *n = QAccessible::queryAccessibleInterface(number);
    QVERIFY(n && n->state().checkable && !n->state().checked);
    QCOMPARE(n->text(QAccessible::Name), QString("Ordered List"));
    QVERIFY(commands->trigger("edit.selectAll"));
    document->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-list-initial");
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    click(bullet->objectName());
    QTRY_VERIFY(commands->get("writer.bullets")->checked);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(a->state().checked && !n->state().checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-list-bullets");
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!commands->get("writer.bullets")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(commands->get("writer.bullets")->checked);
    QCOMPARE(dispatched.size(), 3);
    click(number->objectName());
    QTRY_VERIFY(commands->get("writer.numbering")->checked && !commands->get("writer.bullets")->checked);
    QCOMPARE(dispatched.size(), 4);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!a->state().checked && n->state().checked);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-list-numbering");
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QCOMPARE(dispatched.size(), 5);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY(commands->get("writer.numbering")->checked && !commands->get("writer.bullets")->checked);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.numbering")->checked);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.numbering")->checked);
    QVERIFY(!session->dirty());
    const auto count = dispatched.size();
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !bullet->isEnabled() && !number->isEnabled());
    QVERIFY(a->state().disabled && n->state().disabled);
    click(bullet->objectName());
    click(number->objectName());
    QCOMPARE(dispatched.size(), count);
    QVERIFY(!session->dirty());
    capture("classic-list-readonly");
    session->close(true);
    QVERIFY(!bullet->isEnabled() && !number->isEnabled());
  }
  void classicListActionWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/list actions UI 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("separate number lists.odt"),
                        owned));
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("classic-list-actions-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    auto *chrome = findItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(document && chrome && popup);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.numbering")->checked);
    QTRY_VERIFY(commands->get("writer.removeList")->enabled &&
                commands->get("writer.restartNumbering")->enabled &&
                commands->get("writer.continueNumbering")->enabled);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::listActionFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);

    QQuickItem *entries = nullptr;
    const auto openListMenu = [&] {
      if (auto *top = findItem("classic-menu-4"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *format = nullptr;
        QTRY_VERIFY((format = findItem(
                         "classic-menu-entry-.uno:FormatMenu")) &&
                    format->isVisible());
        pressRenderedButton(format);
      }
      QTRY_VERIFY(popup->property("visible").toBool());
      QQuickItem *submenu = nullptr;
      QTRY_VERIFY((submenu = findItem(
                       "classic-menu-entry-.uno:FormatBulletsMenu")) &&
                  submenu->isVisible());
      pressRenderedButton(submenu);
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      for (const auto &id : {QString("writer.removeList"),
                             QString("writer.restartNumbering"),
                             QString("writer.continueNumbering")}) {
        bool found = false;
        for (const auto &item : items)
          found |= item.toMap().value("registryId").toString() == id;
        QVERIFY2(found, qPrintable(id));
      }
    };
    const auto entryFor = [&](const QString &id) {
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      int index = -1;
      for (int i = 0; i < items.size(); ++i)
        if (items[i].toMap().value("registryId").toString() == id)
          index = i;
      if (index < 0)
        return static_cast<QQuickItem *>(nullptr);
      entries->setProperty("currentIndex", index);
      QCoreApplication::processEvents();
      return entries->property("currentItem").value<QQuickItem *>();
    };

    openListMenu();
    auto *restart = entryFor("writer.restartNumbering");
    QVERIFY(restart && restart->isEnabled() &&
            restart->objectName() ==
                "classic-menu-entry-writer.restartNumbering");
    auto *accessible = QAccessible::queryAccessibleInterface(restart);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Restart Numbering"));
    capture("classic-list-actions-menu");
    pressRenderedButton(restart);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.restartNumbering"));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    capture("classic-list-actions-restarted");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty());

    openListMenu();
    auto *continuation = entryFor("writer.continueNumbering");
    QVERIFY(continuation && continuation->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(continuation);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Add to List"));
    entries->forceActiveFocus();
    QTRY_VERIFY(entries->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.continueNumbering"));
    QTRY_VERIFY(document->hasActiveFocus() && session->dirty());
    capture("classic-list-actions-continued");

    openListMenu();
    auto *remove = entryFor("writer.removeList");
    QVERIFY(remove && remove->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(remove);
    QVERIFY(accessible && !accessible->state().disabled &&
            accessible->state().checkable && !accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name), QString("No List"));
    remove->forceActiveFocus();
    QTRY_VERIFY(remove->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    QCOMPARE(triggered.last()[0].toString(), QString("writer.removeList"));
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(!commands->get("writer.numbering")->checked);
    capture("classic-list-actions-removed");

    const auto triggerCount = triggered.size();
    session->close(true);
    QTRY_VERIFY(!session->ready());
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly number list.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    for (const auto &id : {"writer.removeList", "writer.restartNumbering",
                           "writer.continueNumbering"})
      QVERIFY(!commands->get(id)->enabled);
    openListMenu();
    restart = entryFor("writer.restartNumbering");
    QVERIFY(restart && !restart->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(restart);
    QVERIFY(accessible && accessible->state().disabled);
    entries->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), triggerCount);
    QVERIFY(!session->dirty());
    capture("classic-list-actions-readonly");
  }
  void classicLineSpacingWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/line spacing 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QQuickItem *entries = nullptr;
    QVERIFY(document && menu && cascade);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing1")->enabled);
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    const auto showSpacing = [&] {
      if (findItem("classic-menu-4") && findItem("classic-menu-4")->isVisible())
        click("classic-menu-4");
      else {
        click("classicCollapsedMenu");
        QTRY_VERIFY(menu->property("visible").toBool());
        QTRY_VERIFY(findItem("classic-menu-entry-.uno:FormatMenu"));
        click("classic-menu-entry-.uno:FormatMenu");
      }
      QTRY_VERIFY(menu->property("visible").toBool());
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      QTRY_VERIFY(findItem("classic-menu-entry-.uno:FormatSpacingMenu"));
      click("classic-menu-entry-.uno:FormatSpacingMenu");
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      QTRY_COMPARE(entries->property("count").toInt(), 10);
      QTRY_VERIFY(findItem("classic-menu-entry-writer.lineSpacing1") &&
                  findItem("classic-menu-entry-writer.lineSpacing15") &&
                  findItem("classic-menu-entry-writer.lineSpacing2") &&
                  findItem("classic-menu-entry-.uno:SpacePara115"));
    };
    const auto closeSpacingMenu = [&] {
      if (cascade->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!cascade->property("visible").toBool() &&
                    menu->property("visible").toBool());
      }
      if (menu->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());
      }
    };
    const auto showToolbarSpacing = [&] {
      auto *bar = findItem("classicFormatToolbar");
      auto *button = findItem("classic-reference-.uno:LineSpacing");
      auto *dropDown = findItem("classic-dropdown-.uno:LineSpacing");
      QVERIFY(bar && button && dropDown);
      revealFormatEntries(button, dropDown, bar);
      QVERIFY(button->isEnabled() && dropDown->isEnabled());
      auto *buttonAccessible = QAccessible::queryAccessibleInterface(button);
      auto *dropDownAccessible = QAccessible::queryAccessibleInterface(dropDown);
      QVERIFY(buttonAccessible && dropDownAccessible);
      QCOMPARE(buttonAccessible->text(QAccessible::Name),
               QString("Line Spacing"));
      QCOMPARE(dropDownAccessible->text(QAccessible::Name),
               QString("Line Spacing options"));
      click(button->objectName());
      QTRY_VERIFY(menu->property("visible").toBool());
      entries = findItem("classicMenuEntries");
      QVERIFY(entries);
      QTRY_COMPARE(entries->property("count").toInt(), 4);
      QTRY_VERIFY(findItem("classic-menu-entry-writer.lineSpacing1") &&
                  findItem("classic-menu-entry-writer.lineSpacing15") &&
                  findItem("classic-menu-entry-writer.lineSpacing2") &&
                  findItem("classic-menu-entry-.uno:SpacePara115"));
    };
    showToolbarSpacing();
    auto *one = findItem("classic-menu-entry-writer.lineSpacing1");
    auto *oneHalf = findItem("classic-menu-entry-writer.lineSpacing15");
    auto *two = findItem("classic-menu-entry-writer.lineSpacing2");
    auto *unsupported = findItem("classic-menu-entry-.uno:SpacePara115");
    QVERIFY(one && oneHalf && two && unsupported);
    QVERIFY(one->isEnabled() && oneHalf->isEnabled() && two->isEnabled() && !unsupported->isEnabled());
    auto *a = QAccessible::queryAccessibleInterface(oneHalf);
    QVERIFY(a && a->state().checkable && !a->state().checked && !a->state().disabled);
    QVERIFY(QAccessible::queryAccessibleInterface(unsupported)->state().disabled);
    click(unsupported->objectName());
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(menu->property("visible").toBool() && !session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-spacing-menu-initial");
    click(oneHalf->objectName());
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-spacing-one-half");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing1")->checked);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    auto *toolbarDropDown = findItem("classic-dropdown-.uno:LineSpacing");
    QVERIFY(toolbarDropDown && toolbarDropDown->isEnabled());
    toolbarDropDown->forceActiveFocus();
    QTRY_VERIFY(toolbarDropDown->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("visible").toBool());
    QTRY_COMPARE(findItem("classicMenuEntries")->property("count").toInt(), 4);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    QTRY_VERIFY(toolbarDropDown->hasActiveFocus());
    showSpacing();
    // ListView keyboard selection is the actual menu navigation path.
    entries->setProperty("currentIndex", 0);
    entries->forceActiveFocus();
    for (int i = 0; i < 3; ++i) QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(entries->property("currentIndex").toInt(), 3);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(commands->get("writer.lineSpacing2")->checked);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(dispatched.size(), 4);
    showSpacing();
    two = findItem("classic-menu-entry-writer.lineSpacing2");
    QVERIFY(two && two->isEnabled());
    two->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(commands->get("writer.lineSpacing2")->checked);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(dispatched.size(), 5);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-spacing-double");
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.lineSpacing2")->checked);
    QVERIFY(!session->dirty());
    showSpacing();
    QVERIFY(findItem("classic-menu-entry-writer.lineSpacing2")->property("checked").toBool());
    QVERIFY(QAccessible::queryAccessibleInterface(findItem("classic-menu-entry-writer.lineSpacing2"))->state().checked);
    capture("classic-spacing-reopened-checked");
    closeSpacingMenu();
    QTRY_VERIFY(findItem("classic-menu-4")->hasActiveFocus());
    // Exercise the same real checked/disabled delegates across the existing
    // experimental skins and densities, without changing Classic identities.
    for (int skin = 0; skin < 2; ++skin)
      for (int density = 0; density < 3; ++density)
        for (bool dark : {false, true}) {
          configure(skin, density, dark, density == 2, dark ? "zh" : "en");
          window->resize(1280, 800);
          showSpacing();
          auto *entry = findItem("classic-menu-entry-writer.lineSpacing2");
          QVERIFY(entry && entry->isEnabled() && entry->property("checked").toBool());
          QVERIFY(QAccessible::queryAccessibleInterface(entry)->state().checked);
          QVERIFY(menu->property("x").toReal() >= 0 && menu->property("y").toReal() >= 0);
          QVERIFY(menu->property("x").toReal() + menu->property("width").toReal() <= window->width());
          QVERIFY(menu->property("y").toReal() + menu->property("height").toReal() <= window->height());
          capture(QString("classic-spacing-skin-%1-density-%2-dark-%3").arg(skin).arg(density).arg(dark));
          closeSpacingMenu();
        }
    for (int width : {800, 390}) {
      configure(0, 2, false, false, "zh");
      window->resize(width, 760);
      QTest::qWait(30);
      showSpacing();
      auto *entry = findItem("classic-menu-entry-writer.lineSpacing2");
      QVERIFY(entry && entry->isEnabled() && entry->property("checked").toBool());
      QVERIFY(menu->property("x").toReal() >= 0 && menu->property("y").toReal() >= 0);
      QVERIFY(menu->property("x").toReal() + menu->property("width").toReal() <= window->width());
      QVERIFY(menu->property("y").toReal() + menu->property("height").toReal() <= window->height());
      capture(QString("classic-spacing-narrow-%1").arg(width));
      closeSpacingMenu();
      auto *formatMenu = findItem("classic-menu-4");
      if (formatMenu && formatMenu->isVisible()) {
        QTRY_VERIFY(formatMenu->hasActiveFocus());
      } else {
        auto *collapsed = findItem("classicCollapsedMenu");
        QVERIFY(collapsed && collapsed->isVisible());
        QTRY_VERIFY(collapsed->hasActiveFocus());
      }
    }
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly());
    auto *readonlyButton = findItem("classic-reference-.uno:LineSpacing");
    auto *readonlyDropDown = findItem("classic-dropdown-.uno:LineSpacing");
    QVERIFY(readonlyButton && readonlyDropDown);
    QTRY_VERIFY(!readonlyButton->isEnabled() && !readonlyDropDown->isEnabled());
    QVERIFY(QAccessible::queryAccessibleInterface(readonlyButton)->state().disabled);
    QVERIFY(QAccessible::queryAccessibleInterface(readonlyDropDown)->state().disabled);
    showSpacing();
    for (const auto &id : {"writer.lineSpacing1", "writer.lineSpacing15", "writer.lineSpacing2"}) {
      auto *entry = findItem(QString("classic-menu-entry-") + id);
      QVERIFY(entry && !entry->isEnabled());
      QVERIFY(QAccessible::queryAccessibleInterface(entry)->state().disabled);
    }
    QVERIFY(!session->dirty());
    capture("classic-spacing-readonly");
    closeSpacingMenu();
  }
  void classicParagraphSpacingWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/paragraph spacing 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("formatting validation.odt"), owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *increase = findItem("tool-writer.paragraphSpacingIncrease");
    auto *decrease = findItem("tool-writer.paragraphSpacingDecrease");
    QVERIFY(document && increase && decrease);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(increase->isEnabled() && !decrease->isEnabled());
    auto *a = QAccessible::queryAccessibleInterface(increase);
    auto *d = QAccessible::queryAccessibleInterface(decrease);
    QVERIFY(a && d && !a->state().disabled && d->state().disabled && !a->state().checkable);
    QCOMPARE(a->text(QAccessible::Name), QString("Increase Paragraph Spacing"));
    QCOMPARE(d->text(QAccessible::Name), QString("Decrease Paragraph Spacing"));
    auto *bar = findItem("classicFormatToolbar");
    QVERIFY(bar);
    revealFormatEntries(increase, decrease, bar);
    QVERIFY(bar->property("contentX").toReal() > 0);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0 && session->pendingTileCount() == 0, 20000);
    capture("classic-paragraph-spacing-initial");
    QVERIFY(commands->trigger("edit.selectAll"));
    QSignalSpy dispatched(commands.get(), &lm::CommandRegistry::triggered);
    click(increase->objectName());
    QTRY_VERIFY(decrease->isEnabled() && session->dirty() && !session->dirtyStateUnknown());
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!d->state().disabled);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-paragraph-spacing-increased");
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!decrease->isEnabled());
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(decrease->isEnabled());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTRY_VERIFY(increase->isEnabled() && decrease->isEnabled());
    QVERIFY(!session->dirty());
    capture("classic-paragraph-spacing-reopened");
    QVERIFY(commands->trigger("edit.selectAll"));
    const auto count = dispatched.size();
    decrease->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!decrease->isEnabled());
    QCOMPARE(dispatched.size(), count + 1);
    document->forceActiveFocus();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount() == 0, 20000);
    capture("classic-paragraph-spacing-decreased");
    // The disabled native lower bound does not dispatch another no-op intent.
    click(decrease->objectName());
    QCOMPARE(dispatched.size(), count + 1);
    // Distinct margins make both native actions unavailable for SelectAll.
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    click(increase->objectName());
    QTRY_VERIFY(decrease->isEnabled());
    QVERIFY(commands->trigger("edit.selectAll"));
    QTRY_VERIFY(!increase->isEnabled() && !decrease->isEnabled());
    QVERIFY(a->state().disabled && d->state().disabled);
    capture("classic-paragraph-spacing-mixed");
    session->close(true);
    QVERIFY(!increase->isEnabled() && !decrease->isEnabled());
    session->open(QUrl::fromLocalFile(fixtureDir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QVERIFY(session->readOnly() && !increase->isEnabled() && !decrease->isEnabled());
    capture("classic-paragraph-spacing-readonly");
    QVERIFY(!session->dirty());
  }
  void classicListIndentWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/list indent 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("formatting validation.odt"),owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *increase = findItem("tool-writer.indentIncrease");
    auto *decrease = findItem("tool-writer.indentDecrease"); auto *bar = findItem("classicFormatToolbar");
    QVERIFY(document && increase && decrease && bar);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.indentIncrease")->stateObserved && commands->get("writer.indentDecrease")->stateObserved);
    QVERIFY(!increase->isEnabled() && !decrease->isEnabled());
    auto *a=QAccessible::queryAccessibleInterface(increase);auto *d=QAccessible::queryAccessibleInterface(decrease);
    QVERIFY(a && d && a->state().disabled && d->state().disabled && !a->state().checkable);
    QCOMPARE(a->text(QAccessible::Name),QString("Increase Indent")); QCOMPARE(d->text(QAccessible::Name),QString("Decrease Indent"));
    revealFormatEntries(increase,decrease,bar); capture("classic-list-indent-plain-disabled");
    QVERIFY(commands->trigger("edit.selectAll")); QVERIFY(commands->trigger("writer.bullets"));
    QTRY_VERIFY(commands->get("writer.bullets")->checked && increase->isEnabled() && !decrease->isEnabled());
    QVERIFY(!a->state().disabled && d->state().disabled); capture("classic-list-indent-base");
    QSignalSpy dispatched(commands.get(),&lm::CommandRegistry::triggered);
    click(increase->objectName()); QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(decrease->isEnabled() && !d->state().disabled);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); QCOMPARE(dispatched.size(),1);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-list-indent-nested");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_VERIFY(!decrease->isEnabled());
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier);
    QTRY_VERIFY(decrease->isEnabled());
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTRY_VERIFY(increase->isEnabled() && decrease->isEnabled()); QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-list-indent-reopened");
    QVERIFY(commands->trigger("edit.selectAll")); decrease->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Space);
    QTRY_VERIFY(!decrease->isEnabled()); document->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-list-indent-decreased");
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10);
      QVERIFY(increase->isEnabled() && !decrease->isEnabled());
      QCOMPARE(a->text(QAccessible::Name),QString("Increase Indent")); QVERIFY(!a->state().checkable && d->state().disabled);
      checkLabels(window->contentItem());
    }
    configure(0,0,false,false,"en");
    QVERIFY(commands->trigger("writer.bullets")); QTRY_VERIFY(!commands->get("writer.bullets")->checked);
    QTRY_VERIFY(!increase->isEnabled() && !decrease->isEnabled());
    QVERIFY(!commands->trigger("writer.indentIncrease"));
    session->close(true); QVERIFY(!increase->isEnabled() && !decrease->isEnabled());
    session->open(QUrl::fromLocalFile(dir.filePath("readonly list.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !increase->isEnabled() && !decrease->isEnabled() && !session->dirty());
    QTRY_COMPARE(commands->get("writer.bullets")->value, QString("false"));
    QVERIFY(!commands->get("writer.bullets")->checked);
    QVERIFY(a->state().disabled && d->state().disabled); capture("classic-list-indent-readonly");
  }
  void classicEscapementWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned=temporary.path()+"/escapement 中文.odt"; QVERIFY(QFile::copy(dir.filePath("reset validation.odt"),owned));
    auto closeOwned=qScopeGuard([&]{session->close(true);}); session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView"); auto *bar=findItem("classicFormatToolbar");
    auto *sup=findItem("tool-writer.superscript"), *sub=findItem("tool-writer.subscript");
    auto *raised=commands->get("writer.superscript"), *lowered=commands->get("writer.subscript");
    QVERIFY(document && bar && sup && sub && raised && lowered);
    auto *a=QAccessible::queryAccessibleInterface(sup), *b=QAccessible::queryAccessibleInterface(sub); QVERIFY(a && b);
    const auto check=[&](bool up,bool down) {
      QTRY_VERIFY(raised->enabled && lowered->enabled && sup->isEnabled() && sub->isEnabled());
      QTRY_COMPARE(raised->checked,up); QTRY_COMPARE(lowered->checked,down);
      QTRY_COMPARE(sup->property("checked").toBool(),up); QTRY_COMPARE(sub->property("checked").toBool(),down);
      QVERIFY(a->state().checkable && b->state().checkable && !a->state().disabled && !b->state().disabled);
      QCOMPARE(a->state().checked,up); QCOMPARE(b->state().checked,down);
    };
    check(false,false); QCOMPARE(a->text(QAccessible::Name),QString("Superscript")); QCOMPARE(b->text(QAccessible::Name),QString("Subscript"));
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.fontSize")->stateObserved && commands->get("writer.fontSize")->indeterminate);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs()>=0 && document->visibleTileCount()>0 && session->pendingTileCount()==0,20000);
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady); session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(),10000);
    QCOMPARE(selection.last()[0].toString().trimmed(),QString("Alpha formatting sample.\nBeta formatting sample."));
    const auto paper=(document->mapToScene(document->documentToItem(QPointF(0,0))+QPointF(40,40))*window->devicePixelRatio()).toPoint();
    QTRY_COMPARE_WITH_TIMEOUT(window->grabWindow().pixelColor(paper),QColor(Qt::white),20000);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool()); capture("classic-escapement-before");
    QSignalSpy dispatched(commands.get(),&lm::CommandRegistry::triggered);
    click(sup->objectName()); check(true,false); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.size(),1); QCOMPARE(dispatched.last()[0].toString(),raised->id);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-escapement-super");
    click(sub->objectName()); check(false,true); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.last()[0].toString(),lowered->id); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-escapement-sub");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(true,false);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(false,true);
    sup->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier); QVERIFY(!sup->hasActiveFocus()); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(sup->hasActiveFocus());
    auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space); QTRY_COMPARE(dispatched.size(),count+1); check(true,false);
    sub->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE(dispatched.size(),count+1); check(false,true);
    auto *actions=a->actionInterface(); QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); actions->doAction(QAccessibleActionInterface::pressAction()); QTRY_COMPARE(dispatched.size(),count+1); check(true,false);
    document->forceActiveFocus(); QSignalSpy saved(session.get(),&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!sup->isEnabled() && !sub->isEnabled()); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); check(true,false);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-escapement-reopened");
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(true,false); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    // The pinned Classic command reference is English. Shell localization does
    // not establish localized official command names; preserve reference labels.
    QCOMPARE(a->text(QAccessible::Name),QString("Superscript")); QCOMPARE(b->text(QAccessible::Name),QString("Subscript"));
    for(const int width:{800,390}) { window->resize(width,760); QTest::qWait(20); revealFormatEntries(sup,sub,bar); check(true,false); checkLabels(window->contentItem()); }
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier); check(false,false);
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_Escape); QCOMPARE(dispatched.size(),count);
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); session->open(QUrl::fromLocalFile(dir.filePath("readonly reset.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !sup->isEnabled() && !sub->isEnabled() && a->state().disabled && b->state().disabled);
    count=dispatched.size(); click(sup->objectName()); click(sub->objectName()); actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(),count); QVERIFY(!session->dirty()); capture("classic-escapement-readonly");
  }
  void classicStrikeoutWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned=temporary.path()+"/strikethrough 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("reset validation.odt"),owned));
    auto closeOwned=qScopeGuard([&]{session->close(true);});
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");
    auto *button=findItem("tool-writer.strikeout"); auto *bar=findItem("classicFormatToolbar"); auto *strike=commands->get("writer.strikeout");
    QVERIFY(document && button && bar && strike);
    auto *accessible=QAccessible::queryAccessibleInterface(button); QVERIFY(accessible);
    const auto check=[&](bool active) {
      QTRY_VERIFY(strike->stateObserved && button->isEnabled());
      QTRY_COMPARE(strike->checked,active); QTRY_COMPARE(button->property("checked").toBool(),active);
      QVERIFY(accessible->state().checkable && !accessible->state().disabled);
      QCOMPARE(accessible->state().checked,active);
      QCOMPARE(accessible->text(QAccessible::Name),QString("Strikethrough"));
    };
    check(false); document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection(); QTRY_VERIFY_WITH_TIMEOUT(!selection.isEmpty(),10000);
    QCOMPARE(selection.last()[0].toString().trimmed(),QString("Alpha formatting sample.\nBeta formatting sample."));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs()>=0 && document->visibleTileCount()>0 && session->pendingTileCount()==0,20000);
    const auto paper = (document->mapToScene(document->documentToItem(QPointF(0,0))+QPointF(40,40))*window->devicePixelRatio()).toPoint();
    QTRY_COMPARE_WITH_TIMEOUT(window->grabWindow().pixelColor(paper),QColor(Qt::white),20000);
    // A selection text reply and the first tile do not flush deferred native
    // formatting callbacks. Wait for Core's actual mixed state before evidence.
    QTRY_VERIFY(commands->get("writer.fontSize")->stateObserved && commands->get("writer.fontSize")->indeterminate);
    QTRY_VERIFY(commands->get("writer.fontSize")->value.isEmpty());
    capture("classic-strikeout-before");
    QSignalSpy dispatched(commands.get(),&lm::CommandRegistry::triggered);
    click(button->objectName()); check(true); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.size(),1); QCOMPARE(dispatched.last()[0].toString(),strike->id);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-strikeout-on");
    button->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);
    QVERIFY(!button->hasActiveFocus()); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(button->hasActiveFocus());
    auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space); QTRY_COMPARE(dispatched.size(),count+1); check(false);
    document->forceActiveFocus(); QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-strikeout-undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(false);
    button->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE(dispatched.size(),count+1); check(true);
    auto *actions=accessible->actionInterface(); QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); actions->doAction(QAccessibleActionInterface::pressAction()); QTRY_COMPARE(dispatched.size(),count+1); check(false);
    document->forceActiveFocus(); QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(true);
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!button->isEnabled() && !strike->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); check(true);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-strikeout-reopened");
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(true); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    for(const int width:{800,390}) { window->resize(width,760); QTest::qWait(20); revealFormatEntries(button,button,bar); check(true); checkLabels(window->contentItem()); }
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier); check(false);
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_Escape); QCOMPARE(dispatched.size(),count);
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); session->open(QUrl::fromLocalFile(dir.filePath("readonly reset.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !button->isEnabled() && accessible->state().disabled);
    count=dispatched.size(); click(button->objectName()); actions->doAction(QAccessibleActionInterface::pressAction());
    QCOMPARE(dispatched.size(),count); QVERIFY(!session->dirty()); capture("classic-strikeout-readonly");
  }
  void classicClearDirectFormattingWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/clear direct formatting 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("reset validation.odt"),owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");
    auto *button=findItem("tool-writer.clearDirectFormatting"); auto *bar=findItem("classicFormatToolbar");
    auto *reset=commands->get("writer.clearDirectFormatting");
    QVERIFY(document && button && bar && reset);
    QTRY_VERIFY(reset->stateObserved && button->isEnabled());
    auto *accessible=QAccessible::queryAccessibleInterface(button);
    QVERIFY(accessible && !accessible->state().disabled && !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),QString("Clear Direct Formatting"));
    QVERIFY(!button->property("checked").toBool());
    document->forceActiveFocus();
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    // Native fixture arrangement; no claim that inherited-style initial
    // font-family availability is solved by this ResetAttributes workflow.
    session->command(".uno:CharFontName",R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    QTRY_COMPARE(commands->get("writer.fontName")->value,QString("Liberation Mono"));
    QTRY_VERIFY(commands->get("writer.fontSize")->enabled);
    QVERIFY(commands->setValue("writer.fontSize","18.5"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value,QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold" )->enabled);
    QVERIFY(commands->trigger("writer.bold")); QTRY_VERIFY(commands->get("writer.bold")->checked);
    QTest::keyClick(window, Qt::Key_I, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.italic")->checked);
    QTest::keyClick(window, Qt::Key_U, Qt::ControlModifier);
    QTRY_VERIFY(commands->get("writer.underline")->checked);
    QTRY_VERIFY(commands->get("writer.strikeout")->enabled);
    QVERIFY(commands->trigger("writer.strikeout")); QTRY_VERIFY(commands->get("writer.strikeout")->checked);
    QTRY_VERIFY(commands->get("writer.alignCenter" )->enabled);
    QVERIFY(commands->trigger("writer.alignCenter")); QTRY_VERIFY(commands->get("writer.alignCenter")->checked);
    QTRY_VERIFY(commands->get("writer.bullets" )->enabled);
    QVERIFY(commands->trigger("writer.bullets")); QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentIncrease")->enabled);
    QVERIFY(commands->trigger("writer.indentIncrease")); QTRY_VERIFY(commands->get("writer.indentDecrease")->enabled);
    QTRY_VERIFY(commands->get("writer.lineSpacing15" )->enabled);
    QVERIFY(commands->trigger("writer.lineSpacing15")); QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-clear-direct-before");
    QSignalSpy dispatched(commands.get(),&lm::CommandRegistry::triggered);
    click(button->objectName()); QTRY_VERIFY(document->hasActiveFocus());
    const auto checkReset=[&] {
      QTRY_VERIFY(button->isEnabled() && reset->stateObserved);
      QTRY_VERIFY(commands->get("writer.fontSize")->indeterminate && commands->get("writer.fontSize")->value.isEmpty());
      QTRY_COMPARE(commands->get("writer.fontName")->value,QString("Liberation Serif"));
      QTRY_VERIFY(!commands->get("writer.bold")->checked && !commands->get("writer.italic")->checked && !commands->get("writer.underline")->checked && !commands->get("writer.strikeout")->checked && commands->get("writer.alignLeft")->checked && commands->get("writer.lineSpacing1")->checked);
      QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentDecrease")->enabled);
    };
    checkReset(); QCOMPARE(dispatched.size(),1);
    QCOMPARE(dispatched.last()[0].toString(),QString("writer.clearDirectFormatting"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-clear-direct-after");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier);
    QTRY_COMPARE(commands->get("writer.fontSize")->value,QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold")->checked && commands->get("writer.italic")->checked && commands->get("writer.underline")->checked && commands->get("writer.alignCenter")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); checkReset();
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!button->isEnabled() && !reset->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    checkReset(); QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-clear-direct-reopened");
    // Keyboard traversal/activation and accessibility use the real same command.
    button->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier);
    QVERIFY(!button->hasActiveFocus()); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(button->hasActiveFocus());
    auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space); QTRY_COMPARE(dispatched.size(),count+1); checkReset();
    button->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return); QTRY_COMPARE(dispatched.size(),count+1);
    auto *actions=accessible->actionInterface(); QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); actions->doAction(QAccessibleActionInterface::pressAction()); QTRY_COMPARE(dispatched.size(),count+1);
    document->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier);
    QTRY_COMPARE(dispatched.size(),count+1); QCOMPARE(dispatched.last()[0].toString(),reset->id); checkReset();
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_Escape); QCOMPARE(dispatched.size(),count);
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10);
      QVERIFY(button->isEnabled() && !accessible->state().disabled && !accessible->state().checkable);
      QCOMPARE(accessible->text(QAccessible::Name),QString("Clear Direct Formatting")); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    for(const int width:{800,390}) {
      window->resize(width,760); QTest::qWait(20); revealFormatEntries(button,button,bar);
      QVERIFY(button->isEnabled()); checkLabels(window->contentItem());
    }
    capture("classic-clear-direct-phone");
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); QVERIFY(!button->isEnabled() && !reset->stateObserved);
    session->open(QUrl::fromLocalFile(dir.filePath("readonly reset.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QTRY_COMPARE(reset->value,QString("disabled")); QVERIFY(session->readOnly() && !button->isEnabled());
    QVERIFY(accessible->state().disabled && !commands->trigger(reset->id));
    document->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_M,Qt::ControlModifier);
    QCOMPARE(dispatched.size(),count); QVERIFY(!session->dirty()); capture("classic-clear-direct-readonly");
  }
  void classicParagraphAlignmentWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = temporary.path() + "/alignment 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("alignment validation.odt"),owned));
    auto closeOwned = qScopeGuard([&] { session->close(true); });
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView"); auto *bar=findItem("classicFormatToolbar");
    const QStringList ids{"writer.alignLeft","writer.alignCenter","writer.alignRight","writer.alignJustify"};
    QList<QQuickItem *> buttons;
    for(const auto &id:ids) { auto *b=findItem("tool-"+id); QVERIFY(b); buttons.append(b); }
    QVERIFY(document && bar); bar->setProperty("contentX",0); QTRY_VERIFY(!bar->property("moving").toBool());
    const auto check=[&](int active) {
      for(int i=0;i<ids.size();++i) {
        QTRY_VERIFY(commands->get(ids[i])->stateObserved && buttons[i]->isEnabled());
        QTRY_COMPARE(commands->get(ids[i])->checked,i==active);
        auto *a=QAccessible::queryAccessibleInterface(buttons[i]); QVERIFY(a && !a->state().disabled && a->state().checkable);
        QCOMPARE(a->state().checked,i==active); QVERIFY(!a->text(QAccessible::Name).contains("not implemented"));
      }
    };
    check(0); QVERIFY(!session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-initial");
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier);
    click(buttons[1]->objectName()); QTRY_VERIFY(document->hasActiveFocus()); check(1);
    QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); check(0);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier); check(-1);
    capture("classic-alignment-mixed");
    QSignalSpy dispatched(commands.get(),&lm::CommandRegistry::triggered);
    click(buttons[3]->objectName()); check(3); QCOMPARE(dispatched.size(),1);
    QCOMPARE(dispatched.last()[0].toString(),QString("writer.alignJustify")); QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-justified");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(-1);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(3);
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    for(const auto &id:ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); check(3);
    QVERIFY(!session->dirty()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-reopened");
    buttons[0]->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(buttons[1]->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(buttons[2]->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab); QTRY_VERIFY(buttons[3]->hasActiveFocus());
    QTest::keyClick(window,Qt::Key_Tab,Qt::ShiftModifier); QTRY_VERIFY(buttons[2]->hasActiveFocus());
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTest::keyClick(window,Qt::Key_L,Qt::ControlModifier); check(0);
    auto *right=QAccessible::queryAccessibleInterface(buttons[2]);auto *actions=right->actionInterface();
    QVERIFY(actions && actions->actionNames().contains(QAccessibleActionInterface::pressAction()));
    actions->doAction(QAccessibleActionInterface::pressAction()); check(2);
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-alignment-right");
    buttons[3]->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Return); check(3);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_J,Qt::ControlModifier); check(3);
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(3); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    for(const int width:{800,390}) {
      window->resize(width,760); QTest::qWait(20); revealFormatEntries(buttons[2],buttons[3],bar); check(3); checkLabels(window->contentItem());
    }
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); for(const auto &id:ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->checked);
    session->open(QUrl::fromLocalFile(dir.filePath("readonly formatting.odt"))); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    QVERIFY(session->readOnly() && !session->dirty());
    for(int i=0;i<ids.size();++i) {
      QVERIFY(!buttons[i]->isEnabled() && !commands->trigger(ids[i]));
      QVERIFY(QAccessible::queryAccessibleInterface(buttons[i])->state().disabled);
    }
    capture("classic-alignment-readonly");
  }
  void classicParagraphDirectionWorkflow() {
    configure(0,0,false,false,"en"); window->resize(1440,900); window->setProperty("designMode",false);
    const auto dir=QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned=temporary.path()+"/paragraph direction 中文.odt";
    QVERIFY(QFile::copy(dir.filePath("alignment validation.odt"),owned));
    auto closeOwned=qScopeGuard([&]{session->close(true);});
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    auto *document=window->findChild<lm::ModernDocumentView *>("documentView");
    auto *bar=findItem("classicFormatToolbar");
    auto *ltr=findItem("tool-writer.directionLtr");
    auto *rtl=findItem("tool-writer.directionRtl");
    auto *ltrAction=commands->get("writer.directionLtr");
    auto *rtlAction=commands->get("writer.directionRtl");
    QVERIFY(document && bar && ltr && rtl && ltrAction && rtlAction);
    revealFormatEntries(ltr,rtl,bar);
    auto *ltrAccessible=QAccessible::queryAccessibleInterface(ltr);
    auto *rtlAccessible=QAccessible::queryAccessibleInterface(rtl);
    QVERIFY(ltrAccessible && rtlAccessible);
    const auto check=[&](int active) {
      const QList<lm::Command *> actions{ltrAction,rtlAction};
      const QList<QQuickItem *> buttons{ltr,rtl};
      const QList<QAccessibleInterface *> accessible{ltrAccessible,rtlAccessible};
      for(int i=0;i<actions.size();++i) {
        QTRY_VERIFY(actions[i]->stateObserved && actions[i]->enabled && buttons[i]->isEnabled());
        QTRY_VERIFY(!actions[i]->indeterminate);
        QTRY_COMPARE(actions[i]->checked,i==active);
        QTRY_COMPARE(buttons[i]->property("checked").toBool(),i==active);
        QVERIFY(accessible[i]->state().checkable && !accessible[i]->state().disabled);
        QCOMPARE(accessible[i]->state().checked,i==active);
      }
    };
    check(0); QVERIFY(!session->dirty());
    QCOMPARE(ltrAccessible->text(QAccessible::Name),QString("Left-To-Right"));
    QCOMPARE(rtlAccessible->text(QAccessible::Name),QString("Right-To-Left"));
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-paragraph-direction-ltr");

    QSignalSpy dispatched(commands.get(),&lm::CommandRegistry::triggered);
    document->forceActiveFocus(); QTRY_VERIFY(document->hasActiveFocus());
    click(rtl->objectName()); check(1); QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(dispatched.size(),1); QCOMPARE(dispatched.last()[0].toString(),rtlAction->id);
    QTRY_VERIFY(commands->get("writer.alignRight")->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-paragraph-direction-rtl");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier); check(0);
    QTRY_VERIFY(commands->get("writer.alignLeft")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QTest::keyClick(window,Qt::Key_Z,Qt::ControlModifier|Qt::ShiftModifier); check(1);
    QSignalSpy saved(session.get(),&lm::DocumentSession::saved); QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(),10000); QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!ltr->isEnabled() && !rtl->isEnabled()); QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); check(1);
    QVERIFY(!session->dirty()); QTRY_VERIFY_WITH_TIMEOUT(session->pendingTileCount()==0,20000); capture("classic-paragraph-direction-reopened");

    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier|Qt::ShiftModifier); check(0);
    QTest::keyClick(window,Qt::Key_D,Qt::ControlModifier|Qt::ShiftModifier); check(1);
    ltr->forceActiveFocus(); auto count=dispatched.size(); QTest::keyClick(window,Qt::Key_Space);
    QTRY_COMPARE(dispatched.size(),count+1); check(0);
    rtl->forceActiveFocus(); count=dispatched.size(); QTest::keyClick(window,Qt::Key_Return);
    QTRY_COMPARE(dispatched.size(),count+1); check(1);
    auto *ltrPress=ltrAccessible->actionInterface();
    QVERIFY(ltrPress && ltrPress->actionNames().contains(QAccessibleActionInterface::pressAction()));
    count=dispatched.size(); ltrPress->doAction(QAccessibleActionInterface::pressAction());
    QTRY_COMPARE(dispatched.size(),count+1); check(0);

    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier);
    QVERIFY(commands->trigger("writer.directionRtl")); check(1);
    QTest::keyClick(window,Qt::Key_End,Qt::ControlModifier); check(0);
    QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(!ltr->isEnabled() && !rtl->isEnabled());
    QVERIFY(ltrAction->stateObserved && rtlAction->stateObserved &&
            ltrAction->indeterminate && rtlAction->indeterminate &&
            !ltrAction->checked && !rtlAction->checked);
    QVERIFY(ltrAccessible->state().disabled && rtlAccessible->state().disabled);
    count=dispatched.size(); QTest::keyClick(window,Qt::Key_D,Qt::ControlModifier|Qt::ShiftModifier);
    QCOMPARE(dispatched.size(),count); capture("classic-paragraph-direction-mixed");

    document->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Home,Qt::ControlModifier); check(1);
    for(int skin=0;skin<2;++skin) for(int density=0;density<3;++density) for(bool dark:{false,true}) {
      configure(skin,density,dark,false,"en"); QTest::qWait(10); check(1); checkLabels(window->contentItem());
    }
    configure(0,2,false,true,"zh");
    QTRY_COMPARE(ltrAccessible->text(QAccessible::Name),QString::fromUtf8("从左向右"));
    QTRY_COMPARE(rtlAccessible->text(QAccessible::Name),QString::fromUtf8("从右向左"));
    for(const int width:{800,390}) {
      window->resize(width,760); QTest::qWait(20); revealFormatEntries(ltr,rtl,bar);
      check(1); checkLabels(window->contentItem());
    }
    configure(0,0,false,false,"en"); window->resize(1440,900); bar->setProperty("contentX",0);
    session->close(true); QVERIFY(!ltr->isEnabled() && !rtl->isEnabled());
    session->open(QUrl::fromLocalFile(dir.filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); QVERIFY(session->readOnly() && !session->dirty());
    QVERIFY(!ltr->isEnabled() && !rtl->isEnabled() &&
            ltrAccessible->state().disabled && rtlAccessible->state().disabled &&
            !commands->trigger(ltrAction->id) && !commands->trigger(rtlAction->id));
    capture("classic-paragraph-direction-readonly");
  }
  void classicTextToTableWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("blank validation.odt");
    const auto prefix = temporary.path() + "/UI text to table";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    const auto selectedText =
        QString::fromUtf8("A1 中文\tB1 value\nA2 first\tB2 结束");
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy selections(session.get(), &lm::DocumentSession::selectionReady);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy prepared(session.get(),
                        &lm::DocumentSession::textToTablePrepared);
    QSignalSpy converted(session.get(),
                         &lm::DocumentSession::textToTableFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("text-to-table-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("textToTableDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QGuiApplication::clipboard()->setText(selectedText);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    session->requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), 1, 10000);
    QCOMPARE(selections.last()[0].toString(), selectedText);

    auto *action = commands->get("writer.textToTable");
    QVERIFY(action && action->uno == ".uno:ConvertTextToTable" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable() &&
                                 action->enabled,
                             10000);
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openConvertMenu = [&](QQuickItem *&entry) {
      entry = nullptr;
      if (auto *top = findItem("classic-menu-6"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *table = nullptr;
        QTRY_VERIFY((table = findItem("classic-menu-entry-.uno:TableMenu")) &&
                    table->isVisible());
        pressRenderedButton(table);
      }
      auto *submenu =
          findCurrentEntry("classic-menu-entry-.uno:TableConvertMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      list = findItem("classicMenuEntries");
      QVERIFY(list);
      QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), 2, 1000);
      list->setProperty("currentIndex", 0);
      QPointer<QQuickItem> typedEntry;
      QTRY_VERIFY_WITH_TIMEOUT(
          (typedEntry = list->property("currentItem").value<QQuickItem *>()) &&
              typedEntry->objectName() ==
                  "classic-menu-entry-writer.textToTable",
          1000);
      QVERIFY(typedEntry->isVisible());
      entry = typedEntry.data();
    };

    QQuickItem *entry = nullptr;
    openConvertMenu(entry);
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Text to Table..."));
    capture("classic-text-to-table-menu");
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[3].toBool(),
             qPrintable(prepared.last()[4].toString()));
    QCOMPARE(prepared.last()[0].toULongLong(), session->documentEpoch());
    QCOMPARE(prepared.last()[1].toULongLong(),
             session->textContextGeneration());
    QVERIFY(prepared.last()[2].toULongLong() > 0);
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.textToTable"));
    auto *dialog = window->findChild<QObject *>("textToTableDialog");
    auto *tabs = findItem("textToTableTabs");
    auto *fixedOptions = findItem("textToTableFixedOptions");
    auto *accept = findItem("textToTableAccept");
    auto *cancel = findItem("textToTableCancel");
    QVERIFY(dialog && tabs && fixedOptions && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(window->property("tableConversionOpen").toBool());
    QVERIFY(tabs->isEnabled() && tabs->property("checked").toBool() &&
            accept->isEnabled());
    QTRY_VERIFY(tabs->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(tabs);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Tabs"));
    QVERIFY(accessible->text(QAccessible::Description).contains("table cells"));
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Convert text to table"));
    QCOMPARE(fixedOptions->property("text").toString(),
             QString("Tabs separate the selected text into table cells."));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("文本转换为表格"));
    QTRY_COMPARE(tabs->property("text").toString(),
                 QString::fromUtf8("制表符"));
    QTRY_COMPARE(accept->property("text").toString(),
                 QString::fromUtf8("转换"));
    QCOMPARE(QAccessible::queryAccessibleInterface(accept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("文本转换为表格"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString("Convert Text to Table"));
    capture("classic-text-to-table-dialog-cancel");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // A current operational preparation rejection is visible through the
    // application error notice without opening the conversion dialog. The
    // notice remains available even when a helper failure makes the session
    // not-ready; successful matching preparation is still the only dialog
    // opening path.
    QVERIFY(!session->prepareTextToTable(session->documentEpoch() + 1,
                                         session->textContextGeneration()));
    auto *notice = findItem("documentErrorNotice");
    QVERIFY(notice);
    QTRY_VERIFY(notice->isVisible());
    QCOMPARE(notice->property("text").toString(),
             session->textToTableError());
    QCOMPARE(notice->property("severity").toString(), QString("error"));
    QVERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    // A prepared ticket belongs to the exact native text selection. Moving
    // the caret closes the rendered dialog, clears the ticket, restores
    // document focus and never dispatches a conversion or edit intent.
    openConvertMenu(entry);
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto invalidationPrepareCount = prepared.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), invalidationPrepareCount + 1,
                              10000);
    QVERIFY2(prepared.last()[3].toBool(),
             qPrintable(prepared.last()[4].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto generation = session->textContextGeneration();
    QVERIFY(dialog->property("requestSelectionTicket").toULongLong() > 0);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1026); // com.sun.star.awt.Key.LEFT
    session->key(LOK_KEYEVENT_KEYUP, 0, 1026);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextGeneration() != generation,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), invalidationPrepareCount + 2,
                              10000);
    QVERIFY(!prepared.last()[3].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(dialog->property("requestSelectionTicket").toULongLong(), 0ULL);
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // Reopen the clean controlled fixture after the invalidation check, then
    // restore the exact native selection. This gives the capture handshake a
    // fresh context instead of racing the callback burst caused by collapsing
    // and immediately re-expanding the same selection.
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    const auto restoredSelectionCount = selections.size();
    session->requestSelection();
    QTRY_COMPARE_WITH_TIMEOUT(selections.size(), restoredSelectionCount + 1,
                              10000);
    QCOMPARE(selections.last()[0].toString(), selectedText);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable() && action->enabled,
                             10000);
    // Reopen through keyboard traversal and submit the prepared ticket. The
    // dialog exposes no unverified separators or format options.
    openConvertMenu(entry);
    QVERIFY(entry && entry->isEnabled());
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto finalPrepareCount = prepared.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), finalPrepareCount + 1, 10000);
    QVERIFY2(prepared.last()[3].toBool(),
             qPrintable(prepared.last()[4].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(tabs->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    capture("classic-text-to-table-dialog");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), 1, 15000);
    QVERIFY2(converted.last()[3].toBool(),
             qPrintable(converted.last()[4].toString()));
    QCOMPARE(converted.last()[0].toULongLong(), session->documentEpoch());
    QCOMPARE(converted.last()[1].toULongLong(),
             prepared.last()[1].toULongLong());
    QCOMPARE(converted.last()[2].toULongLong(),
             prepared.last()[2].toULongLong());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!session->textToTablePending());
    QTRY_VERIFY(!action->enabled);
    capture("classic-text-to-table-applied");

    const auto readonly = prefix + " readonly.odt";
    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(!session->textToTableAvailable() && !action->enabled);
    openConvertMenu(entry);
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-text-to-table-readonly");
    QCOMPARE(bytes(source), original);
  }
  void classicTableToTextWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = temporary.path() + "/UI table to text";
    const auto source = prefix + " source 中文.odt";
    const auto baseline = prefix + " baseline.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy converted(session.get(),
                         &lm::DocumentSession::tableToTextFinished);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == uno)
          return true;
      return false;
    };
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("table-to-text-ui-failure");
      if (auto *menu =
              window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("tableToTextDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->tableInsertionAvailable(),
                             20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    // The key event and LOK's A11y paragraph callback are asynchronous.  Do
    // not open the typed dialog against the previous cursor snapshot: wait
    // for the exact controlled fixture paragraph and collapsed end caret.
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QString::fromUtf8("Beta 字体测试。"), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->cursorPosition(),
                              session->surroundingText().size(), 10000);
    pressRenderedButton(findItem("tool-writer.insertTable"));
    auto *insertDialog =
        window->findChild<QObject *>("tableInsertionDialog");
    QVERIFY(insertDialog);
    QTRY_VERIFY(insertDialog->property("visible").toBool());
    auto from = results.size();
    pressRenderedButton(findItem("tableInsertionAccept"));
    QTRY_VERIFY(receipt(".uno:InsertTable", from));
    QTRY_VERIFY(document->hasActiveFocus());
    for (const auto &value : {QStringLiteral("A1 中文"),
                              QStringLiteral("B1 value"),
                              QStringLiteral("A2 value"),
                              QStringLiteral("B2 结束")}) {
      QGuiApplication::clipboard()->setText(value);
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE(session->surroundingText(), value);
      if (value != QStringLiteral("B2 结束"))
        QTest::keyClick(window, Qt::Key_Tab);
    }
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));

    auto *action = commands->get("writer.tableToText");
    QVERIFY(action && action->uno == ".uno:ConvertTableToText" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableToTextAvailable() &&
                                 action->enabled,
                             10000);
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate =
            list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name)
          entry = candidate;
      }
      return entry;
    };
    const auto openConvertMenu = [&](QQuickItem *&entry) {
      entry = nullptr;
      if (auto *top = findItem("classic-menu-6"); top && top->isVisible())
        pressRenderedButton(top);
      else {
        pressRenderedButton(findItem("classicCollapsedMenu"));
        QQuickItem *table = nullptr;
        QTRY_VERIFY((table = findItem("classic-menu-entry-.uno:TableMenu")) &&
                    table->isVisible());
        pressRenderedButton(table);
      }
      auto *submenu =
          findCurrentEntry("classic-menu-entry-.uno:TableConvertMenu");
      QVERIFY(submenu && submenu->isVisible() && submenu->isEnabled());
      auto *list = findItem("classicMenuEntries");
      QVERIFY(list);
      list->forceActiveFocus();
      QTest::keyClick(window, Qt::Key_Return);
      list = findItem("classicMenuEntries");
      QVERIFY(list);
      QTRY_COMPARE_WITH_TIMEOUT(list->property("count").toInt(), 2, 1000);
      list->setProperty("currentIndex", 0);
      QPointer<QQuickItem> textToTableEntry;
      QTRY_VERIFY_WITH_TIMEOUT(
          (textToTableEntry =
               list->property("currentItem").value<QQuickItem *>()) &&
              textToTableEntry->objectName() ==
                  "classic-menu-entry-writer.textToTable",
          1000);
      // Text to Table is a real typed command now, but remains correctly
      // disabled while the current native context is already a table cell.
      QVERIFY(textToTableEntry->isVisible() &&
              !textToTableEntry->isEnabled());
      list->setProperty("currentIndex", 1);
      QPointer<QQuickItem> typedEntry;
      QTRY_VERIFY_WITH_TIMEOUT(
          (typedEntry =
               list->property("currentItem").value<QQuickItem *>()) &&
              typedEntry->objectName() ==
                  "classic-menu-entry-writer.tableToText",
          1000);
      QVERIFY(typedEntry->isVisible());
      entry = typedEntry.data();
    };

    QQuickItem *entry = nullptr;
    openConvertMenu(entry);
    QVERIFY(entry);
    auto *chrome = findItem("classicChrome");
    auto *dialog = window->findChild<QObject *>("tableToTextDialog");
    QVERIFY(chrome && dialog);
    // Classic popup actions run after the menu closes.  The action must keep
    // the epoch in which the user chose it instead of opening a dialog for a
    // replacement document that happened to load before Qt.callLater().
    const auto staleTriggerCount = triggered.size();
    const auto staleEpoch = session->documentEpoch();
    QVariantMap staleItem{{"registryId", action->id}, {"uno", action->uno}};
    QVERIFY(QMetaObject::invokeMethod(
        chrome, "activate", Q_ARG(QVariant, QVariant(staleItem))));
    session->open(QUrl::fromLocalFile(baseline), true);
    QVERIFY(session->documentEpoch() != staleEpoch);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), staleTriggerCount);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY_WITH_TIMEOUT(session->tableToTextAvailable() &&
                                 action->enabled,
                             10000);

    openConvertMenu(entry);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Table to Text..."));
    capture("classic-table-to-text-menu");
    auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QCOMPARE(triggered.size(), triggerCount + 1);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.tableToText"));
    auto *tabs = findItem("tableToTextTabs");
    auto *accept = findItem("tableToTextAccept");
    auto *cancel = findItem("tableToTextCancel");
    QVERIFY(tabs && accept && cancel && tabs->isEnabled() &&
            tabs->property("checked").toBool() && accept->isEnabled());
    QTRY_VERIFY(tabs->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(tabs);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Tabs"));
    QVERIFY(accessible->text(QAccessible::Description).contains("one tab"));
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Convert table to text"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("表格转换为文本"));
    QTRY_COMPARE(tabs->property("text").toString(),
                 QString::fromUtf8("制表符"));
    QTRY_COMPARE(accept->property("text").toString(),
                 QString::fromUtf8("转换"));
    QCOMPARE(QAccessible::queryAccessibleInterface(accept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("表格转换为文本"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString("Convert Table to Text"));
    capture("classic-table-to-text-dialog-cancel");
    pressRenderedButton(cancel);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // A dialog owns the exact table context in which it was opened. A native
    // cursor move invalidates it without dispatching the conversion.
    openConvertMenu(entry);
    QVERIFY(entry);
    pressRenderedButton(entry);
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto generation = session->tableContextGeneration();
    // Drive a genuine navigation key into the native document.  Raw GoLeft
    // is intentionally an unclassified generic command and would reserve an
    // edit intent, obscuring the read-only context-invalidation assertion.
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1026); // com.sun.star.awt.Key.LEFT
    session->key(LOK_KEYEVENT_KEYUP, 0, 1026);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableContextGeneration() != generation,
                             10000);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY(converted.isEmpty() && !session->dirty());

    // Keyboard traversal reaches the same official entry and application
    // dialog. Only the runtime-proven Tab separator is exposed in v1.
    // The Left key above intentionally moved from the first cell to the
    // preceding paragraph, so re-enter the table through verified navigation
    // before expecting the table-only action to become available again.
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY_WITH_TIMEOUT(action->enabled, 10000);
    openConvertMenu(entry);
    QVERIFY(entry);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(tabs->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    capture("classic-table-to-text-dialog");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), 1, 15000);
    QVERIFY2(converted.last()[3].toBool(),
             qPrintable(converted.last()[4].toString()));
    QCOMPARE(converted.last()[2].toString(), QString("\t"));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!session->tableToTextPending());
    QTRY_VERIFY(!action->enabled);
    capture("classic-table-to-text-applied");

    const auto readonly = prefix + " readonly.odt";
    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY(receipt(".uno:JumpToNextTable", from));
    QTRY_VERIFY(!session->tableToTextAvailable() && !action->enabled);
    openConvertMenu(entry);
    QVERIFY(entry);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-table-to-text-readonly");
    QCOMPARE(bytes(source), original);
  }
  void classicWordCountWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    const auto source = temporary.path() + "/UI word count source.odt";
    const auto baseline = temporary.path() + "/UI word count baseline.odt";
    const auto readonly = temporary.path() + "/UI word count readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved),
        finished(session.get(), &lm::DocumentSession::wordCountFinished),
        triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("word-count-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("wordCountDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, i), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem("classic-menu-8"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.wordCount"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QGuiApplication::clipboard()->setText(QStringLiteral("Zulu Alpha Mike"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    const auto baselineBytes = bytes(baseline);
    QVERIFY(!baselineBytes.isEmpty());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    auto *action = commands->get("writer.wordCount");
    QVERIFY(action && action->enabled &&
            action->uno == ".uno:WordCountDialog" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Word Count..."));
    capture("classic-word-count-menu");
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), triggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.wordCount"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    auto *dialog = window->findChild<QObject *>("wordCountDialog");
    auto *close = findItem("wordCountClose");
    QVERIFY(dialog && close);
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto data = dialog->property("data").toMap();
    QCOMPARE(data.value("title").toString(), QString("Word Count"));
    QCOMPARE(data.value("documentWords").toString(), QString("3"));
    QCOMPARE(data.value("selectionWords").toString(), QString("0"));
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QTRY_VERIFY(close->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Close"));
    capture("classic-word-count-document");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QSignalSpy selectionBarrier(session.get(),
                                &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selectionBarrier.isEmpty(), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *menuList = findItem("classicMenuEntries");
    QVERIFY(menuList);
    menuList->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.wordCount"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto selected = dialog->property("data").toMap();
    QCOMPARE(selected.value("selectionWords").toString(), QString("3"));
    QCOMPARE(selected.value("documentWords").toString(), QString("3"));
    QVERIFY(!session->dirty());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    capture("classic-word-count-selection");
    QMetaObject::invokeMethod(dialog, "close");

    QVERIFY(QFile::copy(baseline, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->wordCountAvailable(), 10000);
    QVERIFY(commands->get("writer.wordCount")->enabled);
    QVERIFY(commands->trigger("writer.wordCount"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QCOMPARE(bytes(baseline), baselineBytes);
    QCOMPARE(bytes(readonly), baselineBytes);
    capture("classic-word-count-readonly");
  }
  void classicDocumentPropertiesWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source =
        temporary.path() + "/UI document properties source.odt";
    const auto readonly =
        temporary.path() + "/UI document properties readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    QSignalSpy prepared(
        session.get(), &lm::DocumentSession::documentPropertiesPrepared),
        updated(session.get(),
                &lm::DocumentSession::documentPropertiesUpdated),
        triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("document-properties-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("documentPropertiesDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, i), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem("classic-menu-0"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-file.documentProperties"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("file.documentProperties");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:SetDocumentProperties" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Properties..."));
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), triggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(),
             QString("file.documentProperties"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog =
        window->findChild<QObject *>("documentPropertiesDialog");
    auto *keywords = findItem("documentPropertiesKeywords");
    auto *comments = findItem("documentPropertiesComments");
    auto *save = findItem("documentPropertiesSave");
    auto *close = findItem("documentPropertiesClose");
    QVERIFY(dialog && keywords && comments && save && close);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(keywords->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(keywords);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Document keywords"));
    keywords->setProperty("text", QStringLiteral("ui, metadata, 文档"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(comments->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(comments);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Document description"));
    comments->setProperty("text",
                          QStringLiteral("Qt Classic metadata UI\n中文说明"));
    QVERIFY(save->isEnabled());
    capture("classic-document-properties-dialog");
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("文档属性"));
    accessible = QAccessible::queryAccessibleInterface(keywords);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("文档关键字"));
    QCOMPARE(keywords->property("text").toString(),
             QString::fromUtf8("ui, metadata, 文档"));
    QCOMPARE(comments->property("text").toString(),
             QString::fromUtf8("Qt Classic metadata UI\n中文说明"));
    capture("classic-document-properties-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString("Document Properties"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 10000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    QVERIFY(QFile::copy(source, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->documentPropertiesAvailable(), 10000);
    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(close->hasActiveFocus());
    QVERIFY(!keywords->isEnabled() && !comments->isEnabled() &&
            !save->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(keywords);
    QVERIFY(accessible && accessible->state().disabled);
    accessible = QAccessible::queryAccessibleInterface(close);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Close"));
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    capture("classic-document-properties-readonly");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
  }
  void classicParagraphIndentWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = temporary.path() + "/UI paragraph indents source.odt";
    const auto readonly =
        temporary.path() + "/UI paragraph indents readonly.odt";
    QVERIFY(QFile::copy(fixture, source));
    QVERIFY(QFile::copy(fixture, readonly));
    QVERIFY(QFile::setPermissions(
        readonly, QFileDevice::ReadOwner | QFileDevice::ReadGroup |
                      QFileDevice::ReadOther));
    QSignalSpy prepared(
        session.get(), &lm::DocumentSession::paragraphIndentsPrepared),
        updated(session.get(), &lm::DocumentSession::paragraphIndentsUpdated),
        triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("paragraph-indents-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog =
              window->findChild<QObject *>("paragraphIndentDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                    Q_ARG(int, i), Q_ARG(int, 0));
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openEntry = [&]() -> QQuickItem * {
      pressRenderedButton(findItem("classic-menu-4"));
      auto *entry = findCurrentEntry(
          QStringLiteral("classic-menu-entry-writer.paragraphDialog"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
    auto *document = findItem("documentView");
    auto *action = commands->get("writer.paragraphDialog");
    QVERIFY(document && action && action->enabled &&
            action->uno == ".uno:ParagraphDialog" &&
            action->arguments.isEmpty() && !action->checkable &&
            !action->requiresValue);
    document->forceActiveFocus();

    auto *entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paragraph..."));
    const auto mouseTriggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), mouseTriggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(),
             QString("writer.paragraphDialog"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 15000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("paragraphIndentDialog");
    auto *before = findItem("paragraphIndentBeforeText");
    auto *after = findItem("paragraphIndentAfterText");
    auto *first = findItem("paragraphIndentFirstLine");
    auto *apply = findItem("paragraphIndentApply");
    auto *cancel = findItem("paragraphIndentCancel");
    QVERIFY(dialog && before && after && first && apply && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(before->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(before);
    QVERIFY(accessible && accessible->state().focused &&
            !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Before text indent"));
    QVERIFY(accessible->text(QAccessible::Description).contains(
        "left page margin"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(after->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab, Qt::ShiftModifier);
    QTRY_VERIFY(before->hasActiveFocus());
    capture("classic-paragraph-indents-dialog");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QCOMPARE(updated.size(), 0);

    entry = openEntry();
    QVERIFY(entry && entry->isEnabled());
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    const auto keyboardTriggerCount = triggered.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), keyboardTriggerCount + 1,
                              10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 15000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(before->hasActiveFocus());
    const int current = before->property("value").toInt();
    const int minimum = before->property("from").toInt();
    const int maximum = before->property("to").toInt();
    const int target = current + 50 <= maximum ? current + 50
                                               : current - 50;
    QVERIFY(target >= minimum && target <= maximum && target != current);
    before->setProperty("value", target);
    QVERIFY(apply->isEnabled());
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("段落"));
    accessible = QAccessible::queryAccessibleInterface(before);
    QVERIFY(accessible);
    QTRY_COMPARE(accessible->text(QAccessible::Name),
                 QString::fromUtf8("文本之前缩进"));
    capture("classic-paragraph-indents-zh");
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(), QString("Paragraph"));
    QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 15000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    entry = openEntry();
    QVERIFY(entry && !entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Paragraph..."));
    QCOMPARE(prepared.size(), 2);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    capture("classic-paragraph-indents-readonly");
  }
  void classicSortWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("blank validation.odt");
    const auto source = temporary.path() + "/UI sort source.odt";
    const auto baseline = temporary.path() + "/UI sort baseline.odt";
    const auto tableBaseline = temporary.path() + "/UI sort table.odt";
    const auto readonly = temporary.path() + "/UI sort readonly.odt";
    const QString selectedText = QStringLiteral("Zulu\nAlpha\nMike");
    QVERIFY(QFile::copy(fixture, source));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto original = bytes(source);
    QVERIFY(!original.isEmpty());
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult),
        saved(session.get(), &lm::DocumentSession::saved),
        prepared(session.get(), &lm::DocumentSession::sortSelectionPrepared),
        sorted(session.get(), &lm::DocumentSession::sortSelectionFinished),
        triggered(commands.get(), &lm::CommandRegistry::triggered);
    auto cleanup = qScopeGuard([&] {
      if (QTest::currentTestFailed())
        capture("sort-ui-failure");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *dialog = window->findChild<QObject *>("sortDialog"))
        QMetaObject::invokeMethod(dialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto receipt = [&](const QString &name, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object().value("commandName").toString() == name)
          return true;
      return false;
    };
    const auto findCurrentEntry = [&](const QString &name) {
      auto *list = findItem("classicMenuEntries");
      QQuickItem *entry = nullptr;
      if (!list)
        return entry;
      for (int i = 0; i < list->property("count").toInt() && !entry; ++i) {
        list->setProperty("currentIndex", i);
        QCoreApplication::processEvents();
        auto *candidate = list->property("currentItem").value<QQuickItem *>();
        if (candidate && candidate->objectName() == name) {
          if (!QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                         Q_ARG(int, i), Q_ARG(int, 0)))
            return static_cast<QQuickItem *>(nullptr);
          QCoreApplication::processEvents();
          entry = list->property("currentItem").value<QQuickItem *>();
        }
      }
      return entry;
    };
    const auto openSortEntry = [&](bool table) -> QQuickItem * {
      pressRenderedButton(findItem(table ? "classic-menu-6" : "classic-menu-8"));
      auto *entry = findCurrentEntry(
          table ? QStringLiteral("classic-menu-entry-writer.tableSort")
                : QStringLiteral("classic-menu-entry-writer.sortSelection"));
      return entry && entry->isVisible() ? entry : nullptr;
    };

    session->open(QUrl::fromLocalFile(source));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QGuiApplication::clipboard()->setText(selectedText);
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->textSortAvailable(), 10000);

    auto *textAction = commands->get("writer.sortSelection");
    QVERIFY(textAction && textAction->enabled &&
            textAction->uno == ".uno:SortDialog" &&
            textAction->arguments.isEmpty() && !textAction->checkable &&
            !textAction->requiresValue);
    auto *entry = openSortEntry(false);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled &&
            !accessible->state().checkable);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Sort..."));
    capture("classic-sort-menu-text");
    const auto triggerCount = triggered.size();
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(triggered.size(), triggerCount + 1, 10000);
    QCOMPARE(triggered.last()[0].toString(), QString("writer.sortSelection"));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));

    auto *dialog = window->findChild<QObject *>("sortDialog");
    auto *ascending = findItem("sortAscending");
    auto *descending = findItem("sortDescending");
    auto *accept = findItem("sortAccept");
    auto *cancel = findItem("sortCancel");
    QVERIFY(dialog && ascending && descending && accept && cancel);
    QTRY_VERIFY(dialog->property("visible").toBool());
    QVERIFY(window->property("tableConversionOpen").toBool());
    QVERIFY(ascending->property("checked").toBool() &&
            !descending->property("checked").toBool() &&
            accept->isEnabled());
    QTRY_VERIFY(ascending->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(ascending);
    QVERIFY(accessible && accessible->state().focused &&
            accessible->state().checked);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Ascending sort order"));
    accessible = QAccessible::queryAccessibleInterface(accept);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Sort selected paragraphs"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(dialog->property("title").toString(),
                 QString::fromUtf8("排序"));
    QTRY_COMPARE(ascending->property("text").toString(),
                 QString::fromUtf8("升序"));
    QTRY_COMPARE(descending->property("text").toString(),
                 QString::fromUtf8("降序"));
    QCOMPARE(QAccessible::queryAccessibleInterface(accept)
                 ->text(QAccessible::Name),
             QString::fromUtf8("排序所选段落"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(dialog->property("title").toString(), QString("Sort"));
    capture("classic-sort-dialog-cancel-text");
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(sorted.isEmpty() && !session->dirty());

    // A prepared ticket belongs to one live native selection. Changing it
    // closes the rendered dialog and does not dispatch a Sort mutation.
    entry = openSortEntry(false);
    QVERIFY(entry);
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 2, 10000);
    QVERIFY(prepared.last()[4].toBool());
    QTRY_VERIFY(dialog->property("visible").toBool());
    const auto staleGeneration = session->textContextGeneration();
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1027);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->textContextGeneration() != staleGeneration, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 3, 10000);
    QVERIFY(!prepared.last()[4].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(sorted.isEmpty() && !session->dirty());

    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->textSortAvailable(), 10000);
    entry = openSortEntry(false);
    QVERIFY(entry);
    pressRenderedButton(entry);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 4, 10000);
    QVERIFY(prepared.last()[4].toBool());
    QTRY_VERIFY(dialog->property("visible").toBool());
    pressRenderedButton(descending);
    QVERIFY(descending->property("checked").toBool());
    capture("classic-sort-dialog-text");
    pressRenderedButton(accept);
    QTRY_COMPARE_WITH_TIMEOUT(sorted.size(), 1, 20000);
    QVERIFY2(sorted.last()[5].toBool(),
             qPrintable(sorted.last()[6].toString()));
    QVERIFY(sorted.last()[4].toBool());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    capture("classic-sort-applied-text");

    // Reuse the clean source to establish a real table and verify the original
    // Table > Sort entry plus keyboard activation/focus/Accessible boundary.
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->textToTableAvailable(), 10000);
    QSignalSpy conversionPrepared(
        session.get(), &lm::DocumentSession::textToTablePrepared);
    QSignalSpy converted(session.get(),
                         &lm::DocumentSession::textToTableFinished);
    const auto conversionEpoch = session->documentEpoch();
    const auto conversionGeneration = session->textContextGeneration();
    QVERIFY(session->prepareTextToTable(conversionEpoch,
                                        conversionGeneration));
    QTRY_COMPARE_WITH_TIMEOUT(conversionPrepared.size(), 1, 10000);
    QVERIFY(conversionPrepared.last()[3].toBool());
    QVERIFY(session->convertTextToTable(
        conversionEpoch, conversionGeneration,
        conversionPrepared.last()[2].toULongLong()));
    QTRY_COMPARE_WITH_TIMEOUT(converted.size(), 1, 15000);
    QVERIFY2(converted.last()[3].toBool(),
             qPrintable(converted.last()[4].toString()));
    session->save(QUrl::fromLocalFile(tableBaseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(tableBaseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && !session->dirty(), 20000);
    document->forceActiveFocus();
    // ready() precedes the native accessibility/table-context callbacks.  The
    // SelectTable receipt is meaningful only after that real context gate is
    // available; do not race the command against document-open settling.
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSelectionAvailable(), 10000);
    const auto commandFrom = results.size();
    session->command(".uno:SelectTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:SelectTable", commandFrom), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSortAvailable(), 10000);
    auto *tableAction = commands->get("writer.tableSort");
    QVERIFY(tableAction && tableAction->enabled &&
            tableAction->uno == ".uno:TableSort");
    entry = openSortEntry(true);
    QVERIFY(entry);
    QVERIFY(entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Sort..."));
    capture("classic-sort-menu-table");
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 5, 10000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QCOMPARE(prepared.last()[3].toString(), QString("table"));
    QTRY_VERIFY(dialog->property("visible").toBool());
    QTRY_VERIFY(ascending->hasActiveFocus());
    accessible = QAccessible::queryAccessibleInterface(accept);
    QCOMPARE(accessible->text(QAccessible::Name),
             QString("Sort selected table rows"));
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(descending->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(accept->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Tab);
    QTRY_VERIFY(cancel->hasActiveFocus());
    capture("classic-sort-dialog-cancel-table");
    QTest::keyClick(window, Qt::Key_Space);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    QProcess readonlyCopy;
    readonlyCopy.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
         "--readonly-copy", baseline, readonly});
    QVERIFY(readonlyCopy.waitForFinished(10000));
    QVERIFY2(readonlyCopy.exitCode() == 0,
             readonlyCopy.readAllStandardError().constData());
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(!textAction->enabled && !session->textSortAvailable());
    entry = openSortEntry(false);
    QVERIFY(entry);
    QVERIFY(!entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && accessible->state().disabled);
    list = findItem("classicMenuEntries");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QVERIFY(!dialog->property("visible").toBool() && !session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    capture("classic-sort-readonly");
    QCOMPARE(bytes(source), original);
  }
  void classicRecentDocumentsWorkflow() {
    QVERIFY(recentDocuments->clear());
    const QFileInfo fixture(qEnvironmentVariable("LM_TEST_DOCUMENT"));
    QVERIFY(fixture.isFile());
    const auto first = temporary.path() + "/Recent First 中文.odt";
    const auto second = temporary.path() + "/Recent Second.odt";
    QVERIFY(QFile::copy(fixture.absoluteFilePath(), first));
    QVERIFY(QFile::copy(fixture.absoluteFilePath(), second));

    session->open(QUrl::fromLocalFile(first), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(recentDocuments->count(), 1);
    session->open(QUrl::fromLocalFile(second), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE(recentDocuments->count(), 2);
    QCOMPARE(recentDocuments->entries().first().toMap().value("displayName").toString(),
             QString("Recent Second.odt"));

    QQuickItem *list = nullptr;
    const auto openRecentMenu = [&] {
      list = nullptr;
      pressRenderedButton(findItem("classic-menu-0"));
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      QTRY_VERIFY(popup && popup->property("visible").toBool());
      QVERIFY2(popup->property("height").toReal() > 400.0,
               "The parent File menu must retain the generic scrollable height");
      QQuickItem *parent = nullptr;
      QTRY_VERIFY((parent = findItem(
                       "classic-menu-entry-.uno:RecentFileList")) &&
                  parent->isVisible() && parent->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(parent);
      QVERIFY(accessible && !accessible->state().disabled);
      pressRenderedButton(parent);
      list = findItem("classicMenuEntries");
      QTRY_VERIFY(list && list->isVisible());
    };
    const auto closeRecentMenu = [&] {
      auto *popup = window->findChild<QObject *>("classicReferenceMenu");
      auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
      QVERIFY(popup && cascade);
      if (cascade->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!cascade->property("visible").toBool() &&
                    popup->property("visible").toBool());
      }
      if (popup->property("visible").toBool()) {
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!popup->property("visible").toBool());
      }
    };
    const auto menuIndex = [&] (const QString &menuId) {
      const auto items = scriptVariant(
          findItem("classicChrome")->property("currentItems")).toList();
      for (int index = 0; index < items.size(); ++index)
        if (items[index].toMap().value("menuId").toString() == menuId)
          return index;
      return -1;
    };

    openRecentMenu();
    auto *recentPopup =
        window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(recentPopup);
    QVERIFY2(recentPopup->property("height").toReal() < 240.0,
             "Recent Documents must size to its entries, not the generic menu height");
    auto *secondEntry = findItem("classic-menu-entry-recent-document-0");
    auto *firstEntry = findItem("classic-menu-entry-recent-document-1");
    QVERIFY(secondEntry && firstEntry);
    QCOMPARE(QAccessible::queryAccessibleInterface(secondEntry)
                 ->text(QAccessible::Name),
             QString("1. Recent Second.odt"));
    capture("classic-recent-documents-menu");
    closeRecentMenu();

    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_X);
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty(), 10000);
    openRecentMenu();
    firstEntry = findItem("classic-menu-entry-recent-document-1");
    QVERIFY(firstEntry && firstEntry->isEnabled());
    pressRenderedButton(firstEntry);
    auto *protection = window->findChild<QObject *>("unsavedDocumentDialog");
    QTRY_VERIFY(protection && protection->property("visible").toBool());
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(second));
    QVERIFY(session->dirty());
    capture("classic-recent-documents-dirty-protection");
    pressRenderedButton(findItem("protectionCancel"));
    QTRY_VERIFY(!protection->property("visible").toBool());
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(second));
    QVERIFY(session->dirty());
    openRecentMenu();
    const int firstIndex = menuIndex("recent-document-1");
    QVERIFY(firstIndex >= 0);
    list->setProperty("currentIndex", firstIndex);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(protection->property("visible").toBool());
    QCOMPARE(session->documentUrl(), QUrl::fromLocalFile(second));
    QVERIFY(session->dirty());
    pressRenderedButton(findItem("protectionDiscard"));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() &&
                                 session->documentUrl() == QUrl::fromLocalFile(first),
                             20000);
    QTRY_COMPARE(recentDocuments->entries().first().toMap()
                     .value("displayName").toString(),
                 QString("Recent First 中文.odt"));
    QVERIFY(!session->dirty());

    QVERIFY(QFile::remove(second));
    recentDocuments->refreshAvailability();
    openRecentMenu();
    auto *missing = findItem("classic-menu-entry-recent-document-1");
    QVERIFY(missing && !missing->isEnabled());
    auto *missingAccessible = QAccessible::queryAccessibleInterface(missing);
    QVERIFY(missingAccessible && missingAccessible->state().disabled);
    QCOMPARE(missingAccessible->text(QAccessible::Name),
             QString("2. Recent Second.odt"));
    closeRecentMenu();

    const auto readonly = fixture.dir().filePath(
        QStringLiteral("readonly language selection.odt"));
    QVERIFY(QFileInfo::exists(readonly));
    QVERIFY(recentDocuments->recordDocument(QUrl::fromLocalFile(readonly), true));
    openRecentMenu();
    auto *readonlyEntry = findItem("classic-menu-entry-recent-document-0");
    QVERIFY(readonlyEntry && readonlyEntry->isEnabled());
    pressRenderedButton(readonlyEntry);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly() &&
                                 session->documentUrl() == QUrl::fromLocalFile(readonly),
                             20000);
    QVERIFY(!session->dirty());

    openRecentMenu();
    const int clearIndex = menuIndex("recent-document-clear");
    QVERIFY(clearIndex >= 0);
    list->setProperty("currentIndex", clearIndex);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE(recentDocuments->count(), 0);
    openRecentMenu();
    auto *empty = findItem("classic-menu-entry-recent-document-empty");
    QVERIFY(empty && !empty->isEnabled());
    auto *emptyAccessible = QAccessible::queryAccessibleInterface(empty);
    QVERIFY(emptyAccessible && emptyAccessible->state().disabled);
    QCOMPARE(emptyAccessible->text(QAccessible::Name), QString("No Documents"));
    QVERIFY2(window->findChild<QObject *>("classicCascadeMenu")
                     ->property("height").toReal() < 150.0,
             "The empty Recent Documents submenu must remain content-sized");
    closeRecentMenu();
  }
  void cleanupTestCase() {
    if (!window) {
      theme.reset();
      engine.reset();
      uiLanguage.reset();
      recentDocuments.reset();
      search.reset();
      commands.reset();
      session.reset();
      return;
    }
    QFile report(evidence + "/report.json");
    QVERIFY(report.open(QIODevice::WriteOnly));
    report.write(
        QJsonDocument(
            QJsonObject{{"captures", captures},
                        {"images", captureMetadata},
                        {"sourceCommit", QStringLiteral(LM_SOURCE_COMMIT)},
                        {"dpr", window->devicePixelRatio()},
                        {"qmlWarnings", QJsonArray::fromStringList(warnings)},
                        {"scope",
                         "Design fixtures and real semantic shell; live LOK "
                         "is covered by architecture-runtime"}})
            .toJson());
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    window->hide();
    theme.reset();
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
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("DesignLabTests");
  DesignLabTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "DesignLabTests.moc"
