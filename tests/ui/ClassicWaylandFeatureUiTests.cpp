#define LOK_USE_UNSTABLE_API
#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/RecentDocuments.h"
#include "models/StressModels.h"
#include "tests/GuiTestIsolation.h"
#include "ui/UiLanguageController.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QAccessible>
#include <QClipboard>
#include <QDBusInterface>
#include <QDBusReply>
#include <QFile>
#include <QFileInfo>
#include <QItemSelectionModel>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <cmath>

class ClassicWaylandFeatureUiTests : public QObject {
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
  lm::ModernDocumentView *view = nullptr;
  QString document, evidence;
  QJsonObject metrics;
  void activateForInput() {
    window->requestActivate();
    if (qEnvironmentVariableIntValue("LM_KWIN_FOCUS_TEST") != 1)
      return;
    // Opt-in GUI test fixture only. Wayland may reject requestActivate after
    // another desktop window takes focus. Activate exactly our PID/title via
    // a one-shot KWin script, then unload it; never change window-manager
    // config.
    QDBusInterface scripting("org.kde.KWin", "/Scripting",
                             "org.kde.kwin.Scripting");
    QVERIFY(scripting.isValid());
    const auto name =
        QString("lm-validation-%1").arg(QCoreApplication::applicationPid());
    QFile script(work.path() + "/focus-test.js");
    QVERIFY(script.open(QIODevice::WriteOnly));
    script.write(QString("workspace.windowList().forEach(function(w) { if "
                         "(w.pid === %1 && w.caption.indexOf('LibreOffice "
                         "Modern') >= 0) workspace.activeWindow = w; });")
                     .arg(QCoreApplication::applicationPid())
                     .toUtf8());
    script.close();
    QDBusReply<int> loaded =
        scripting.call("loadScript", script.fileName(), name);
    QVERIFY(loaded.isValid());
    auto unload = qScopeGuard([&] { scripting.call("unloadScript", name); });
    QDBusInterface runner("org.kde.KWin",
                          QString("/Scripting/Script%1").arg(loaded.value()),
                          "org.kde.kwin.Script");
    QVERIFY(runner.isValid());
    QVERIFY(runner.call("run").type() != QDBusMessage::ErrorMessage);
    metrics["kwinFocusHarness"] = true;
  }
  void clickItem(QQuickItem *item) {
    QVERIFY(item);
    item->ensurePolished();
    auto *surface = item->window();
    QVERIFY(surface);
    QVERIFY2(!surface->grabWindow().isNull(),
             "Rendered item must have a completed frame before interaction");
    QVERIFY(item->width() > 0 && item->height() > 0);
    QTest::mouseClick(
        surface, Qt::LeftButton, Qt::NoModifier,
        item->mapToScene(QPointF(item->width() / 2, item->height() / 2))
            .toPoint());
  }
  void screenshot(const QString &name) {
    QTest::qWait(100);
    auto image = window->grabWindow();
    QVERIFY2(!image.isNull(),
             "Wayland window capture must contain rendered pixels");
    QVERIFY(image.save(evidence + '/' + name + ".png"));
  }
  QQuickItem *visualItem(const QString &name, QQuickItem *parent = nullptr) {
    if (!parent)
      parent = window->contentItem();
    if (parent->objectName() == name)
      return parent;
    for (auto *child : parent->childItems())
      if (auto *found = visualItem(name, child))
        return found;
    return nullptr;
  }
  QQuickItem *renderedItem(const QString &name) {
    QQuickItem *first = nullptr;
    QQuickItem *attached = nullptr;
    QQuickItem *rendered = nullptr;
    const auto visit = [&](auto &&self, QQuickItem *item) -> void {
      if (item->objectName() == name) {
        if (!first)
          first = item;
        if (item->window() == window && !attached)
          attached = item;
        if (item->window() == window && item->isVisible() && !rendered)
          rendered = item;
      }
      for (auto *child : item->childItems())
        self(self, child);
    };
    visit(visit, window->contentItem());
    return rendered ? rendered : attached ? attached : first;
  }
  static QVariant scriptVariant(const QVariant &value) {
    return value.metaType() == QMetaType::fromType<QJSValue>()
               ? value.value<QJSValue>().toVariant()
               : value;
  }
private slots:
  void initTestCase() {
    QElapsedTimer clock;
    clock.start();
    evidence = qEnvironmentVariable("LM_TEST_EVIDENCE", work.path());
    QDir().mkpath(evidence);
    if (!qEnvironmentVariableIsSet("LM_GUI_TEST_ISOLATION_MANIFEST"))
      qputenv("LM_LO_PROFILE", (work.path() + "/isolated-profile").toUtf8());
    document = work.path() + "/中文 session.odt";
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), document));
    qmlRegisterType<lm::ModernDocumentView>("Lm.Native", 1, 0,
                                            "ModernDocumentView");
    qmlRegisterUncreatableType<lm::DocumentSession>(
        "Lm.Native", 1, 0, "DocumentSession", "C++ owned");
    qmlRegisterUncreatableType<lm::CommandRegistry>(
        "Lm.Native", 1, 0, "CommandRegistry", "C++ owned");
    qmlRegisterUncreatableType<lm::Command>("Lm.Native", 1, 0, "Command",
                                            "C++ owned");
    session = std::make_unique<lm::DocumentSession>(
        lm::RuntimeConfig::discover({}, true));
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
    engine = std::make_unique<QQmlApplicationEngine>();
    uiLanguage = std::make_unique<lm::UiLanguageController>(engine.get());
    auto *c = engine->rootContext();
    c->setContextProperty("uiLanguage", uiLanguage.get());
    c->setContextProperty("documentSession", session.get());
    c->setContextProperty("commandRegistry", commands.get());
    c->setContextProperty("commandSearchModel", search.get());
    c->setContextProperty("tableModel", &table);
    c->setContextProperty("stylesModel", &styles);
    c->setContextProperty("propertiesModel", &properties);
    c->setContextProperty("navigatorModel", &navigator);
    c->setContextProperty("recentDocumentsModel", recentDocuments.get());
    engine->load(QUrl::fromLocalFile(QStringLiteral(LM_QML_DIR "/Main.qml")));
    QVERIFY(!engine->rootObjects().isEmpty());
    window = qobject_cast<QQuickWindow *>(engine->rootObjects().first());
    QVERIFY(window);
    QVERIFY(QTest::qWaitForWindowExposed(window));
    activateForInput();
    QTRY_VERIFY_WITH_TIMEOUT(QGuiApplication::focusWindow() == window, 10000);
    view = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(view);
    metrics["shellStartupMs"] = clock.nsecsElapsed() / 1e6;
    metrics["platform"] = QGuiApplication::platformName();
    metrics["dpr"] = window->devicePixelRatio();
    metrics["graphicsApi"] = int(window->rendererInterface()->graphicsApi());
    session->open(QUrl::fromLocalFile(document), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 15000);
    metrics["documentOpenMs"] = session->openMs();
    metrics["documentReadyMs"] = session->readyMs();
    metrics["firstTileMs"] = session->firstTileMs();
    metrics["runtimeVersion"] = session->runtimeVersion();
  }
  void classicTextCaseMenuAndShortcutWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui text case owned.odt";
    const auto readonly = work.path() + "/Gui text case readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("text case validation.odt"),
                        owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly text case.odt"),
                        readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto barrier = [&] {
      QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QSignalSpy finished(session.get(), &lm::DocumentSession::textCaseFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QVERIFY(session->findLiteral(QStringLiteral("MiXeD 中文 LinkText"), false,
                                 true, session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY2(found.last()[2].toBool(),
             qPrintable(found.last()[5].toString()));
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);
    clickItem(renderedItem("classic-menu-4"));
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *list = renderedItem("classicMenuEntries");
    QVERIFY(list);
    const auto formatItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int textIndex = -1;
    for (int i = 0; i < formatItems.size(); ++i)
      if (scriptVariant(formatItems[i]).toMap().value("uno").toString() ==
          QStringLiteral(".uno:FormatTextMenu"))
        textIndex = i;
    QVERIFY(textIndex >= 0);
    list->setProperty("currentIndex", textIndex);
    QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                      Q_ARG(int, textIndex), Q_ARG(int, 0)));
    QQuickItem *textEntry = nullptr;
    QTRY_VERIFY((textEntry = renderedItem("classic-menu-entry-.uno:FormatTextMenu")) &&
                textEntry->isVisible() && textEntry->isEnabled());
    clickItem(textEntry);
    QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));

    auto *cascadeList = renderedItem("classicCascadeMenuEntries");
    if (!cascadeList)
      cascadeList = renderedItem("classicMenuEntries");
    QVERIFY(cascadeList);
    cascadeList->setProperty("currentIndex", 20);
    QVERIFY(QMetaObject::invokeMethod(cascadeList, "positionViewAtIndex",
                                      Q_ARG(int, 20), Q_ARG(int, 0)));
    QQuickItem *sentenceEntry = nullptr;
    QTRY_VERIFY((sentenceEntry = renderedItem(
                     "classic-menu-entry-writer.changeCaseSentence")) &&
                sentenceEntry->isVisible() && sentenceEntry->isEnabled());
    clickItem(sentenceEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 linktext SUF"));
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    // Shift+F3 Cycle Case shortcut on real window + Undo + ODF verification.
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 Linktext SUF"));
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 linktext SUF"));
    screenshot("classic-text-case-gui-only");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    barrier();
    QTRY_COMPARE(session->surroundingText(),
                 QString("Mixed 中文 Linktext SUF"));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                  owned, QString("Mixed 中文 Linktext SUF")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Readonly disables all extended case items and ignores Shift+F3.
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY(!session->textCaseAvailable());
    for (const char *id :
         {"writer.changeCaseCycle", "writer.changeCaseSentence",
          "writer.changeCaseTitle", "writer.changeCaseToggle"})
      QVERIFY(!commands->get(id)->enabled);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    const auto finishedBefore = finished.size();
    QTest::keyClick(window, Qt::Key_F3, Qt::ShiftModifier);
    QTest::qWait(50);
    QCOMPARE(finished.size(), finishedBefore);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicTextCaseGuiOnlyVerified"] = true;
  }
  void classicSplitTableMenuAndDockWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui split table owned.odt";
    const auto baseline = work.path() + "/Gui split table baseline.odt";
    const auto applied = work.path() + "/Gui split table applied.odt";
    const auto undone = work.path() + "/Gui split table undone.odt";
    const auto redone = work.path() + "/Gui split table redone.odt";
    const auto reopened = work.path() + "/Gui split table reopened.odt";
    const auto readonly = work.path() + "/Gui split table readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("table split validation.odt"),
                        owned));
    QVERIFY(QFile::copy(owned, baseline));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly table split.odt"),
                        readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY2_WITH_TIMEOUT(
          session->ready(),
          qPrintable(QString("lifecycle=%1 recovery=%2 error=%3")
                         .arg(int(session->lifecycle()))
                         .arg(session->recoveryRequired())
                         .arg(session->error())),
          25000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto barrier = [&] {
      QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy split(session.get(), &lm::DocumentSession::splitTableFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()["commandName"] == uno)
          return true;
      return false;
    };

    // Row 0 keeps Split Table disabled.
    auto from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:JumpToNextTable", from), 10000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), QStringLiteral("H1"));
    QVERIFY(!session->splitTableAvailable() &&
            !commands->get("writer.tableSplitTable")->enabled);

    // Move to Row 2 (R2C1 中文): Split Table enables.
    QTest::keyClick(window, Qt::Key_Down);
    barrier();
    QTest::keyClick(window, Qt::Key_Down);
    barrier();
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("R2C1 中文"), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->splitTableAvailable() &&
                                 commands->get("writer.tableSplitTable")->enabled,
                             10000);

    // Open via Table > Split Table... menu, accept Copy heading (2), Undo.
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(popup);
    clickItem(renderedItem("classic-menu-6"));
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *menuEntry = nullptr;
    QTRY_VERIFY((menuEntry = renderedItem("classic-menu-entry-writer.tableSplitTable")) &&
                menuEntry->isVisible() && menuEntry->isEnabled());
    clickItem(menuEntry);
    auto *dialog = window->findChild<QObject *>("splitTableDialog");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *copyRadio = renderedItem("splitTableCopyHeading");
    QVERIFY(copyRadio);
    QTRY_VERIFY(copyRadio->hasActiveFocus());
    auto s = split.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), s + 1, 15000);
    QCOMPARE(split.last()[2].toInt(), 2);
    QVERIFY2(split.last()[3].toBool(), qPrintable(split.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool() && view->hasActiveFocus());
    QVERIFY(session->dirty());

    from = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    QTRY_VERIFY(!session->dirty());
    {
      QSignalSpy foundCell(session.get(), &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(QStringLiteral("R2C1 中文"), false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(foundCell.size(), 1, 10000);
      QVERIFY(foundCell.last()[2].toBool());
      const QRectF r = foundCell.last()[4].toRectF();
      const QPoint pt(qRound(r.center().x()), qRound(r.center().y()));
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, pt, 1, 1, 0);
      session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, pt, 1, 1, 0);
      QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                                QStringLiteral("R2C1 中文"), 10000);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->splitTableAvailable() &&
                                 commands->get("writer.tableSplitTable")->enabled,
                             10000);

    // Open via contextual dock button, select No heading (1), accept, Undo/Redo/Save/Reopen.
    QQuickItem *dockBtn = nullptr;
    QTRY_VERIFY((dockBtn = renderedItem("tool-writer.tableSplitTable")) &&
                dockBtn->isVisible() && dockBtn->isEnabled());
    clickItem(dockBtn);
    QTRY_VERIFY(dialog->property("visible").toBool());
    auto *noHeadingRadio = renderedItem("splitTableNoHeading");
    auto *acceptBtn = renderedItem("splitTableAccept");
    QVERIFY(noHeadingRadio && acceptBtn);
    clickItem(noHeadingRadio);
    QTRY_VERIFY(noHeadingRadio->property("checked").toBool());
    s = split.size();
    clickItem(acceptBtn);
    QTRY_COMPARE_WITH_TIMEOUT(split.size(), s + 1, 15000);
    QCOMPARE(split.last()[2].toInt(), 1);
    QVERIFY2(split.last()[3].toBool(), qPrintable(split.last()[4].toString()));
    QTRY_VERIFY(!dialog->property("visible").toBool() && view->hasActiveFocus());
    screenshot("classic-split-table-gui-only");

    auto sv = saved.size();
    session->save(QUrl::fromLocalFile(applied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    from = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Undo", from), 10000);
    sv = saved.size();
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);

    from = results.size();
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(".uno:Redo", from), 10000);
    sv = saved.size();
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);

    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    sv = saved.size();
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), sv + 1, 10000);

    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_split_table.py"),
                  QStringLiteral("--mode"), QStringLiteral("1"),
                  fixtureDir.filePath("table split validation.odt"),
                  baseline, applied, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // Readonly keeps Split Table disabled at row 2 and leaves bytes unchanged.
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
    QVERIFY(session->findLiteral(QStringLiteral("R2C1 中文"), false, true,
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
    QVERIFY(found.last()[2].toBool());
    const QRectF cellRect = found.last()[4].toRectF();
    const QPoint cellPt(qRound(cellRect.center().x()),
                        qRound(cellRect.center().y()));
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, cellPt, 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, cellPt, 1, 1, 0);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableContextGeneration() > 0 &&
                                 session->surroundingText() ==
                                     QStringLiteral("R2C1 中文"),
                             10000);
    QVERIFY(!session->splitTableAvailable() &&
            !commands->get("writer.tableSplitTable")->enabled);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicSplitTableGuiOnlyVerified"] = true;
  }
  void classicShadowAndOutlineFontMenuWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui shadow outline owned.odt";
    const auto readonly = work.path() + "/Gui shadow outline readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("reset validation.odt"), owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly reset.odt"), readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto barrier = [&] {
      QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window && view->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    barrier();
    auto *shadow = commands->get("writer.shadow");
    auto *outline = commands->get("writer.outlineFont");
    QVERIFY(shadow && outline);
    QTRY_VERIFY(shadow->stateObserved && shadow->enabled && !shadow->checked);
    QTRY_VERIFY(outline->stateObserved && outline->enabled && !outline->checked);

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);
    const auto openTextSubmenu = [&] {
      clickItem(renderedItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto formatItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int textIndex = -1;
      for (int i = 0; i < formatItems.size(); ++i)
        if (scriptVariant(formatItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:FormatTextMenu"))
          textIndex = i;
      QVERIFY(textIndex >= 0);
      list->setProperty("currentIndex", textIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, textIndex), Q_ARG(int, 0)));
      QQuickItem *textEntry = nullptr;
      QTRY_VERIFY((textEntry = renderedItem("classic-menu-entry-.uno:FormatTextMenu")) &&
                  textEntry->isVisible() && textEntry->isEnabled());
      clickItem(textEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(), QString("Text"));
    };
    const auto clickTextItem = [&](int index, const QString &id) {
      auto *cascadeList = renderedItem("classicCascadeMenuEntries");
      if (!cascadeList)
        cascadeList = renderedItem("classicMenuEntries");
      QVERIFY(cascadeList);
      cascadeList->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(cascadeList, "positionViewAtIndex",
                                        Q_ARG(int, index), Q_ARG(int, 0)));
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = renderedItem("classic-menu-entry-" + id)) &&
                  item->isVisible() && item->isEnabled());
      clickItem(item);
    };

    openTextSubmenu();
    clickTextItem(10, shadow->id);
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    openTextSubmenu();
    clickTextItem(11, outline->id);
    QTRY_VERIFY(shadow->checked && outline->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    screenshot("classic-shadow-outline-gui-only");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(shadow->checked && outline->checked);

    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_reset_odt.py"),
                  owned, QString("shadow-outline-both")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
    QTRY_VERIFY(shadow->checked && outline->checked);

    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!shadow->enabled && !outline->enabled);
    openTextSubmenu();
    auto *cascadeList = renderedItem("classicCascadeMenuEntries");
    if (!cascadeList)
      cascadeList = renderedItem("classicMenuEntries");
    QVERIFY(cascadeList);
    for (const auto &spec : {QPair<int, QString>{10, shadow->id},
                            QPair<int, QString>{11, outline->id}}) {
      cascadeList->setProperty("currentIndex", spec.first);
      QQuickItem *roEntry = nullptr;
      QTRY_VERIFY((roEntry = renderedItem("classic-menu-entry-" + spec.second)) &&
                  roEntry->isVisible());
      QVERIFY(!roEntry->isEnabled());
    }
    QMetaObject::invokeMethod(popup, "close");
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicShadowAndOutlineGuiOnlyVerified"] = true;
  }
  void classicReinstateTrackedChangeGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto ownedInsert = work.path() + "/Gui reinstate insert.odt";
    const auto ownedDelete = work.path() + "/Gui reinstate delete.odt";
    const auto readonly = work.path() + "/Gui reinstate readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("tracked changes.odt"), ownedInsert));
    QVERIFY(QFile::copy(fixtureDir.filePath("tracked changes.odt"), ownedDelete));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly tracked changes.odt"), readonly));
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto findByType = [&](const QString &type) {
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("type").toString() == type)
          return entry.toMap();
      }
      return QVariantMap();
    };
    const auto findById = [&](const QString &id) {
      for (const auto &entry : session->redlines()) {
        if (entry.toMap().value("id").toString() == id)
          return entry.toMap();
      }
      return QVariantMap();
    };

    auto *reinstate = commands->get("writer.reinstateTrackedChange");
    auto *nextChange = commands->get("writer.nextTrackedChange");
    QVERIFY(reinstate && nextChange);
    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(chrome && popup);

    const auto openTrackChangesSubmenu = [&](QQuickItem *&entryOut) {
      clickItem(renderedItem("classic-menu-1"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto editItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int changesIndex = -1;
      for (int i = 0; i < editItems.size(); ++i) {
        if (scriptVariant(editItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:ChangesMenu")) {
          changesIndex = i;
          break;
        }
      }
      QVERIFY(changesIndex >= 0);
      list->setProperty("currentIndex", changesIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, changesIndex), Q_ARG(int, 0)));
      QQuickItem *changesEntry = nullptr;
      QTRY_VERIFY((changesEntry = renderedItem("classic-menu-entry-.uno:ChangesMenu")) &&
                  changesEntry->isVisible() && changesEntry->isEnabled());
      clickItem(changesEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QString("Track Changes"));
      auto *subList = renderedItem("classicMenuEntries");
      QVERIFY(subList);
      subList->setProperty("currentIndex", 12);
      QVERIFY(QMetaObject::invokeMethod(subList, "positionViewAtIndex",
                                        Q_ARG(int, 12), Q_ARG(int, 0)));
      QTRY_VERIFY((entryOut = renderedItem("classic-menu-entry-writer.reinstateTrackedChange")) &&
                  entryOut->isVisible());
    };

    // 1. Insert reinstate via Edit > Track Changes [12].
    session->open(QUrl::fromLocalFile(ownedInsert), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window && view->hasActiveFocus());

    QVERIFY(!reinstate->enabled && !session->redlineReinstateAvailable());
    QQuickItem *menuEntry = nullptr;
    openTrackChangesSubmenu(menuEntry);
    QVERIFY(!menuEntry->isEnabled());
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());

    const auto insertId = findByType(QStringLiteral("Insert")).value("id").toString();
    QVERIFY(!insertId.isEmpty());
    QSignalSpy navigated(session.get(),
                         &lm::DocumentSession::redlineNavigationFinished);
    QSignalSpy reinstated(session.get(),
                          &lm::DocumentSession::redlineReinstateFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);

    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int step = 0; step < 3 && session->selectedRedlineId() != insertId; ++step) {
      const auto navBefore = navigated.size();
      QVERIFY(commands->trigger("writer.nextTrackedChange"));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navBefore + 1, 12000);
    }
    QCOMPARE(session->selectedRedlineId(), insertId);
    QTRY_VERIFY(reinstate->enabled && session->redlineReinstateAvailable());

    openTrackChangesSubmenu(menuEntry);
    QVERIFY(menuEntry->isEnabled());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), 1, 12000);
    QVERIFY2(reinstated.last()[3].toBool(),
             qPrintable(reinstated.last()[4].toString()));
    QCOMPARE(reinstated.last()[2].toString(), insertId);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QCOMPARE(findById(insertId).value("type").toString(), QString("Delete"));

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!findByType(QStringLiteral("Insert")).isEmpty());
    QCOMPARE(session->redlines().size(), 3);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(findByType(QStringLiteral("Insert")).isEmpty());
    QCOMPARE(session->redlines().size(), 3);
    QVERIFY(session->dirty());

    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                    QStringLiteral("reinstate-insert"), ownedInsert});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    }
    session->open(QUrl::fromLocalFile(ownedInsert), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QVERIFY(findByType(QStringLiteral("Insert")).isEmpty());

    // 2. Delete reinstate via textContext [29] (Qt::RightButton at caret + Qt::Key_Menu check).
    session->open(QUrl::fromLocalFile(ownedDelete), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    const auto deleteId = findByType(QStringLiteral("Delete")).value("id").toString();
    QVERIFY(!deleteId.isEmpty());
    QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
    for (int step = 0; step < 3 && session->selectedRedlineId() != deleteId; ++step) {
      const auto navBefore = navigated.size();
      QVERIFY(commands->trigger("writer.nextTrackedChange"));
      QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navBefore + 1, 12000);
    }
    QCOMPARE(session->selectedRedlineId(), deleteId);
    QTRY_VERIFY(reinstate->enabled && session->redlineReinstateAvailable());

    QTRY_VERIFY(!view->inputMethodQuery(Qt::ImCursorRectangle).toRectF().isEmpty());
    const auto caret = view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
    const auto point = view->mapToScene(caret.center() - QPointF(8, 0)).toPoint();
    QTest::mouseClick(window, Qt::RightButton, {}, point);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTRY_COMPARE(chrome->property("menuTitle").toString(),
                 QString("Text context menu"));
    const auto ctxItems = scriptVariant(popup->property("displayItems")).toList();
    int rejectCtx = -1;
    int reinstateCtx = -1;
    for (int i = 0; i < ctxItems.size(); ++i) {
      const auto id = scriptVariant(ctxItems[i]).toMap().value("registryId").toString();
      if (id == "writer.rejectTrackedChange")
        rejectCtx = i;
      else if (id == "writer.reinstateTrackedChange")
        reinstateCtx = i;
    }
    QVERIFY(rejectCtx >= 0 && reinstateCtx == rejectCtx + 1);
    QQuickItem *ctxEntry = nullptr;
    QTRY_VERIFY((ctxEntry = renderedItem("classic-menu-entry-writer.reinstateTrackedChange")) &&
                ctxEntry->isVisible() && ctxEntry->isEnabled());
    screenshot("classic-reinstate-gui-only");
    clickItem(ctxEntry);

    QTRY_COMPARE_WITH_TIMEOUT(reinstated.size(), 2, 12000);
    QVERIFY2(reinstated.last()[3].toBool(),
             qPrintable(reinstated.last()[4].toString()));
    QCOMPARE(reinstated.last()[2].toString(), deleteId);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 4, 10000);

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 4, 10000);
    QVERIFY(session->dirty());

    const auto savesBeforeDelete = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savesBeforeDelete + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_redline.py"),
                    QStringLiteral("reinstate-delete"), ownedDelete});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    }
    session->open(QUrl::fromLocalFile(ownedDelete), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 4, 10000);

    // 3. LoadReadonly disabled/hidden + byte invariance.
    const auto readonlyBytes = bytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->redlines().size(), 3, 10000);
    const auto roId = session->redlines().first().toMap().value("id").toString();
    const auto navRo = navigated.size();
    QVERIFY(session->goToRedline(roId, session->redlineCatalogueGeneration(),
                                 session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(navigated.size(), navRo + 1, 12000);
    QVERIFY(!reinstate->enabled && !session->redlineReinstateAvailable());

    openTrackChangesSubmenu(menuEntry);
    QVERIFY(!menuEntry->isEnabled());
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());

    view->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Menu);
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *roCtx = renderedItem("classic-menu-entry-writer.reinstateTrackedChange");
    QVERIFY(!roCtx || !roCtx->isVisible());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool());

    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicReinstateTrackedChangeGuiOnlyVerified"] = true;
  }
  void classicOnlineAutoFormatGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto ownedOff = work.path() + "/Gui online autoformat off.odt";
    const auto ownedOn = work.path() + "/Gui online autoformat on.odt";
    const auto savedAsOn = work.path() + "/Gui online autoformat saveas.odt";
    const auto readonly = work.path() + "/Gui online autoformat readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), ownedOff));
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), ownedOn));
    QVERIFY(QFile::copy(fixtureDir.filePath("readonly spelling validation.odt"),
                        readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());

    bool initialOnlineAutoFormat = true;
    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (session) {
        if (!session->ready() || session->readOnly() ||
            !session->graphicSelectionId().isEmpty()) {
          session->open(QUrl::fromLocalFile(ownedOn), true);
          (void)QTest::qWaitFor([&] { return session->ready(); }, 15000);
        }
        if (session->ready()) {
          (void)QTest::qWaitFor(
              [&] { return session->onlineAutoFormatAvailable(); }, 8000);
          if (session->onlineAutoFormatAvailable() &&
              session->onlineAutoFormatEnabled() != initialOnlineAutoFormat) {
            QSignalSpy restoreSpy(
                session.get(), &lm::DocumentSession::onlineAutoFormatFinished);
            if (session->setOnlineAutoFormatEnabled(initialOnlineAutoFormat,
                                                    session->documentEpoch())) {
              (void)QTest::qWaitFor([&] { return !restoreSpy.isEmpty(); },
                                    10000);
            }
          }
        }
        session->close(true);
      }
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *action = commands->get("writer.onlineAutoFormat");
    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(action && chrome && popup);
    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::onlineAutoFormatFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);

    const auto openWhileTypingMenu = [&](QQuickItem *&entryOut) {
      clickItem(renderedItem("classic-menu-8"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *list = renderedItem("classicMenuEntries");
      QVERIFY(list);
      const auto toolsItems =
          scriptVariant(chrome->property("currentItems")).toList();
      int autoFormatIndex = -1;
      for (int i = 0; i < toolsItems.size(); ++i) {
        if (scriptVariant(toolsItems[i]).toMap().value("uno").toString() ==
            QStringLiteral(".uno:AutoFormatMenu")) {
          autoFormatIndex = i;
          break;
        }
      }
      QCOMPARE(autoFormatIndex, 10);
      list->setProperty("currentIndex", autoFormatIndex);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, autoFormatIndex),
                                        Q_ARG(int, 0)));
      QQuickItem *autoCorrectEntry = nullptr;
      QTRY_VERIFY(
          (autoCorrectEntry =
               renderedItem("classic-menu-entry-.uno:AutoFormatMenu")) &&
          autoCorrectEntry->isVisible() && autoCorrectEntry->isEnabled());
      clickItem(autoCorrectEntry);
      QTRY_COMPARE(chrome->property("menuTitle").toString(),
                   QStringLiteral("AutoCorrect"));
      auto *subList = renderedItem("classicMenuEntries");
      QVERIFY(subList);
      subList->setProperty("currentIndex", 0);
      QVERIFY(QMetaObject::invokeMethod(subList, "positionViewAtIndex",
                                        Q_ARG(int, 0), Q_ARG(int, 0)));
      QTRY_VERIFY(
          (entryOut = renderedItem(
               "classic-menu-entry-writer.onlineAutoFormat")) &&
          entryOut->isVisible());
    };
    const auto closeMenus = [&] {
      QMetaObject::invokeMethod(popup, "close");
      QTRY_VERIFY(!popup->property("visible").toBool());
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QTRY_VERIFY(!cascade->property("visible").toBool());
    };
    const auto runOracle = [&](const QString &path, const QString &mode,
                               const QString &expectedP1,
                               const QString &expectedP2) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_autocorrect.py"),
                    path, mode, expectedP1, expectedP2});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const QString expectedP1 = QStringLiteral(
        "qqqspellerror is intentionally misspelled. This sentence contains "
        "valid English words.");
    const QString baseP2 =
        QStringLiteral("A second controlled English paragraph.");

    // 1. Open ownedOff, verify While Typing checked, toggle OFF via GUI menu click, type " hello abotu " -> literal "abotu ".
    session->open(QUrl::fromLocalFile(ownedOff), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    initialOnlineAutoFormat = session->onlineAutoFormatEnabled();
    QVERIFY(initialOnlineAutoFormat && action->checked);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    QQuickItem *menuEntry = nullptr;
    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty());

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && !menuEntry->property("checked").toBool());
    screenshot("classic-online-autoformat-gui-off");
    closeMenus();
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    const auto typeAscii = [&](const QByteArray &text) {
      for (const char ch : text) {
        const Qt::Key key =
            (ch == ' ') ? Qt::Key_Space : Qt::Key(Qt::Key_A + (ch - 'a'));
        QTest::keyClick(window, key);
      }
    };

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    typeAscii(" hello abotu ");
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("abotu "),
                             10000);
    QVERIFY(!session->surroundingText().contains("about "));
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    runOracle(ownedOff, QStringLiteral("off"), expectedP1,
              baseP2 + QStringLiteral(" hello abotu "));

    // 2. Open ownedOn (inherits OFF from profile), toggle ON via GUI menu click, type " hello abotu " -> "Hello about ", Save-As, then toggle OFF -> "abotu ".
    session->open(QUrl::fromLocalFile(ownedOn), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && !menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(session->onlineAutoFormatEnabled() && action->checked);
    QTRY_VERIFY(view->hasActiveFocus());
    QVERIFY(!session->dirty());

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && menuEntry->property("checked").toBool());
    screenshot("classic-online-autoformat-gui-only");
    closeMenus();
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    typeAscii(" hello abotu ");
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("about "),
                             10000);
    QVERIFY(!session->surroundingText().contains("abotu "));
    session->saveAs(QUrl::fromLocalFile(savedAsOn), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    runOracle(savedAsOn, QStringLiteral("on"), expectedP1,
              baseP2 + QStringLiteral(" Hello about "));

    // Toggle OFF via GUI menu click, type "abotu ", save, verify "both" in ODT, reopen, restore ON.
    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(!session->onlineAutoFormatEnabled() && !action->checked);
    QTRY_VERIFY(view->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    typeAscii("abotu ");
    QTRY_VERIFY_WITH_TIMEOUT(session->surroundingText().contains("abotu "),
                             10000);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    runOracle(savedAsOn, QStringLiteral("both"), expectedP1,
              baseP2 + QStringLiteral(" Hello about abotu "));

    session->open(QUrl::fromLocalFile(savedAsOn), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatAvailable(), 10000);
    QVERIFY(!session->onlineAutoFormatEnabled());
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText().contains("Hello about abotu "), 10000);

    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isEnabled() && !menuEntry->property("checked").toBool());
    clickItem(menuEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QTRY_VERIFY(session->onlineAutoFormatEnabled() && action->checked);
    QTRY_VERIFY(view->hasActiveFocus());

    // 3. Graphic selection disabled + Escape / .uno:GoToStartOfDoc recovery.
    const auto png = work.path() + "/gui-online-autoformat-img.png";
    QImage image(24, 24, QImage::Format_ARGB32);
    image.fill(QColor(66, 133, 244));
    QVERIFY(image.save(png, "PNG"));
    const int beforeInsert = results.size();
    QVERIFY(session->insertImage(QUrl::fromLocalFile(png),
                                 session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(results.size() > beforeInsert, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    QTRY_VERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    openWhileTypingMenu(menuEntry);
    QVERIFY(!menuEntry->isEnabled());
    closeMenus();

    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    session->command(".uno:GoToStartOfDoc");
    QTRY_VERIFY_WITH_TIMEOUT(session->graphicSelectionId().isEmpty() &&
                                 session->textContextValid() &&
                                 session->onlineAutoFormatAvailable() &&
                                 action->enabled,
                             10000);
    QVERIFY(session->onlineAutoFormatEnabled());

    // 4. LoadReadonly disabled state + byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->onlineAutoFormatKnown(), 10000);
    QVERIFY(!session->onlineAutoFormatAvailable() && !action->enabled);
    openWhileTypingMenu(menuEntry);
    QVERIFY(menuEntry->isVisible() && !menuEntry->isEnabled());
    closeMenus();
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicOnlineAutoFormatGuiOnlyVerified"] = true;
  }
  void classicImageArrangeGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui image arrange source.odt";
    const auto baseline = work.path() + "/Gui image arrange baseline.odt";
    const auto savedAs = work.path() + "/Gui image arrange saveas.odt";
    const auto undone = work.path() + "/Gui image arrange undo.odt";
    const auto redone = work.path() + "/Gui image arrange redo.odt";
    const auto reopened = work.path() + "/Gui image arrange reopened.odt";
    const auto readonly = work.path() + "/Gui image arrange readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("image arrange.odt"), owned));
    QVERIFY(
        QFile::copy(fixtureDir.filePath("readonly image arrange.odt"), readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());

    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(chrome && popup && cascade);

    QSignalSpy arranged(session.get(),
                        &lm::DocumentSession::imageArrangeFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == uno)
          return true;
      return false;
    };
    const auto clickTwips = [&](QPoint pt) {
      const QPoint scenePt =
          view->mapToScene(
                  view->documentRectToItem(QRectF(pt, QSizeF(1, 1))).topLeft())
              .toPoint();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, scenePt);
    };
    const auto selectImageA = [&] {
      const auto prevGen = session->graphicSelectionGeneration();
      clickTwips(QPoint(2200, 3100));
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->graphicSelectionGeneration() != prevGen &&
              session->imageArrangeAvailable(".uno:BringToFront"),
          10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    // 1. Select ImageA -> save baseline -> Frame toolbar BringToFront -> Save As -> Undo -> Redo -> Reopen -> ODF oracle.
    selectImageA();
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QQuickItem *frameToolbar = nullptr;
    QTRY_VERIFY((frameToolbar = renderedItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    QQuickItem *bringBtn = nullptr;
    QTRY_VERIFY(
        (bringBtn =
             renderedItem("tool-writer.imageArrangeBringToFront")) &&
        bringBtn->isVisible() && bringBtn->isEnabled());
    screenshot("classic-image-arrange-gui-toolbar");

    auto arrFrom = arranged.size();
    clickItem(bringBtn);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool() && !arranged.last()[5].toBool());
    QVERIFY(arranged.last()[6].toString().isEmpty());
    QVERIFY(session->dirty());
    screenshot("classic-image-arrange-gui-applied");

    session->saveAs(QUrl::fromLocalFile(savedAs), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    int n = results.size();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool());

    n = results.size();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool());

    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_arrange.py"),
         QStringLiteral("--two-images"), QStringLiteral("bring-to-front"),
         baseline, savedAs, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // 2. imageContext > Arrange -> Send to Back; Format > Arrange -> Bring to Front.
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    selectImageA();
    // Bring ImageA to front via Format > Arrange first.
    clickItem(renderedItem("classic-menu-4"));
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *formatList = renderedItem("classicMenuEntries");
    QVERIFY(formatList);
    const auto formatItems =
        scriptVariant(chrome->property("currentItems")).toList();
    int arrangeIdx = -1;
    for (int i = 0; i < formatItems.size(); ++i) {
      if (scriptVariant(formatItems[i]).toMap().value("uno").toString() ==
          QStringLiteral(".uno:ArrangeMenu")) {
        arrangeIdx = i;
        break;
      }
    }
    QVERIFY(arrangeIdx >= 0);
    formatList->setProperty("currentIndex", arrangeIdx);
    QVERIFY(QMetaObject::invokeMethod(formatList, "positionViewAtIndex",
                                      Q_ARG(int, arrangeIdx), Q_ARG(int, 0)));
    QQuickItem *arrangeMenu = nullptr;
    QTRY_VERIFY((arrangeMenu =
                     renderedItem("classic-menu-entry-.uno:ArrangeMenu")) &&
                arrangeMenu->isVisible() && arrangeMenu->isEnabled());
    clickItem(arrangeMenu);
    QQuickItem *bringMenu = nullptr;
    QTRY_VERIFY(
        (bringMenu =
             renderedItem("classic-menu-entry-writer.imageArrangeBringToFront")) &&
        bringMenu->isVisible() && bringMenu->isEnabled());
    arrFrom = arranged.size();
    clickItem(bringMenu);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());

    // Right-click ImageA (now on top) -> imageContext > Arrange -> Send to Back.
    const auto center =
        view->mapToScene(
                view->documentRectToItem(session->graphicSelectionBounds())
                    .center())
            .toPoint();
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center);
    QTRY_VERIFY(popup->property("opened").toBool());
    QQuickItem *ctxArrange = nullptr;
    QTRY_VERIFY((ctxArrange =
                     renderedItem("classic-menu-entry-.uno:ArrangeFrameMenu")) &&
                ctxArrange->isVisible() && ctxArrange->isEnabled());
    clickItem(ctxArrange);
    QQuickItem *sendBackCtx = nullptr;
    QTRY_VERIFY(
        (sendBackCtx =
             renderedItem("classic-menu-entry-writer.imageArrangeSendToBack")) &&
        sendBackCtx->isVisible() && sendBackCtx->isEnabled());
    screenshot("classic-image-arrange-gui-context");
    arrFrom = arranged.size();
    clickItem(sendBackCtx);
    QTRY_COMPARE_WITH_TIMEOUT(arranged.size(), arrFrom + 1, 10000);
    QVERIFY(arranged.last()[4].toBool());

    // 3. LoadReadonly disabled & byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    clickTwips(QPoint(2200, 3100));
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    for (const auto &id : {QStringLiteral("writer.imageArrangeBringToFront"),
                           QStringLiteral("writer.imageArrangeForwardOne"),
                           QStringLiteral("writer.imageArrangeBackOne"),
                           QStringLiteral("writer.imageArrangeSendToBack")}) {
      QVERIFY(!commands->get(id)->enabled);
      auto *btn = renderedItem("tool-" + id);
      QVERIFY(btn && !btn->isEnabled());
    }
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicImageArrangeGuiOnlyVerified"] = true;
  }
  void classicImageAlignGuiWorkflow() {
    window->resize(1280, 820);
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/Gui image align source.odt";
    const auto baseline = work.path() + "/Gui image align baseline.odt";
    const auto savedAs = work.path() + "/Gui image align saveas.odt";
    const auto undone = work.path() + "/Gui image align undo.odt";
    const auto redone = work.path() + "/Gui image align redo.odt";
    const auto reopened = work.path() + "/Gui image align reopened.odt";
    const auto asChar = work.path() + "/Gui image align aschar.odt";
    const auto readonly = work.path() + "/Gui image align readonly.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("image align.odt"), owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("image align aschar.odt"), asChar));
    QVERIFY(
        QFile::copy(fixtureDir.filePath("readonly image align.odt"), readonly));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());

    auto restore = qScopeGuard([&] {
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(chrome && popup && cascade);

    QSignalSpy aligned(session.get(), &lm::DocumentSession::imageAlignFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    const auto receipt = [&](const QString &uno, int from) {
      for (int i = from; i < results.size(); ++i)
        if (QJsonDocument::fromJson(results[i][0].toByteArray())
                .object()
                .value("commandName") == uno)
          return true;
      return false;
    };
    const auto clickTwips = [&](QPoint pt) {
      const QPoint scenePt =
          view->mapToScene(
                  view->documentRectToItem(QRectF(pt, QSizeF(1, 1))).topLeft())
              .toPoint();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, scenePt);
    };
    const auto selectParaImage = [&](QPoint pt = QPoint(3400, 3680)) {
      const auto prevGen = session->graphicSelectionGeneration();
      clickTwips(pt);
      QTRY_VERIFY_WITH_TIMEOUT(
          !session->graphicSelectionId().isEmpty() &&
              session->graphicSelectionGeneration() != prevGen &&
              session->imageAlignAvailable(".uno:ObjectAlignLeft"),
          10000);
    };

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    // 1. Select ImageA -> save baseline -> Frame toolbar .uno:ObjectAlign popup -> Right -> Save As -> Undo -> Redo -> Reopen -> ODF oracle.
    selectParaImage();
    session->save(QUrl::fromLocalFile(baseline));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QQuickItem *frameToolbar = nullptr;
    QTRY_VERIFY((frameToolbar = renderedItem("classicFrameToolbar")) &&
                frameToolbar->isVisible());
    QQuickItem *alignBtn = nullptr;
    QTRY_VERIFY(
        (alignBtn = renderedItem("classic-reference-.uno:ObjectAlign")) &&
        alignBtn->isVisible() && alignBtn->isEnabled());
    clickItem(alignBtn);
    QTRY_VERIFY(popup->property("visible").toBool());
    QQuickItem *rightEntry = nullptr;
    QTRY_VERIFY(
        (rightEntry = renderedItem("classic-menu-entry-writer.imageAlignRight")) &&
        rightEntry->isVisible() && rightEntry->isEnabled());
    screenshot("classic-image-align-gui-toolbar");

    auto alignFrom = aligned.size();
    clickItem(rightEntry);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool() && !aligned.last()[5].toBool());
    QVERIFY(aligned.last()[6].toString().isEmpty());
    QVERIFY(session->dirty());
    QTRY_VERIFY(commands->get(QStringLiteral("writer.imageAlignRight"))->checked);
    screenshot("classic-image-align-gui-applied");

    session->saveAs(QUrl::fromLocalFile(savedAs), "odt",
                    session->documentEpoch());
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    int n = results.size();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    QTRY_VERIFY(receipt(".uno:Undo", n));
    QTRY_VERIFY_WITH_TIMEOUT(
        !session->graphicSelectionId().isEmpty() &&
            session->imageAlignAvailable(
                QStringLiteral(".uno:ObjectAlignRight")),
        10000);
    QTRY_VERIFY(!commands->get(QStringLiteral("writer.imageAlignRight"))->checked);
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool());

    n = results.size();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY(receipt(".uno:Redo", n));
    QTRY_VERIFY_WITH_TIMEOUT(
        !session->graphicSelectionId().isEmpty() &&
            session->imageAlignAvailable(
                QStringLiteral(".uno:ObjectAlignRight")),
        10000);
    QTRY_VERIFY(commands->get(QStringLiteral("writer.imageAlignRight"))->checked);
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool());

    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 5, 10000);
    QVERIFY(saved.last()[0].toBool());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_align.py"),
         QStringLiteral("--aligned"), QStringLiteral("right"), baseline,
         savedAs, undone, redone, reopened});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    // 2. imageContext > Align Objects -> Middle.
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    selectParaImage();
    const auto center =
        view->mapToScene(
                view->documentRectToItem(session->graphicSelectionBounds())
                    .center())
            .toPoint();
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, center);
    QTRY_VERIFY(popup->property("opened").toBool());
    QQuickItem *ctxAlign = nullptr;
    QTRY_VERIFY((ctxAlign = renderedItem("classic-menu-entry-.uno:ObjectAlign")) &&
                ctxAlign->isVisible() && ctxAlign->isEnabled());
    clickItem(ctxAlign);
    QQuickItem *midCtx = nullptr;
    QTRY_VERIFY(
        (midCtx = renderedItem("classic-menu-entry-writer.imageAlignMiddle")) &&
        midCtx->isVisible() && midCtx->isEnabled());
    screenshot("classic-image-align-gui-context");
    alignFrom = aligned.size();
    clickItem(midCtx);
    QTRY_COMPARE_WITH_TIMEOUT(aligned.size(), alignFrom + 1, 10000);
    QVERIFY(aligned.last()[4].toBool());

    // 3. As Character mixed horizontal disabled / vertical enabled.
    session->open(QUrl::fromLocalFile(asChar), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    clickTwips(QPoint(2800, 2500));
    QTRY_VERIFY_WITH_TIMEOUT(
        session->graphicSelectionAsChar() &&
            session->imageAlignAvailable(".uno:AlignUp"),
        10000);
    QVERIFY(!commands->get(QStringLiteral("writer.imageAlignLeft"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.imageAlignMiddle"))->enabled);

    // 4. LoadReadonly disabled & byte invariance.
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    clickTwips(QPoint(3400, 3680));
    QTRY_VERIFY_WITH_TIMEOUT(!session->graphicSelectionId().isEmpty(), 10000);
    for (const auto &id : {QStringLiteral("writer.imageAlignLeft"),
                           QStringLiteral("writer.imageAlignCenter"),
                           QStringLiteral("writer.imageAlignRight"),
                           QStringLiteral("writer.imageAlignTop"),
                           QStringLiteral("writer.imageAlignMiddle"),
                           QStringLiteral("writer.imageAlignBottom")}) {
      QVERIFY(!commands->get(id)->enabled);
    }
    auto *roAlign = renderedItem("classic-reference-.uno:ObjectAlign");
    auto *roDrop = renderedItem("classic-dropdown-.uno:ObjectAlign");
    QVERIFY(roAlign && !roAlign->isEnabled());
    QVERIFY(roDrop && !roDrop->isEnabled());
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(readonly), readonlyBytes);
    metrics["classicImageAlignGuiOnlyVerified"] = true;
  }
  void classicListStructureGuiWorkflow() {
    window->resize(1280, 820);
    const auto baseWritable =
        work.path() + "/Gui list structure base.odt";
    const auto baseReadonly =
        work.path() + "/Gui list structure readonly.odt";
    const auto owned = work.path() + "/Gui list structure owned.odt";
    {
      const QString script = QStringLiteral(
          "import sys\n"
          "from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED\n"
          "w, r = sys.argv[1], sys.argv[2]\n"
          "b_levels = ''.join(f'<text:list-level-style-bullet text:level=\"{i}\" text:bullet-char=\"•\"/>' for i in range(1, 11))\n"
          "n_levels = ''.join(f'<text:list-level-style-number text:level=\"{i}\" style:num-format=\"1\" style:num-suffix=\".\"/>' for i in range(1, 11))\n"
          "deep_open = '<text:list><text:list-item>' * 8\n"
          "deep_close = '</text:list-item></text:list>' * 8\n"
          "content = ('<?xml version=\"1.0\" encoding=\"UTF-8\"?>'\n"
          " '<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" '\n"
          " 'xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" '\n"
          " 'xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" office:version=\"1.3\">'\n"
          " '<office:automatic-styles>'\n"
          " f'<text:list-style style:name=\"LMBulletLevels\">{b_levels}</text:list-style>'\n"
          " f'<text:list-style style:name=\"LMNumberLevels\">{n_levels}</text:list-style>'\n"
          " '</office:automatic-styles><office:body><office:text>'\n"
          " '<text:p>PLAIN_P1</text:p>'\n"
          " '<text:list text:style-name=\"LMBulletLevels\"><text:list-item><text:p>BULL_L0_A</text:p>'\n"
          " '<text:list><text:list-item><text:p>BULL_L1_A1</text:p>'\n"
          " '<text:list><text:list-item><text:p>BULL_L2_A1a</text:p></text:list-item></text:list>'\n"
          " '</text:list-item><text:list-item><text:p>BULL_L1_A2</text:p></text:list-item></text:list>'\n"
          " '</text:list-item></text:list>'\n"
          " '<text:p>PLAIN_MID</text:p>'\n"
          " '<text:list text:style-name=\"LMNumberLevels\"><text:list-item><text:p>NUM_L0_1</text:p>'\n"
          " '<text:list><text:list-item><text:p>NUM_L1_1a</text:p>'\n"
          " '<text:list><text:list-item><text:p>NUM_L2_1ai</text:p></text:list-item></text:list>'\n"
          " '</text:list-item></text:list></text:list-item>'\n"
          " f'<text:list-item>{deep_open}<text:p>DEEP_L8</text:p><text:list><text:list-item><text:p>DEEP_L9</text:p></text:list-item></text:list>{deep_close}</text:list-item>'\n"
          " '</text:list></office:text></office:body></office:document-content>')\n"
          "manifest = ('<?xml version=\"1.0\"?><manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.3\">'\n"
          " '<manifest:file-entry manifest:full-path=\"/\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>'\n"
          " '<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/></manifest:manifest>')\n"
          "settings = ('<?xml version=\"1.0\"?><office:document-settings xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" '\n"
          " 'xmlns:config=\"urn:oasis:names:tc:opendocument:xmlns:config:1.0\" xmlns:ooo=\"http://openoffice.org/2004/office\" office:version=\"1.3\">'\n"
          " '<office:settings><config:config-item-set config:name=\"ooo:configuration-settings\">'\n"
          " '<config:config-item config:name=\"LoadReadonly\" config:type=\"boolean\">true</config:config-item>'\n"
          " '</config:config-item-set></office:settings></office:document-settings>')\n"
          "for path, ro in ((w, False), (r, True)):\n"
          "    with ZipFile(path, 'w', ZIP_DEFLATED) as z:\n"
          "        z.writestr('mimetype', 'application/vnd.oasis.opendocument.text', compress_type=ZIP_STORED)\n"
          "        z.writestr('content.xml', content)\n"
          "        if ro:\n"
          "            z.writestr('settings.xml', settings)\n"
          "        m = manifest.replace('</manifest:manifest>', '<manifest:file-entry manifest:full-path=\"settings.xml\" manifest:media-type=\"text/xml\"/></manifest:manifest>') if ro else manifest\n"
          "        z.writestr('META-INF/manifest.xml', m)\n");
      QProcess proc;
      proc.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral("-c"), script, baseWritable, baseReadonly});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    }
    QVERIFY(QFile::copy(baseWritable, owned));
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto readonlyBytes = bytes(baseReadonly);
    QVERIFY(!readonlyBytes.isEmpty());

    auto restore = qScopeGuard([&] {
      if (auto *cascade = window->findChild<QObject *>("classicCascadeMenu"))
        QMetaObject::invokeMethod(cascade, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(document), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    });

    auto *chrome = renderedItem("classicChrome");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascade = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(chrome && popup && cascade);

    QSignalSpy finished(session.get(),
                        &lm::DocumentSession::listStructureFinished);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy triggered(commands.get(), &lm::CommandRegistry::triggered);

    const auto focusText = [&](const QString &needle) {
      QTRY_VERIFY_WITH_TIMEOUT(session->findAvailable(), 10000);
      QSignalSpy found(session.get(), &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(needle, false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(needle));
      view->forceActiveFocus();
      QTRY_VERIFY(view->hasActiveFocus());
    };
    const auto verifyOracle = [&](const QString &path, const QString &mode) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_structure.py"),
                    path, mode});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto indexInCurrentItems = [&](const QString &key,
                                         const QString &value) {
      const auto items =
          scriptVariant(chrome->property("currentItems")).toList();
      for (int i = 0; i < items.size(); ++i)
        if (scriptVariant(items[i]).toMap().value(key).toString() == value)
          return i;
      return -1;
    };
    const auto openFormatLists = [&](QQuickItem *&listOut,
                                     QQuickItem *&scopeOut) {
      clickItem(renderedItem("classic-menu-4"));
      QTRY_VERIFY(popup->property("visible").toBool());
      auto *fmtList = renderedItem("classicMenuEntries");
      QVERIFY(fmtList);
      const int idx =
          indexInCurrentItems(QStringLiteral("uno"),
                              QStringLiteral(".uno:FormatBulletsMenu"));
      QVERIFY(idx >= 0);
      fmtList->setProperty("currentIndex", idx);
      QVERIFY(QMetaObject::invokeMethod(fmtList, "positionViewAtIndex",
                                        Q_ARG(int, idx), Q_ARG(int, 0)));
      QQuickItem *sub = nullptr;
      QTRY_VERIFY((sub = renderedItem("classic-menu-entry-.uno:FormatBulletsMenu")) &&
                  sub->isVisible() && sub->isEnabled());
      clickItem(sub);
      QTRY_VERIFY(cascade->property("visible").toBool());
      scopeOut = cascade->property("contentItem").value<QQuickItem *>();
      QVERIFY(scopeOut);
      QTRY_VERIFY((listOut = visualItem("classicMenuEntries", scopeOut)) &&
                  listOut->isVisible());
    };
    const auto openContextList = [&](QQuickItem *&listOut,
                                     QQuickItem *&scopeOut) {
      view->forceActiveFocus();
      QTRY_VERIFY(view->hasActiveFocus());
      QTRY_VERIFY(!view->inputMethodQuery(Qt::ImCursorRectangle)
                       .toRectF()
                       .isEmpty());
      const auto caret =
          view->inputMethodQuery(Qt::ImCursorRectangle).toRectF();
      const auto point = view->mapToScene(caret.center()).toPoint();
      QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, point);
      QTRY_VERIFY(popup->property("opened").toBool());
      auto *ctxList = renderedItem("classicMenuEntries");
      QVERIFY(ctxList);
      const int idx = indexInCurrentItems(QStringLiteral("uno"),
                                          QStringLiteral(".uno:NumberingMenu"));
      QVERIFY(idx >= 0);
      ctxList->setProperty("currentIndex", idx);
      QVERIFY(QMetaObject::invokeMethod(ctxList, "positionViewAtIndex",
                                        Q_ARG(int, idx), Q_ARG(int, 0)));
      QQuickItem *sub = nullptr;
      QTRY_VERIFY((sub = renderedItem("classic-menu-entry-.uno:NumberingMenu")) &&
                  sub->isVisible() && sub->isEnabled());
      clickItem(sub);
      QTRY_VERIFY(cascade->property("visible").toBool());
      scopeOut = cascade->property("contentItem").value<QQuickItem *>();
      QVERIFY(scopeOut);
      QTRY_VERIFY((listOut = visualItem("classicMenuEntries", scopeOut)) &&
                  listOut->isVisible());
    };
    const auto entryById = [&](QQuickItem *list, QQuickItem *scope,
                               const QString &id) {
      const int idx = indexInCurrentItems(QStringLiteral("registryId"), id);
      if (idx < 0)
        return static_cast<QQuickItem *>(nullptr);
      list->setProperty("currentIndex", idx);
      QMetaObject::invokeMethod(list, "positionViewAtIndex", Q_ARG(int, idx),
                                Q_ARG(int, 0));
      QCoreApplication::processEvents();
      auto *item = visualItem("classic-menu-entry-" + id, scope);
      return (item && item->isVisible()) ? item : nullptr;
    };

    // 1. Format > Lists -> Demote BULL_L0_A -> Undo -> Redo -> Ctrl+S -> Reopen -> ODF oracle.
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_VERIFY_WITH_TIMEOUT(session->firstTileMs() >= 0, 10000);
    activateForInput();
    view->forceActiveFocus();
    QTRY_VERIFY(QGuiApplication::focusWindow() == window &&
                view->hasActiveFocus());

    focusText(QStringLiteral("BULL_L0_A"));
    QTRY_VERIFY(commands->get("writer.listDemote")->enabled &&
                !commands->get("writer.listPromote")->enabled);
    QQuickItem *list = nullptr;
    QQuickItem *scope = nullptr;
    openFormatLists(list, scope);
    QQuickItem *demoteEntry = nullptr;
    QTRY_VERIFY((demoteEntry = entryById(
                     list, scope, QStringLiteral("writer.listDemote"))) &&
                demoteEntry->isEnabled());
    screenshot("classic-list-structure-gui-format");

    auto finFrom = finished.size();
    clickItem(demoteEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finFrom + 1, 10000);
    QVERIFY2(finished.last()[3].toBool() && !finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(view->hasActiveFocus() && session->dirty());
    screenshot("classic-list-structure-gui-demoted");

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_VERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Z,
                    Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(session->dirty());
    auto saveFrom = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    verifyOracle(owned, QStringLiteral("demote_a"));

    // 2. textContext > List -> Promote BULL_L1_A1 -> Ctrl+S -> ODF oracle.
    QFile::remove(owned);
    QVERIFY(QFile::copy(baseWritable, owned));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    focusText(QStringLiteral("BULL_L1_A1"));
    QTRY_VERIFY(commands->get("writer.listPromote")->enabled);
    openContextList(list, scope);
    QQuickItem *promoteEntry = nullptr;
    QTRY_VERIFY((promoteEntry = entryById(
                     list, scope, QStringLiteral("writer.listPromote"))) &&
                promoteEntry->isEnabled());
    screenshot("classic-list-structure-gui-context");
    finFrom = finished.size();
    clickItem(promoteEntry);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), finFrom + 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[5].toString()));
    QTRY_VERIFY(view->hasActiveFocus() && session->dirty());
    saveFrom = saved.size();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), saveFrom + 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verifyOracle(owned, QStringLiteral("promote_a1"));

    // 3. LoadReadonly disabled & byte invariance.
    session->open(QUrl::fromLocalFile(baseReadonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    focusText(QStringLiteral("BULL_L1_A1"));
    for (const auto &id : {QStringLiteral("writer.listPromote"),
                           QStringLiteral("writer.listDemote"),
                           QStringLiteral("writer.listPromoteSubLevels"),
                           QStringLiteral("writer.listDemoteSubLevels"),
                           QStringLiteral("writer.listInsertUnnumbered")})
      QVERIFY(!commands->get(id)->enabled);

    const auto roTriggers = triggered.size();
    openFormatLists(list, scope);
    QQuickItem *roDemote = nullptr;
    QTRY_VERIFY((roDemote = entryById(
                     list, scope, QStringLiteral("writer.listDemote"))) &&
                !roDemote->isEnabled());
    screenshot("classic-list-structure-gui-readonly");
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTest::keyClick(window, Qt::Key_Space);
    QTest::qWait(50);
    QCOMPARE(triggered.size(), roTriggers);
    QMetaObject::invokeMethod(cascade, "close");
    QMetaObject::invokeMethod(popup, "close");
    QTRY_VERIFY(!popup->property("visible").toBool());

    session->close(true);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(baseReadonly), readonlyBytes);
    metrics["classicListStructureGuiOnlyVerified"] = true;
  }
  void cleanupTestCase() {
    QFile f(evidence + "/metrics.json");
    if (f.open(QIODevice::WriteOnly))
      f.write(QJsonDocument(metrics).toJson());
    engine.reset();
    uiLanguage.reset();
    recentDocuments.reset();
    search.reset();
    commands.reset();
    session.reset();
  }
};
QTEST_MAIN(ClassicWaylandFeatureUiTests)
#include "ClassicWaylandFeatureUiTests.moc"
