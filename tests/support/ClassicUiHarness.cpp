#include "tests/support/ClassicUiHarness.h"

#include "document/ModernDocumentView.h"
#include "engine/RuntimeConfig.h"
#include "tests/support/FixturePaths.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QJSValue>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMetaEnum>
#include <QMetaObject>
#include <QPoint>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlIncubator>
#include <QQuickStyle>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <QWheelEvent>
#include <QWindow>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <functional>

namespace lm::test {

namespace {

bool waitUntil(int timeoutMs, const std::function<bool()> &predicate) {
  QElapsedTimer timer;
  timer.start();
  if (predicate())
    return true;
  while (timer.elapsed() < timeoutMs) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
    if (predicate())
      return true;
    QTest::qWait(10);
    if (predicate())
      return true;
  }
  return predicate();
}

QString defaultQmlDir() {
#ifdef LM_QML_DIR
  return QStringLiteral(LM_QML_DIR);
#else
  return {};
#endif
}

} // namespace

ClassicUiHarness::ClassicUiHarness(QObject *parent) : QObject(parent) {}

ClassicUiHarness::~ClassicUiHarness() { resetMembers(); }

bool ClassicUiHarness::init(const QString &qmlDir,
                            const QString &evidenceEnvVar,
                            const QString &fallbackEvidenceDir,
                            QString *errorOut) {
  if (!m_temporary.isValid()) {
    if (errorOut)
      *errorOut = QStringLiteral("ClassicUiHarness QTemporaryDir is invalid");
    return false;
  }
  const QString resolvedQmlDir = qmlDir.isEmpty() ? defaultQmlDir() : qmlDir;
  if (resolvedQmlDir.isEmpty()) {
    if (errorOut)
      *errorOut = QStringLiteral("LM_QML_DIR is not configured");
    return false;
  }
  if (QCoreApplication::applicationVersion().isEmpty())
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1"));

  const QString fallbackRoot =
      fallbackEvidenceDir.isEmpty()
          ? QDir(m_temporary.path()).filePath(QStringLiteral("evidence"))
          : fallbackEvidenceDir;
  m_evidence = resolveSuiteEvidenceDir(evidenceEnvVar, QStringLiteral("design"),
                                       fallbackRoot, errorOut);
  if (m_evidence.isEmpty())
    return false;

  auto runtime = lm::RuntimeConfig::discover();
  runtime.profile = QDir(m_temporary.path()).filePath(QStringLiteral("profile"));
  m_session = std::make_unique<lm::DocumentSession>(runtime);
  m_commands = std::make_unique<lm::CommandRegistry>(m_session.get());
  m_search = std::make_unique<lm::CommandSearchModel>(m_commands.get());
  m_recentDocuments = std::make_unique<lm::RecentDocuments>(
      QDir(m_temporary.path()).filePath(QStringLiteral("recent-documents.json")));
  connect(m_session.get(), &lm::DocumentSession::changed,
          m_recentDocuments.get(), [this] {
            if (m_session && m_session->ready() &&
                m_session->documentUrl().isLocalFile()) {
              m_recentDocuments->recordDocument(m_session->documentUrl(),
                                                m_session->readOnly());
            }
          });

  qmlRegisterType<lm::ModernDocumentView>("Lm.Native", 1, 0,
                                          "ModernDocumentView");
  qmlRegisterUncreatableType<lm::DocumentSession>(
      "Lm.Native", 1, 0, "DocumentSession", QStringLiteral("Owned by C++"));
  qmlRegisterUncreatableType<lm::CommandRegistry>(
      "Lm.Native", 1, 0, "CommandRegistry", QStringLiteral("Owned by C++"));
  qmlRegisterUncreatableType<lm::Command>(
      "Lm.Native", 1, 0, "Command", QStringLiteral("Owned by registry"));

  m_engine = std::make_unique<QQmlApplicationEngine>();
  m_uiLanguage = std::make_unique<lm::UiLanguageController>(m_engine.get());
  connect(m_engine.get(), &QQmlEngine::warnings, this,
          [this](const QList<QQmlError> &errors) {
            for (const auto &err : errors)
              m_warnings.append(err.toString());
          });

  auto *context = m_engine->rootContext();
  context->setContextProperty(QStringLiteral("uiLanguage"), m_uiLanguage.get());
  context->setContextProperty(QStringLiteral("documentSession"), m_session.get());
  context->setContextProperty(QStringLiteral("commandRegistry"), m_commands.get());
  context->setContextProperty(QStringLiteral("commandSearchModel"), m_search.get());
  context->setContextProperty(QStringLiteral("tableModel"), &m_table);
  context->setContextProperty(QStringLiteral("stylesModel"), &m_styles);
  context->setContextProperty(QStringLiteral("propertiesModel"), &m_properties);
  context->setContextProperty(QStringLiteral("navigatorModel"), &m_navigator);
  context->setContextProperty(QStringLiteral("recentDocumentsModel"),
                              m_recentDocuments.get());

  m_engine->load(QUrl::fromLocalFile(
      QDir(resolvedQmlDir).filePath(QStringLiteral("Main.qml"))));
  if (m_engine->rootObjects().isEmpty()) {
    if (errorOut) {
      *errorOut = m_warnings.isEmpty()
                      ? QStringLiteral("Failed to load Main.qml")
                      : m_warnings.join(QLatin1Char('\n'));
    }
    return false;
  }
  m_window = qobject_cast<QQuickWindow *>(m_engine->rootObjects().first());
  if (!m_window) {
    if (errorOut)
      *errorOut = QStringLiteral("Main.qml root object is not a QQuickWindow");
    return false;
  }
  m_window->setProperty("developmentToolsVisible", true);
  if (!waitUntil(5000, [this] { return m_window && m_window->isVisible(); })) {
    if (errorOut)
      *errorOut = QStringLiteral("Timed out waiting for Main.qml window visibility");
    return false;
  }
  m_window->requestActivate();

  QQmlComponent harness(m_engine.get());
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
          QDir(resolvedQmlDir).filePath(QStringLiteral("DesignThemeHarness.qml"))));
  m_theme.reset(harness.create());
  if (!m_theme) {
    if (errorOut)
      *errorOut = harness.errorString();
    return false;
  }
  return true;
}

bool ClassicUiHarness::resetBetweenSlots(QString *errorOut) {
  if (!m_window || !m_session || !m_uiLanguage || !m_theme) {
    if (errorOut)
      *errorOut = QStringLiteral("ClassicUiHarness::resetBetweenSlots() called before init()");
    return false;
  }

  // Close open QML popups, menus, drawers, and QtQuick.Dialogs safely via QPointer.
  QList<QPointer<QObject>> closeCandidates;
  QSet<QObject *> seenCandidates;
  QSet<QObject *> explicitDialogs;
  static const char *const kDynamicDialogProperties[] = {
      "saveAsDialog",         "saveCopyDialog",      "pdfExportDialog",
      "epubExportDialog",     "genericExportDialog", "imageInsertionDialog",
      "documentInsertionDialog",
  };
  for (const char *propName : kDynamicDialogProperties) {
    if (auto *dlg = m_window->property(propName).value<QObject *>()) {
      explicitDialogs.insert(dlg);
      if (dlg != m_window && !seenCandidates.contains(dlg)) {
        seenCandidates.insert(dlg);
        closeCandidates.append(QPointer<QObject>(dlg));
      }
    }
  }
  const auto childObjects = m_window->findChildren<QObject *>();
  closeCandidates.reserve(closeCandidates.size() + childObjects.size());
  for (QObject *child : childObjects) {
    if (child && child != m_window && !seenCandidates.contains(child)) {
      seenCandidates.insert(child);
      closeCandidates.append(QPointer<QObject>(child));
    }
  }
  for (const QPointer<QObject> &obj : closeCandidates) {
    if (!obj)
      continue;
    const QMetaObject *meta = obj->metaObject();
    if (!meta || meta->indexOfMethod("close()") < 0)
      continue;
    const QVariant opened = obj->property("opened");
    const bool isOpenedPopup = opened.isValid() && opened.toBool();
    const QVariant visible = obj->property("visible");
    const bool isVisibleDialog =
        visible.isValid() && visible.toBool() &&
        (explicitDialogs.contains(obj.data()) ||
         obj->inherits("QQuickAbstractDialog") ||
         QByteArray(meta->className()).contains("Dialog"));
    if (isOpenedPopup || isVisibleDialog)
      QMetaObject::invokeMethod(obj.data(), "close");
  }

  // Hide any transient top-level sub-windows left behind by a previous slot.
  QList<QPointer<QWindow>> topWindows;
  for (QWindow *top : QGuiApplication::topLevelWindows()) {
    if (top && top != m_window)
      topWindows.append(QPointer<QWindow>(top));
  }
  for (const QPointer<QWindow> &top : topWindows) {
    if (top && top->isVisible())
      top->hide();
  }

  // Close any open, dirty, errored, or URL-bound document session cleanly and
  // wait until DocumentSession leaves Closing.
  const bool needsClose =
      m_session->ready() || m_session->dirty() ||
      m_session->recoveryRequired() || !m_session->error().isEmpty() ||
      !m_session->documentUrl().isEmpty() ||
      m_session->lifecycle() == lm::DocumentSession::Closing;
  if (needsClose) {
    if (m_session->lifecycle() != lm::DocumentSession::Closing)
      m_session->close(true);
    if (!waitUntil(10000, [this] {
          return !m_session->ready() &&
                 m_session->lifecycle() != lm::DocumentSession::Closing;
        })) {
      if (errorOut) {
        *errorOut = QStringLiteral(
            "Timed out closing DocumentSession in resetBetweenSlots()");
      }
      return false;
    }
  }

  // Restore baseline window geometry (Main.qml default 1280x820) and all
  // mutable Main.qml shell properties.
  if (m_window->visibility() != QWindow::Windowed)
    m_window->setVisibility(QWindow::Windowed);
  m_window->resize(1280, 820);
  m_window->setProperty("designMode", false);
  m_window->setProperty("designScenario", 0);
  m_window->setProperty("scaleMode", false);
  m_window->setProperty("layoutMode", 0);
  m_window->setProperty("developmentToolsVisible", true);
  m_window->setProperty("inspectorOpen", false);
  m_window->setProperty("classicSidebarVisible", true);
  m_window->setProperty("classicSidebarDeckWidth", 260);
  m_window->setProperty("classicStatusBarVisible", true);
  m_window->setProperty("classicHorizontalRulerVisible", true);
  m_window->setProperty("classicVerticalRulerVisible", false);
  m_window->setProperty("classicHorizontalScrollbarVisible", true);
  m_window->setProperty("classicVerticalScrollbarVisible", true);
  m_window->setProperty("classicStyleSelection", QStringLiteral("auto"));
  m_window->setProperty("classicDesktopStyleHint", QStringLiteral("qt-generic"));
  m_window->setProperty("pendingDocumentFocusEpoch", -1.0);
  m_window->setProperty("pendingAction", QString());
  m_window->setProperty("pendingTarget", QUrl());
  m_window->setProperty("waitingForSave", false);
  m_window->setProperty("exportNoticeState", 0);
  m_window->setProperty("restoreNarrowSidebarDeck", false);
  m_window->setProperty("startCenterOpenTarget", QUrl());
  m_window->setProperty("protectionError", QString());
  m_window->setProperty("applicationError", QString());

  if (auto *chrome = findItem(QStringLiteral("classicChrome"))) {
    chrome->setProperty("standardToolbarVisible", true);
    chrome->setProperty("formattingToolbarVisible", true);
    chrome->setProperty("trackChangesToolbarVisible", false);
    chrome->setProperty("tableToolbarVisibility", 0);
  }
  for (const char *barName : {"classicStandardToolbar", "classicFormatToolbar",
                              "classicTrackChangesToolbar"}) {
    if (auto *bar = findItem(QString::fromLatin1(barName)))
      bar->setProperty("contentX", 0.0);
  }
  if (auto *docView = findItem(QStringLiteral("documentView"))) {
    docView->setProperty("zoom", 1.0);
    docView->setProperty("scrollY", 0.0);
  }
  for (auto *sidebar :
       m_window->findChildren<QQuickItem *>(QStringLiteral("classicSidebar"))) {
    sidebar->setProperty("deck", 0);
  }
  if (auto *findBar = findItem(QStringLiteral("classicFindBar"))) {
    findBar->setProperty("visible", false);
    findBar->setProperty("resultText", QString());
  }
  if (auto *design =
          m_window->findChild<QQuickItem *>(QStringLiteral("designLab"))) {
    design->setProperty("navigatorOpen", false);
    design->setProperty("inspectorOpen", false);
    design->setProperty("fixtureFont", QStringLiteral("Liberation Serif"));
  }
  for (const char *dialogName : {"literalReplaceDialog", "wordCountDialog"}) {
    if (auto *dialog =
            m_window->findChild<QObject *>(QString::fromLatin1(dialogName))) {
      dialog->setProperty("desktopPosition", QPoint(-1, -1));
    }
  }

  if (m_recentDocuments)
    m_recentDocuments->clear();
  if (m_search)
    m_search->setQuery(QString());
  if (auto *clipboard = QGuiApplication::clipboard())
    clipboard->clear();

  if (!configure(0, 0, false, false, QStringLiteral("en"), 0, errorOut))
    return false;

  m_window->requestActivate();
  waitUntil(1000, [this] {
    return m_window && m_window->width() == 1280 && m_window->height() == 820;
  });
  QCoreApplication::sendPostedEvents();
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);

  if (m_engine) {
    if (auto *incubation = m_engine->incubationController()) {
      if (!waitUntil(5000, [incubation] {
            incubation->incubateFor(20);
            return incubation->incubatingObjectCount() == 0;
          })) {
        if (errorOut) {
          *errorOut = QStringLiteral(
                          "Timed out draining QML incubation in "
                          "resetBetweenSlots(): %1")
                          .arg(incubation->incubatingObjectCount());
        }
        return false;
      }
    }
  }

  // Drain any deferred Qt.callLater focus handoffs (e.g. writerStartPanel)
  // and clear stale item focus so the next slot observes fresh focus
  // transitions rather than FocusScope re-activating a prior slot's control.
  QCoreApplication::sendPostedEvents();
  QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
  for (int depth = 0; depth < 8; ++depth) {
    auto *focused = m_window->activeFocusItem();
    if (!focused || focused == m_window->contentItem())
      break;
    focused->setFocus(false);
  }
  QCoreApplication::sendPostedEvents();
  QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
  return true;
}

bool ClassicUiHarness::configure(int skin, int density, bool dark,
                                 bool contrast, const QString &language,
                                 int mode, QString *errorOut) {
  if (!m_uiLanguage || !m_theme) {
    if (errorOut)
      *errorOut = QStringLiteral("ClassicUiHarness::configure() called before init()");
    return false;
  }
  const QString locale =
      language == QStringLiteral("zh") ? QStringLiteral("zh_CN")
                                       : QStringLiteral("en");
  if (!m_uiLanguage->setLocale(locale)) {
    if (errorOut)
      *errorOut = QStringLiteral("UiLanguageController::setLocale(%1) failed").arg(locale);
    return false;
  }
  const bool invoked = QMetaObject::invokeMethod(
      m_theme.get(), "configure", Q_ARG(QVariant, skin),
      Q_ARG(QVariant, density), Q_ARG(QVariant, dark),
      Q_ARG(QVariant, contrast), Q_ARG(QVariant, language),
      Q_ARG(QVariant, mode));
  if (!invoked) {
    if (errorOut)
      *errorOut = QStringLiteral("DesignThemeHarness::configure() invocation failed");
    return false;
  }
  if (m_window) {
    if (auto *design = m_window->findChild<QQuickItem *>(QStringLiteral("designLab")))
      design->setProperty("fixtureColor", m_theme->property("foreground"));
  }
  return true;
}

QQuickItem *ClassicUiHarness::findItem(const QString &name,
                                       QQuickItem *parent) const {
  if (!parent) {
    if (!m_window)
      return nullptr;
    parent = m_window->contentItem();
  }
  if (!parent)
    return nullptr;
  QQuickItem *first = nullptr;
  QQuickItem *attached = nullptr;
  QQuickItem *rendered = nullptr;
  const auto visit = [&](auto &&self, QQuickItem *item) -> void {
    if (item->objectName() == name) {
      if (!first)
        first = item;
      if (item->window() && !attached)
        attached = item;
      if (item->window() && item->isVisible() && !rendered)
        rendered = item;
    }
    for (auto *child : item->childItems())
      self(self, child);
  };
  visit(visit, parent);
  return rendered ? rendered : attached ? attached : first;
}

bool ClassicUiHarness::clickItem(const QString &name, QString *errorOut) const {
  if (!m_window) {
    if (errorOut)
      *errorOut = QStringLiteral("clickItem(%1) called before init()").arg(name);
    return false;
  }
  auto *item = findItem(name);
  if (!item) {
    if (errorOut)
      *errorOut = name;
    return false;
  }
  QTest::mouseClick(
      m_window, Qt::LeftButton, {},
      item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0))
          .toPoint());
  return true;
}

bool ClassicUiHarness::pressRenderedButton(QQuickItem *button,
                                           QString *errorOut) const {
  if (!button) {
    if (errorOut)
      *errorOut = QStringLiteral("Rendered button must exist before interaction");
    return false;
  }
  button->ensurePolished();
  auto *surface = button->window();
  if (!surface) {
    if (errorOut)
      *errorOut = QStringLiteral("Button has no attached QQuickWindow");
    return false;
  }
  if (surface->grabWindow().isNull()) {
    if (errorOut)
      *errorOut = QStringLiteral("Surface grabWindow() returned null image");
    return false;
  }
  if (button->window() != surface || button->width() <= 0 ||
      button->height() <= 0) {
    if (errorOut)
      *errorOut = QStringLiteral("Button lacks positive rendered geometry");
    return false;
  }
  QTest::mouseClick(
      surface, Qt::LeftButton, {},
      button->mapToScene(QPointF(button->width() / 2, button->height() / 2))
          .toPoint());
  return true;
}

bool ClassicUiHarness::revealToolbarRange(QQuickItem *first, QQuickItem *last,
                                          QQuickItem *bar,
                                          QString *errorOut) const {
  if (!first || !last || !bar) {
    if (errorOut)
      *errorOut = QStringLiteral("revealToolbarRange() requires valid items and bar");
    return false;
  }
  const auto left = [first, bar] {
    return first->mapToItem(bar, QPointF()).x();
  };
  const auto right = [last, bar] {
    return last->mapToItem(bar, QPointF(last->width(), 0.0)).x();
  };
  if (left() < 0.0 || right() > bar->width()) {
    const double maximum = bar->property("contentWidth").toDouble() - bar->width();
    if (!(maximum > 0.0 && right() - left() <= bar->width())) {
      if (errorOut) {
        *errorOut = QStringLiteral("toolbar range cannot fit: maximum=%1 span=%2 viewport=%3")
                        .arg(maximum)
                        .arg(right() - left())
                        .arg(bar->width());
      }
      return false;
    }
    const double desired = std::clamp(
        bar->property("contentX").toDouble() + (left() + right() - bar->width()) / 2.0,
        0.0, maximum);
    bar->setProperty("contentX", desired);
    if (!waitUntil(5000, [bar] { return !bar->property("moving").toBool(); })) {
      if (errorOut)
        *errorOut = QStringLiteral("Timed out waiting for toolbar scroll settle");
      return false;
    }
  }
  if (left() < 0.0) {
    if (errorOut) {
      *errorOut = QStringLiteral("toolbar left=%1 contentX=%2 viewport=%3")
                      .arg(left())
                      .arg(bar->property("contentX").toDouble())
                      .arg(bar->width());
    }
    return false;
  }
  if (right() > bar->width()) {
    if (errorOut) {
      *errorOut = QStringLiteral("toolbar right=%1 exceeds viewport=%2")
                      .arg(right())
                      .arg(bar->width());
    }
    return false;
  }
  if (!waitUntil(5000, [first, last] {
        return first->isVisible() && last->isVisible();
      })) {
    if (errorOut)
      *errorOut = QStringLiteral("Timed out waiting for revealed toolbar items to become visible");
    return false;
  }
  return true;
}

bool ClassicUiHarness::revealToolbarButton(QQuickItem *button, QQuickItem *bar,
                                           QString *errorOut) const {
  if (!m_window || !button || !bar) {
    if (errorOut)
      *errorOut = QStringLiteral("revealToolbarButton() requires valid window, button, and bar");
    return false;
  }
  const auto outside = [this, button] {
    return button->mapToScene(QPointF()).x() < 0.0 ||
           button->mapToScene(QPointF(button->width(), 0.0)).x() >
               m_window->width();
  };
  for (int i = 0; i < 50 && outside(); ++i) {
    const auto scene =
        bar->mapToScene(QPointF(bar->width() / 2.0, bar->height() / 2.0));
    const int direction =
        button->mapToScene(QPointF()).x() < 0.0 ? 120 : -120;
    QWheelEvent wheel(scene, m_window->mapToGlobal(scene.toPoint()), QPoint(),
                      QPoint(direction, 0), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QGuiApplication::sendEvent(m_window, &wheel);
    if (!waitUntil(5000, [bar] { return !bar->property("moving").toBool(); })) {
      if (errorOut)
        *errorOut = QStringLiteral("Timed out waiting for toolbar wheel settle");
      return false;
    }
  }
  if (outside()) {
    const double maximum = std::max(
        0.0, bar->property("contentWidth").toDouble() - bar->width());
    const double left = button->mapToScene(QPointF()).x();
    const double right =
        button->mapToScene(QPointF(button->width(), 0.0)).x();
    const double desired = std::clamp(
        bar->property("contentX").toDouble() +
            (left < 0.0 ? left : right - m_window->width()),
        0.0, maximum);
    bar->setProperty("contentX", desired);
    if (!waitUntil(5000, [bar] { return !bar->property("moving").toBool(); })) {
      if (errorOut)
        *errorOut = QStringLiteral("Timed out waiting for fallback toolbar settle");
      return false;
    }
  }
  if (outside()) {
    if (errorOut) {
      *errorOut = QStringLiteral("Toolbar button remained outside window viewport");
    }
    return false;
  }
  return true;
}

QQuickItem *ClassicUiHarness::visibleFileNameField(QString *errorOut) const {
  if (!m_window)
    return nullptr;
  for (auto *item :
       m_window->findChildren<QQuickItem *>(QStringLiteral("fileNameTextField"))) {
    if (!item->isVisible() || !item->window() || !item->window()->isVisible())
      continue;
    bool opening = false;
    for (auto *owner = item->parent(); owner && owner != m_window;
         owner = owner->parent()) {
      if (owner->property("opened").isValid() &&
          !owner->property("opened").toBool()) {
        opening = true;
      }
    }
    if (!opening) {
      if (!waitForFilePickerModel(item, errorOut))
        return nullptr;
      return item;
    }
  }
  return nullptr;
}

bool ClassicUiHarness::waitForFilePickerModel(QQuickItem *filename,
                                              QString *errorOut) const {
  if (!filename) {
    if (errorOut)
      *errorOut = QStringLiteral("waitForFilePickerModel() called with null item");
    return false;
  }
  auto *surface = filename->window();
  if (!surface || surface->grabWindow().isNull()) {
    if (errorOut)
      *errorOut = QStringLiteral("File picker surface unavailable");
    return false;
  }
  QQuickItem *list = nullptr;
  for (auto *item :
       surface->findChildren<QQuickItem *>(QStringLiteral("fileDialogListView"))) {
    if (item->isVisible() && item->window() == surface) {
      list = item;
      break;
    }
  }
  if (!list) {
    if (errorOut)
      *errorOut = QStringLiteral("Visible fileDialogListView not found");
    return false;
  }
  auto *model = list->property("model").value<QObject *>();
  if (!model) {
    if (errorOut)
      *errorOut = QStringLiteral("fileDialogListView has null model");
    return false;
  }
  const int index = model->metaObject()->indexOfEnumerator("Status");
  if (index < 0) {
    if (errorOut)
      *errorOut = QStringLiteral("File picker model lacks Status enumerator");
    return false;
  }
  const int ready =
      model->metaObject()->enumerator(index).keyToValue("Ready");
  if (ready < 0) {
    if (errorOut)
      *errorOut = QStringLiteral("File picker Status::Ready value missing");
    return false;
  }
  if (!waitUntil(5000, [model, ready] {
        return model->property("status").toInt() == ready;
      })) {
    if (errorOut)
      *errorOut = QStringLiteral("Timed out waiting for file picker model Ready");
    return false;
  }
  if (!waitUntil(5000, [list, model] {
        return list->property("count").toInt() ==
               model->property("count").toInt();
      })) {
    if (errorOut)
      *errorOut = QStringLiteral("Timed out waiting for file picker delegate count");
    return false;
  }
  if (surface->grabWindow().isNull()) {
    if (errorOut)
      *errorOut = QStringLiteral("Post-Ready file picker grabWindow() failed");
    return false;
  }
  return true;
}

QQuickItem *ClassicUiHarness::standardRoleButton(QQuickItem *parent,
                                                 int role) const {
  if (!parent)
    return nullptr;
  const auto visit = [&](auto &&self, QQuickItem *item) -> QQuickItem * {
    if (item->isVisible() && item->isEnabled()) {
      for (auto *attached : item->children()) {
        if (QByteArray(attached->metaObject()->className()) ==
                "QQuickDialogButtonBoxAttached" &&
            attached->property("buttonRole").toInt() == role) {
          return item;
        }
      }
    }
    for (auto *child : item->childItems()) {
      if (auto *match = self(self, child))
        return match;
    }
    return nullptr;
  };
  return visit(visit, parent);
}

bool ClassicUiHarness::checkLabels(QQuickItem *parent,
                                   QString *errorOut) const {
  if (!parent)
    return true;
  if (parent->isVisible() && parent->property("labelClipped").isValid() &&
      parent->property("labelClipped").toBool()) {
    if (errorOut) {
      *errorOut = parent->objectName() + QStringLiteral(": ") +
                  parent->property("text").toString();
    }
    return false;
  }
  for (auto *child : parent->childItems()) {
    if (!checkLabels(child, errorOut))
      return false;
  }
  return true;
}

QVariant ClassicUiHarness::scriptVariant(const QVariant &value) {
  return value.metaType() == QMetaType::fromType<QJSValue>()
             ? value.value<QJSValue>().toVariant()
             : value;
}

QVariantMap ClassicUiHarness::toolbarEntry(QQuickItem *loader) {
  return loader ? scriptVariant(loader->property("entry")).toMap()
                : QVariantMap{};
}

double ClassicUiHarness::contrastRatio(const QColor &a, const QColor &b) {
  const auto luminance = [](const QColor &c) {
    const auto linear = [](double v) {
      return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) +
           0.0722 * linear(c.blueF());
  };
  const double x = luminance(a);
  const double y = luminance(b);
  return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

QList<QQuickItem *> ClassicUiHarness::toolbarEntries(QQuickItem *bar) const {
  QList<QQuickItem *> entries;
  if (!bar)
    return entries;
  const auto collect = [&](auto &&self, QQuickItem *item) -> void {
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

QStringList ClassicUiHarness::toolbarSequence(
    const QString &barObjectName) const {
  QStringList result;
  for (auto *loader : toolbarEntries(findItem(barObjectName))) {
    const auto entry = toolbarEntry(loader);
    result.append(entry.value(QStringLiteral("separator")).toBool()
                      ? QStringLiteral("|")
                      : entry.value(QStringLiteral("uno")).toString());
  }
  return result;
}

bool ClassicUiHarness::captureSnapshot(const QString &name,
                                       bool preservePointer,
                                       QQuickWindow *surface,
                                       QString *errorOut) {
  if (!m_window || !m_theme || !m_session) {
    if (errorOut)
      *errorOut = QStringLiteral("captureSnapshot() called before init()");
    return false;
  }
  if (!surface)
    surface = m_window;
  if (!preservePointer)
    QTest::mouseMove(m_window, QPoint(15, m_window->height() - 15));
  surface->update();
  QTest::qWait(25);
  const QImage image = surface->grabWindow();
  if (image.isNull()) {
    if (errorOut)
      *errorOut = QStringLiteral("grabWindow() returned null image for %1").arg(name);
    return false;
  }
  const QString pngPath = QDir(m_evidence).filePath(name + QStringLiteral(".png"));
  if (!image.save(pngPath)) {
    if (errorOut)
      *errorOut = QStringLiteral("Failed to save snapshot PNG: %1").arg(pngPath);
    return false;
  }
  const QStringList densityNames{QStringLiteral("compact"),
                                 QStringLiteral("standard"),
                                 QStringLiteral("touch")};
  const int densityIdx = m_theme->property("densityIndex").toInt();
  const QString densityLabel =
      (densityIdx >= 0 && densityIdx < densityNames.size())
          ? densityNames[densityIdx]
          : QStringLiteral("standard");
  m_captureMetadata.append(QJsonObject{
      {QStringLiteral("file"), name + QStringLiteral(".png")},
      {QStringLiteral("scenario"), name},
      {QStringLiteral("layoutMode"),
       (!m_window->property("designMode").toBool() ||
        m_window->property("designScenario").toInt() == 8)
           ? QStringLiteral("classic-reference")
           : QStringLiteral("design-fixture")},
      {QStringLiteral("skin"),
       m_theme->property("skinIndex").toInt() == 0
           ? QStringLiteral("lo-modern")
           : QStringLiteral("material-3")},
      {QStringLiteral("density"), densityLabel},
      {QStringLiteral("colorMode"),
       m_theme->property("effectiveDark").toBool() ? QStringLiteral("dark")
                                                   : QStringLiteral("light")},
      {QStringLiteral("highContrast"),
       m_theme->property("contrastMode").toBool()},
      {QStringLiteral("language"),
       m_theme->property("languageCode").toString()},
      {QStringLiteral("systemLocale"), QLocale::system().name()},
      {QStringLiteral("surfaceType"),
       surface == m_window ? QStringLiteral("application")
                           : QStringLiteral("qt-file-dialog")},
      {QStringLiteral("viewportWidth"), surface->width()},
      {QStringLiteral("viewportHeight"), surface->height()},
      {QStringLiteral("actualDpr"), surface->devicePixelRatio()},
      {QStringLiteral("pixelWidth"), image.width()},
      {QStringLiteral("pixelHeight"), image.height()},
      {QStringLiteral("standardToolbarEntries"),
       QJsonArray::fromStringList(
           toolbarSequence(QStringLiteral("classicStandardToolbar")))},
      {QStringLiteral("formatToolbarEntries"),
       QJsonArray::fromStringList(
           toolbarSequence(QStringLiteral("classicFormatToolbar")))},
      {QStringLiteral("changesToolbarEntries"),
       QJsonArray::fromStringList(
           toolbarSequence(QStringLiteral("classicTrackChangesToolbar")))},
      {QStringLiteral("documentKind"),
       m_session->ready() ? QStringLiteral("controlled-live-writer")
                          : QStringLiteral("ui-fixture")},
      {QStringLiteral("qtVersion"), QString::fromLatin1(qVersion())},
      {QStringLiteral("platform"), QGuiApplication::platformName()},
      {QStringLiteral("renderer"),
       qEnvironmentVariable("QT_QUICK_BACKEND", QStringLiteral("default"))}});
  ++m_captures;
  return true;
}

bool ClassicUiHarness::writeReport(const QString &sourceCommit,
                                   const QString &scope,
                                   QString *errorOut,
                                   qreal dprOverride) const {
  if (m_evidence.isEmpty()) {
    if (errorOut)
      *errorOut = QStringLiteral("Evidence directory is empty");
    return false;
  }
  const qreal dpr =
      dprOverride > 0.0 ? dprOverride
                        : (m_window ? m_window->devicePixelRatio() : 1.0);
  const QString reportPath =
      QDir(m_evidence).filePath(QStringLiteral("report.json"));
  QFile report(reportPath);
  if (!report.open(QIODevice::WriteOnly)) {
    if (errorOut) {
      *errorOut = QStringLiteral("Failed to write %1: %2")
                      .arg(reportPath, report.errorString());
    }
    return false;
  }
  const QString effectiveScope =
      scope.isEmpty()
          ? QStringLiteral(
                "Design fixtures and real semantic shell; live LOK is covered "
                "by architecture-runtime")
          : scope;
  const QString effectiveCommit =
      sourceCommit.isEmpty() ? QStringLiteral("unknown") : sourceCommit;
  report.write(
      QJsonDocument(
          QJsonObject{
              {QStringLiteral("captures"), m_captures},
              {QStringLiteral("images"), m_captureMetadata},
              {QStringLiteral("sourceCommit"), effectiveCommit},
              {QStringLiteral("dpr"), dpr},
              {QStringLiteral("qmlWarnings"),
               QJsonArray::fromStringList(m_warnings)},
              {QStringLiteral("scope"), effectiveScope}})
          .toJson());
  return true;
}

bool ClassicUiHarness::cleanup(bool writeReportOnCleanup,
                               const QString &sourceCommit,
                               const QString &scope, QString *errorOut) {
  if (!m_window) {
    resetMembers();
    return true;
  }
  QTest::failOnWarning(QRegularExpression(QStringLiteral(
      "items in the process of being created at engine destruction")));
  const qreal dpr = m_window ? m_window->devicePixelRatio() : 1.0;
  m_window->hide();
  QCoreApplication::sendPostedEvents();
  QCoreApplication::processEvents();
  QStringList teardownErrors;
  if (m_engine) {
    if (auto *incubation = m_engine->incubationController()) {
      incubation->incubateFor(50);
      if (incubation->incubatingObjectCount() != 0) {
        teardownErrors.append(
            QStringLiteral("Incubating QML objects remained on teardown: %1")
                .arg(incubation->incubatingObjectCount()));
      }
    }
  }
  if (writeReportOnCleanup) {
    QString reportError;
    if (!writeReport(sourceCommit, scope, &reportError, dpr)) {
      teardownErrors.append(
          reportError.isEmpty()
              ? QStringLiteral("Failed to write ClassicUiHarness report")
              : reportError);
    }
  }
  if (!m_warnings.isEmpty()) {
    teardownErrors.append(m_warnings.join(QLatin1Char('\n')));
  }
  resetMembers();
  if (!teardownErrors.isEmpty()) {
    if (errorOut)
      *errorOut = teardownErrors.join(QLatin1Char('\n'));
    return false;
  }
  return true;
}

void ClassicUiHarness::resetMembers() {
  m_theme.reset();
  m_engine.reset();
  m_uiLanguage.reset();
  m_recentDocuments.reset();
  m_search.reset();
  m_commands.reset();
  m_session.reset();
  m_window = nullptr;
}

QTemporaryDir &ClassicUiHarness::temporaryDir() { return m_temporary; }
lm::DocumentSession *ClassicUiHarness::session() const { return m_session.get(); }
lm::CommandRegistry *ClassicUiHarness::commands() const { return m_commands.get(); }
lm::CommandSearchModel *ClassicUiHarness::searchModel() const { return m_search.get(); }
lm::RecentDocuments *ClassicUiHarness::recentDocuments() const {
  return m_recentDocuments.get();
}
lm::UiLanguageController *ClassicUiHarness::uiLanguage() const {
  return m_uiLanguage.get();
}
QQmlApplicationEngine *ClassicUiHarness::qmlEngine() const { return m_engine.get(); }
QObject *ClassicUiHarness::theme() const { return m_theme.get(); }
QQuickWindow *ClassicUiHarness::window() const { return m_window; }
QString ClassicUiHarness::evidenceDir() const { return m_evidence; }
const QStringList &ClassicUiHarness::warnings() const { return m_warnings; }
void ClassicUiHarness::clearWarnings() { m_warnings.clear(); }
int ClassicUiHarness::captureCount() const { return m_captures; }
const QJsonArray &ClassicUiHarness::captureMetadata() const {
  return m_captureMetadata;
}

} // namespace lm::test
