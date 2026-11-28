#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/RecentDocuments.h"
#include "models/StressModels.h"
#include "ui/UiLanguageController.h"
#include <QAccessible>
#include <QClipboard>
#include <QFile>
#include <QBuffer>
#include <QFontInfo>
#include <QJSValue>
#include <QLibraryInfo>
#include <QMimeData>
#include <QPalette>
#include <QPointer>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlIncubator>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#include <tuple>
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
  static QVariant scriptVariant(const QVariant &value) {
    return value.metaType() == QMetaType::fromType<QJSValue>()
               ? value.value<QJSValue>().toVariant()
               : value;
  }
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
  void classicUndoRedoHistoryMenu() {
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto historyFile = work.path() + "/Classic history menu.odt";
    QVERIFY(QFile::copy(fixture, historyFile));
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(popup);
    auto cleanup = qScopeGuard([&] {
      if (popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      session->close(true);
      session->open(QUrl::fromLocalFile(file));
    });

    session->open(QUrl::fromLocalFile(historyFile));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QTRY_VERIFY_WITH_TIMEOUT(session->undoRedoHistoryKnown(), 10000);
    QVERIFY(session->undoHistory().isEmpty() &&
            session->redoHistory().isEmpty());

    session->command(QStringLiteral(".uno:SelectAll"));
    QString originalText;
    QTRY_VERIFY_WITH_TIMEOUT(
        !(originalText = selectedText().trimmed()).isEmpty(), 5000);
    session->command(QStringLiteral(".uno:GoToEndOfDoc"));
    QTRY_COMPARE_WITH_TIMEOUT(session->cursorPosition(),
                              session->surroundingText().size(), 10000);
    session->paste(QStringLiteral(" History menu"));
    QTRY_VERIFY_WITH_TIMEOUT(session->undoHistory().size() >= 1, 10000);
    session->command(QStringLiteral(".uno:SelectAll"));
    QTRY_VERIFY_WITH_TIMEOUT(session->textSelectionValid() &&
                                 session->specialCharacterAvailable(),
                             10000);
    QSignalSpy specialCharacters(
        session.get(), &lm::DocumentSession::specialCharacterFinished);
    QVERIFY(session->insertSpecialCharacter(
        QStringLiteral("Ω"), {}, session->documentEpoch(),
        session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(specialCharacters.size(), 1, 10000);
    QVERIFY2(specialCharacters.last().at(4).toBool(),
             qPrintable(specialCharacters.last().at(5).toString()));
    QTRY_VERIFY_WITH_TIMEOUT(session->undoHistory().size() >= 2, 10000);

    auto *undoDropDown = findItem("classic-dropdown-.uno:Undo");
    QVERIFY(undoDropDown);
    QTRY_VERIFY(undoDropDown->isVisible() && undoDropDown->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(undoDropDown);
    QVERIFY(accessible && !accessible->state().disabled);
    QVERIFY(accessible->text(QAccessible::Name).contains("Undo"));
    click(undoDropDown->objectName());
    QTRY_VERIFY(popup->property("visible").toBool());
    auto *menu = findItem("classicMenuEntries");
    QVERIFY(menu);
    menu->setProperty("currentIndex", 1);
    menu->forceActiveFocus();
    QTRY_VERIFY(menu->hasActiveFocus());
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = menu->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() ==
                    "classic-menu-entry-edit.undo-history-1" &&
                entry->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name),
             session->undoHistory().at(1));
    if (const auto evidence = qEnvironmentVariable("LM_DESIGN_EVIDENCE");
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      QVERIFY(window->grabWindow().save(evidence +
                                        "/classic-undo-history.png"));
    }
    const auto undoGeneration = session->undoRedoHistoryGeneration();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!popup->property("visible").toBool());
    QTRY_VERIFY_WITH_TIMEOUT(
        session->undoRedoHistoryGeneration() > undoGeneration &&
            session->redoHistory().size() >= 2,
        10000);
    session->command(QStringLiteral(".uno:SelectAll"));
    QTRY_COMPARE_WITH_TIMEOUT(selectedText().trimmed(), originalText, 10000);
    QTRY_VERIFY_WITH_TIMEOUT(!session->dirty(), 10000);
    auto *view = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(view);
    QTRY_VERIFY(view->hasActiveFocus());

    auto *redoDropDown = findItem("classic-dropdown-.uno:Redo");
    QVERIFY(redoDropDown);
    QTRY_VERIFY(redoDropDown->isVisible() && redoDropDown->isEnabled());
    click(redoDropDown->objectName());
    QTRY_VERIFY(popup->property("visible").toBool());
    entry = nullptr;
    QTRY_VERIFY((entry = findItem(
                     "classic-menu-entry-edit.redo-history-1")) &&
                entry->isVisible() && entry->isEnabled());
    if (const auto evidence = qEnvironmentVariable("LM_DESIGN_EVIDENCE");
        !evidence.isEmpty())
      QVERIFY(window->grabWindow().save(evidence +
                                        "/classic-redo-history.png"));
    click(entry->objectName());
    QTRY_VERIFY(!popup->property("visible").toBool());
    session->command(QStringLiteral(".uno:SelectAll"));
    QTRY_COMPARE_WITH_TIMEOUT(selectedText().trimmed(), QStringLiteral("Ω"),
                              10000);
    QTRY_VERIFY(session->dirty());
    QTRY_VERIFY(view->hasActiveFocus());

    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly mixed script.odt");
    session->close(true);
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 15000);
    QTRY_VERIFY(!undoDropDown->isEnabled() && !redoDropDown->isEnabled());
    accessible = QAccessible::queryAccessibleInterface(undoDropDown);
    QVERIFY(accessible && accessible->state().disabled);

    session->open(QUrl::fromLocalFile(file));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    cleanup.dismiss();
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
  void classicPlatformPaletteBindings() {
    const QPalette originalPalette = QGuiApplication::palette();
    const int originalLayout = window->property("layoutMode").toInt();
    auto cleanup = qScopeGuard([&] {
      window->setProperty("layoutMode", originalLayout);
      QGuiApplication::setPalette(originalPalette);
    });
    auto *chrome = findItem("classicChrome");
    auto *canvas = findItem("documentCanvas");
    auto *rail = findItem("classicSidebarRail");
    auto *status = findItem("statusBar");
    auto *horizontalRuler = findItem("classicHorizontalRuler");
    auto *verticalRuler = findItem("classicVerticalRuler");
    QVERIFY(chrome && canvas && rail && status && horizontalRuler && verticalRuler);

    const QColor frame("#e9e6e0");
    const QColor field("#fffefd");
    const QColor workspace("#c4c8cc");
    QPalette palette(originalPalette);
    palette.setColor(QPalette::Active, QPalette::Window, frame);
    palette.setColor(QPalette::Active, QPalette::Base, field);
    palette.setColor(QPalette::Active, QPalette::ButtonText, Qt::black);
    palette.setColor(QPalette::Active, QPalette::Mid, workspace);
    QGuiApplication::setPalette(palette);
    QTRY_VERIFY(window->property("classicPlatformPalette").toBool());
    for (const auto *surface : {chrome, rail, status})
      QTRY_COMPARE(surface->property("color").value<QColor>(), frame);
    QCOMPARE(canvas->property("color").value<QColor>(), workspace);
    for (const auto *ruler : {horizontalRuler, verticalRuler})
      QTRY_COMPARE(ruler->property("color").value<QColor>(), workspace);

    auto *selector = findItem("classic-reference-.uno:CharFontName");
    QVERIFY(selector && selector->property("platformPalette").toBool());
    auto *indicator = selector->property("indicator").value<QQuickItem *>();
    auto *editor = selector->property("contentItem").value<QQuickItem *>();
    auto *background = selector->property("background").value<QQuickItem *>();
    QVERIFY(indicator && editor && background);
    QCOMPARE(background->property("color").value<QColor>(), field);
    QCOMPARE(indicator->width(), selector->property("rightPadding").toReal());
    QCOMPARE(indicator->x() + indicator->width(), selector->width());
    QVERIFY(editor->x() + editor->width() <= indicator->x());

    window->setProperty("layoutMode", 1);
    QTRY_VERIFY(!window->property("classicPlatformPalette").toBool());
    const QColor canvasFace = canvas->property("color").value<QColor>();
    QVERIFY(canvasFace != workspace);
    QVERIFY(status->property("color").value<QColor>() != frame);

    window->setProperty("layoutMode", originalLayout);
    QTRY_VERIFY(window->property("classicPlatformPalette").toBool());
    QColor translucentWorkspace(workspace);
    translucentWorkspace.setAlpha(127);
    palette.setColor(QPalette::Active, QPalette::Mid, translucentWorkspace);
    QGuiApplication::setPalette(palette);
    QTRY_COMPARE(canvas->property("color").value<QColor>(), canvasFace);
    for (const auto *ruler : {horizontalRuler, verticalRuler})
      QTRY_COMPARE(ruler->property("color").value<QColor>(), canvasFace);
    palette.setColor(QPalette::Active, QPalette::Mid, workspace);
    QGuiApplication::setPalette(palette);
    QTRY_COMPARE(canvas->property("color").value<QColor>(), workspace);

    // A valid system scheme can pair a mid-gray Window with black text.
    // The retained Classic secondary labels are lighter and need a fallback.
    const QColor lowContrastFrame("#919191");
    palette.setColor(QPalette::Active, QPalette::Window, lowContrastFrame);
    palette.setColor(QPalette::Active, QPalette::WindowText, Qt::black);
    QGuiApplication::setPalette(palette);
    QTRY_VERIFY(!window->property("classicPlatformPalette").toBool());
    for (const auto *surface : {chrome, rail, status})
      QVERIFY(surface->property("color").value<QColor>() != lowContrastFrame);

    palette.setColor(QPalette::Active, QPalette::Window, frame);
    QGuiApplication::setPalette(palette);
    QTRY_VERIFY(window->property("classicPlatformPalette").toBool());
    palette.setColor(QPalette::Active, QPalette::Base, lowContrastFrame);
    QGuiApplication::setPalette(palette);
    QTRY_VERIFY(!window->property("classicPlatformPalette").toBool());
    QVERIFY(background->property("color").value<QColor>() != lowContrastFrame);

    palette.setColor(QPalette::Active, QPalette::Base, field);
    QGuiApplication::setPalette(palette);
    QTRY_VERIFY(window->property("classicPlatformPalette").toBool());
    palette.setColor(QPalette::Active, QPalette::Window, QColor("#242424"));
    QGuiApplication::setPalette(palette);
    QTRY_VERIFY(!window->property("classicPlatformPalette").toBool());
    QCOMPARE(canvas->property("color").value<QColor>(), canvasFace);
  }
  void classicMenubarUsesApplicationFont() {
    auto *fileMenu = findItem("classic-menu-0");
    QVERIFY(fileMenu && fileMenu->isVisible());
    auto *content = fileMenu->property("contentItem").value<QQuickItem *>();
    QVERIFY(content && !content->childItems().isEmpty());
    auto *label = content->childItems().constFirst();
    QVERIFY(label->isVisible());
    const QFontInfo actual(label->property("font").value<QFont>());
    const QFontInfo system(QGuiApplication::font());
    QCOMPARE(actual.family(), system.family());
    QCOMPARE(actual.pixelSize(), system.pixelSize());
    QTRY_VERIFY(label->height() >= label->implicitHeight());
    auto *accessible = QAccessible::queryAccessibleInterface(fileMenu);
    QVERIFY(accessible && !accessible->state().invisible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("File"));
  }
  void classicCompactToolbarControlWidths() {
    // Killing Core can leave the previous fixture locked. Open a separate
    // writable document for the toolbar assertions without removing that lock.
    const auto editable = work.filePath("Compact formatting toolbar.odt");
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), editable));
    const auto editableUrl = QUrl::fromLocalFile(editable);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    session->open(editableUrl);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->ready() && session->documentUrl() == editableUrl &&
            !session->readOnly() && session->textContextValid(),
        15000);

    const QSize previousSize = window->size();
    const auto previousStyle = window->property("classicStyleSelection");
    QVERIFY(window->setProperty("classicStyleSelection", QStringLiteral("breeze")));
    window->resize(1280, 864);
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    const bool trackChangesShown =
        chrome->property("trackChangesToolbarVisible").toBool();
    auto restore = qScopeGuard([&] {
      window->setProperty("classicStyleSelection", previousStyle);
      chrome->setProperty("trackChangesToolbarVisible", trackChangesShown);
      window->resize(previousSize);
    });
    auto *standard = findItem("classicStandardToolbar", chrome);
    auto *formatting = findItem("classicFormatToolbar", chrome);
    QVERIFY(standard && formatting);
    auto *preview = findItem("classic-reference-.uno:PrintPreview", standard);
    auto *newDocument = findItem("classic-reference-.uno:AddDirect", standard);
    auto *newOptions = findItem("classic-dropdown-.uno:AddDirect", standard);
    auto *bold = findItem("tool-writer.bold", formatting);
    auto *bullets = findItem("tool-writer.bullets", formatting);
    auto *numbering = findItem("tool-writer.numbering", formatting);
    auto *spacing = findItem("classic-reference-.uno:LineSpacing", formatting);
    auto *spacingOptions = findItem("classic-dropdown-.uno:LineSpacing", formatting);
    auto *trackChanges = findItem("classicTrackChangesToolbar", chrome);
    auto *toggle = findItem("classic-reference-.uno:TrackChangesBar", standard);
    QVERIFY(preview && newDocument && newOptions && bold && bullets &&
            numbering && spacing && spacingOptions && trackChanges && toggle);

    QTRY_COMPARE(preview->width(), 32.0);
    QCOMPARE(preview->height(), 32.0);
    QCOMPARE(newDocument->width(), 32.0);
    QCOMPARE(newOptions->width(), 10.0);
    QTRY_COMPARE(bold->width(), 30.0);
    QCOMPARE(spacing->width(), 30.0);
    QCOMPARE(spacingOptions->width(), 10.0);
    QCOMPARE(formatting->property("contentX").toReal(), 0.0);
    for (auto *command : {bullets, numbering, spacing, spacingOptions}) {
      QTRY_VERIFY(command->isVisible());
      auto *entry = QAccessible::queryAccessibleInterface(command);
      QTRY_VERIFY(entry && !entry->state().invisible && !entry->state().disabled);
    }
    auto *view = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *popup = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(view && popup);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    click(spacing->objectName());
    QTRY_VERIFY(popup->property("visible").toBool() && !view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool() && view->hasActiveFocus());

    spacingOptions->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(popup->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!popup->property("visible").toBool() &&
                spacingOptions->hasActiveFocus());

    QTRY_VERIFY(toggle->isVisible());
    auto *accessible = QAccessible::queryAccessibleInterface(toggle);
    QVERIFY(accessible && !accessible->state().invisible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Track Changes Functions"));
    QTRY_VERIFY(!trackChanges->isVisible());
    click(toggle->objectName());
    QTRY_VERIFY(trackChanges->isVisible());

    window->resize(1140, 820);
    auto *more = findItem("classicFormatOverflow", formatting->parentItem());
    QVERIFY(more);
    QTRY_VERIFY(!spacing->isVisible() && more->isVisible());
    more->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(more->property("overflowMenuOpen").toBool());
    auto *menu = findItem("classicMenuEntries");
    QVERIFY(menu);
    const auto entries = scriptVariant(more->property("overflowMenuItems")).toList();
    const auto lineSpacing = std::find_if(entries.cbegin(), entries.cend(),
        [](const QVariant &entry) {
          return entry.toMap().value("uno").toString() == ".uno:LineSpacing";
        });
    QVERIFY(lineSpacing != entries.cend());
    const int spacingIndex = int(lineSpacing - entries.cbegin());
    menu->setProperty("currentIndex", spacingIndex);
    QVERIFY(QMetaObject::invokeMethod(menu, "positionViewAtIndex",
                                     Q_ARG(int, spacingIndex), Q_ARG(int, 1)));
    QQuickItem *entry = nullptr;
    QTRY_VERIFY((entry = menu->property("currentItem").value<QQuickItem *>()) &&
                entry->objectName() == "classic-menu-entry-.uno:LineSpacing" &&
                entry->isVisible() && entry->isEnabled());
    menu->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(findItem("classic-menu-entry-writer.lineSpacing15", menu));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!more->property("overflowMenuOpen").toBool());
    QTRY_VERIFY(more->hasActiveFocus());

    window->resize(1000, 800);
    QTRY_COMPARE(preview->width(), 40.0);
    QTRY_COMPARE(bold->width(), 40.0);
    QCOMPARE(preview->height(), 30.0);
    QVERIFY(!session->dirty());
  }
  void classicStylePackSwitchKeepsWriterState() {
    const auto preferred = window->property("classicStyleSelection");
    const auto desktopHint = window->property("classicDesktopStyleHint");
    const auto locale = uiLanguage->locale();
    const auto developmentTools = window->property("developmentToolsVisible");
    const auto size = window->size();
    auto restore = qScopeGuard([&] {
      window->setProperty("classicStyleSelection", preferred);
      window->setProperty("classicDesktopStyleHint", desktopHint);
      window->setProperty("developmentToolsVisible", developmentTools);
      window->resize(size);
      uiLanguage->setLocale(locale);
    });
    window->resize(1440, 900);
    QVERIFY(uiLanguage->setLocale("en"));
    const auto path = work.filePath("Style pack controlled.odt");
    QVERIFY(QFile::copy(qEnvironmentVariable("LM_TEST_DOCUMENT"), path));
    const auto readFile = [&] {
      QFile bytes(path);
      return bytes.open(QIODevice::ReadOnly) ? bytes.readAll() : QByteArray();
    };
    const auto original = readFile();
    QVERIFY(!original.isEmpty());
    const auto url = QUrl::fromLocalFile(path);
    session->open(url, true);
    QTRY_VERIFY(session->ready() && session->documentUrl() == url && !session->readOnly());
    auto *view = window->findChild<lm::ModernDocumentView *>("documentView");
    auto *canvas = findItem("documentCanvas");
    auto *standard = findItem("classicStandardToolbar");
    auto *fileMenu = findItem("classic-menu-0");
    QVERIFY(view && canvas && standard && fileMenu);
    view->forceActiveFocus();
    QTRY_VERIFY(view->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_X);
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    const auto epoch = session->documentEpoch();
    const auto helper = session->engineProcessId();
    const auto text = session->surroundingText();
    const bool bold = commands->get("writer.bold")->checked;
    QSignalSpy requests(session.get(), &lm::DocumentSession::protectedAction);
    for (const auto &[hint, requested, label, toolbarHeight] :
         QList<std::tuple<QString, QString, QString, qreal>>{
             {"unknown", "auto", "qt-generic", 32.0},
             {"breeze", "auto", "breeze", 36.0},
             {"adwaita", "auto", "adwaita", 39.0},
             {"windows", "auto", "qt-generic", 32.0},
             {"qt-generic", "macos", "qt-generic", 32.0},
             {"breeze", "adwaita", "adwaita", 39.0},
         }) {
      QVERIFY(window->setProperty("classicDesktopStyleHint", hint));
      QVERIFY(window->setProperty("classicStyleSelection", requested));
      QTRY_COMPARE(window->property("classicEffectiveStyle").toString(), label);
      QTRY_COMPARE(standard->height(), toolbarHeight);
      QTRY_VERIFY(view->hasActiveFocus() && session->dirty());
      QCOMPARE(session->documentEpoch(), epoch);
      QCOMPARE(session->engineProcessId(), helper);
      QCOMPARE(session->documentUrl(), url);
      QCOMPARE(session->surroundingText(), text);
      QCOMPARE(commands->get("writer.bold")->checked, bold);
      QVERIFY(commands->get("edit.undo")->enabled && !commands->get("edit.redo")->enabled);
      QCOMPARE(readFile(), original);
      QVERIFY(requests.isEmpty());
    }
    QCOMPARE(canvas->property("color").value<QColor>(), QColor("#f6f5f4"));
    auto *accessible = QAccessible::queryAccessibleInterface(fileMenu);
    QVERIFY(accessible && !accessible->state().invisible);
    QCOMPARE(accessible->text(QAccessible::Name), QString("File"));
    auto *background = fileMenu->property("background").value<QQuickItem *>();
    QVERIFY(background);
    fileMenu->forceActiveFocus();
    QTRY_VERIFY(fileMenu->hasActiveFocus());
    QTRY_COMPARE(QQmlProperty::read(background, QStringLiteral("border.color")).value<QColor>(),
                 QColor("#1b6acb"));
    const auto menuPoint = fileMenu->mapToScene(
        QPointF(fileMenu->width() / 2, fileMenu->height() / 2)).toPoint();
    QTest::mouseMove(window, menuPoint);
    QTRY_COMPARE(background->property("color").value<QColor>(), QColor("#f8f8f7"));
    QTest::mousePress(window, Qt::LeftButton, {}, menuPoint);
    QTRY_COMPARE(background->property("color").value<QColor>(), QColor("#d6d1cd"));
    QTest::mouseRelease(window, Qt::LeftButton, {}, menuPoint);
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QTRY_VERIFY(menu && menu->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    view->forceActiveFocus();
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(accessible->text(QAccessible::Name), QString::fromUtf8("文件"));
    QCOMPARE(window->property("classicEffectiveStyle").toString(), QString("adwaita"));
    QCOMPARE(session->documentEpoch(), epoch);
    QVERIFY(session->dirty());
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(accessible->text(QAccessible::Name), QString("File"));
    QVERIFY(window->setProperty("developmentToolsVisible", true));
    auto *appearance = findItem("appearanceButton");
    QTRY_VERIFY(appearance && appearance->isVisible() && appearance->width() > 0);
    QVERIFY(!window->grabWindow().isNull());
    click("appearanceButton");
    QQuickItem *picker = nullptr;
    QTRY_VERIFY((picker = findItem("classicStylePicker")) && picker->isVisible());
    QCOMPARE(picker->property("currentValue").toString(), QString("adwaita"));
    picker->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(window->property("classicEffectiveStyle").toString(), QString("qt-generic"));
    click("appearanceAccept");
    QVERIFY(session->dirty());
    QCOMPARE(session->documentEpoch(), epoch);
    QCOMPARE(readFile(), original);
    session->open(QUrl::fromLocalFile(file), true);
    QTRY_VERIFY(session->ready() && session->documentUrl() == QUrl::fromLocalFile(file));
  }
  void classicMenuViewportAccessibility() {
    const QSize previousSize = window->size();
    window->resize(1280, 820);
    auto cleanup = qScopeGuard([&] {
      if (auto *popup = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(popup, "close");
      window->resize(previousSize);
    });
    click("classic-menu-0");
    auto *list = findItem("classicMenuEntries");
    QVERIFY(list);
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    const auto activeEntry = [&] {
      return list->property("currentItem").value<QQuickItem *>();
    };
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_VERIFY(activeEntry());
    const QPointer<QQuickItem> first = activeEntry();
    auto *firstAccessible = QAccessible::queryAccessibleInterface(first);
    QVERIFY(firstAccessible);
    QCOMPARE(firstAccessible->text(QAccessible::Name), QString("New"));
    QTRY_VERIFY(!firstAccessible->state().invisible);

    QTest::keyClick(window, Qt::Key_End);
    QTRY_VERIFY(activeEntry() &&
                activeEntry()->objectName() == "classic-menu-entry-.uno:Quit");
    const QPointer<QQuickItem> last = activeEntry();
    auto *lastAccessible = QAccessible::queryAccessibleInterface(last);
    QVERIFY(lastAccessible);
    QTRY_VERIFY(!lastAccessible->state().invisible);
    QVERIFY(first);
    QTRY_VERIFY(firstAccessible->state().invisible);

    QTest::keyClick(window, Qt::Key_Up);
    QTRY_VERIFY(activeEntry() && activeEntry() != last && activeEntry()->isEnabled());
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE(activeEntry(), last.data());
    QTest::keyClick(window, Qt::Key_Home);
    QTRY_COMPARE(activeEntry(), first.data());
    QTRY_VERIFY(!firstAccessible->state().invisible);
    QVERIFY(last);
    QTRY_VERIFY(lastAccessible->state().invisible);
  }
  void classicExitWorkflow() {
    const QSize windowSize = window->size();
    const auto bytes = [](const QString &path) {
      QFile source(path);
      return source.open(QIODevice::ReadOnly) ? source.readAll() : QByteArray();
    };
    QObject *popup = nullptr;
    QQuickItem *list = nullptr;
    const auto openExitEntry = [&](QQuickItem *&entry) {
      click("classic-menu-0");
      popup = window->findChild<QObject *>("classicReferenceMenu");
      list = findItem("classicMenuEntries");
      QTRY_VERIFY(popup && list && popup->property("visible").toBool());
      QTRY_VERIFY(list->width() > 0 && list->height() > 0);
      auto *chrome = findItem("classicChrome");
      QVERIFY(chrome);
      const auto items = scriptVariant(chrome->property("currentItems")).toList();
      int index = -1;
      for (int candidate = 0; candidate < items.size(); ++candidate)
        if (items[candidate].toMap().value("uno").toString() == ".uno:Quit")
          index = candidate;
      QVERIFY(index >= 0);
      list->setProperty("currentIndex", index);
      QVERIFY(QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                        Q_ARG(int, index), Q_ARG(int, 1)));
      entry = nullptr;
      QTRY_VERIFY((entry = list->property("currentItem").value<QQuickItem *>()) &&
                  entry->objectName() == "classic-menu-entry-.uno:Quit" &&
                  entry->isVisible());
    };
    const auto restoreWindow = [&] {
      window->setProperty("allowWindowClose", false);
      window->resize(windowSize);
      window->show();
      window->requestActivate();
      QCoreApplication::processEvents();
    };
    auto cleanup = qScopeGuard([&] {
      if (popup && popup->property("visible").toBool())
        QMetaObject::invokeMethod(popup, "close");
      if (dialog() && dialog()->property("visible").toBool())
        QMetaObject::invokeMethod(dialog(), "close");
      session->close(true);
      restoreWindow();
    });

    // Exit is an application action and remains available without a document.
    // Its official identity is not forwarded to LibreOfficeKit.
    session->close(true);
    QTRY_VERIFY(!session->ready());
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                              lm::DocumentSession::Ready, 10000);
    QQuickItem *entry = nullptr;
    openExitEntry(entry);
    QVERIFY(entry->isEnabled());
    auto *accessible = QAccessible::queryAccessibleInterface(entry);
    QVERIFY(accessible && !accessible->state().disabled);
    QCOMPARE(accessible->text(QAccessible::Name), QString("Exit"));
    auto *shortcut = findItem("classic-menu-shortcut-.uno:Quit");
    QVERIFY(shortcut && shortcut->isVisible());
    QCOMPARE(shortcut->property("text").toString(), QString("Ctrl+Q"));
    list->forceActiveFocus();
    QTRY_VERIFY(list->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!window->isVisible());
    QVERIFY(!session->ready() && !session->dirty());

    restoreWindow();
    const auto editable = work.path() + "/Classic Exit editable recovery.odt";
    QVERIFY(QFile::copy(file, editable));
    session->open(QUrl::fromLocalFile(editable));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QVERIFY(!session->dirty());
    auto *undo = commands->get("edit.undo");
    auto *redo = commands->get("edit.redo");
    QVERIFY(undo && redo);
    QTRY_VERIFY(!undo->enabled && !redo->enabled);
    auto *view = window->findChild<lm::ModernDocumentView *>("documentView");
    QVERIFY(view);
    view->forceActiveFocus();
    QTRY_VERIFY_WITH_TIMEOUT(
        view->hasActiveFocus() && session->textContextValid() &&
            session->firstTileMs() >= 0 && view->visibleTileCount() > 0 &&
            session->pendingTileCount() == 0,
        20000);
    QTest::mouseClick(
        window, Qt::LeftButton, {},
        view->mapToScene(QPointF(view->width() / 2, view->height() / 2))
            .toPoint());
    QTRY_VERIFY(view->hasActiveFocus());
    const auto beforeEdit = bytes(editable);
    QVERIFY(!beforeEdit.isEmpty());
    QGuiApplication::clipboard()->setText("UiClassicExitMarker ");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY2(session->dirty(),
                 qPrintable(QString("Paste did not dirty recovered session: %1")
                                .arg(session->error())));
    QTRY_VERIFY2(
        session->surroundingText().contains("UiClassicExitMarker"),
        qPrintable(QString("Recovered session did not accept paste: text=%1; "
                           "dirty=%2; unknown=%3; error=%4; lifecycle=%5")
                       .arg(session->surroundingText())
                       .arg(session->dirty())
                       .arg(session->dirtyStateUnknown())
                       .arg(session->error())
                       .arg(session->lifecycle())));
    QTRY_VERIFY2(undo->enabled, "Recovered session did not publish Undo");
    QVERIFY(!redo->enabled);
    QVERIFY(session->dirty());
    const auto dirtyEpoch = session->documentEpoch();

    // Mouse activation follows the same window-close protection as the window
    // manager. Cancel preserves the live document, dirty state and history.
    openExitEntry(entry);
    QVERIFY(entry->isEnabled());
    QTest::mouseClick(
        entry->window(), Qt::LeftButton, {},
        entry->mapToScene(QPointF(entry->width() / 2, 6)).toPoint());
    QTRY_VERIFY(dialog()->property("visible").toBool());
    QCOMPARE(window->property("pendingAction").toString(), QString("quit"));
    QVERIFY(window->isVisible());
    click("protectionCancel");
    QTRY_VERIFY(!dialog()->property("visible").toBool());
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QVERIFY(session->ready() && session->dirty() && undo->enabled &&
            !redo->enabled);
    QCOMPARE(bytes(editable), beforeEdit);

    auto *about = window->findChild<QObject *>("classicAboutDialog");
    QVERIFY(about && QMetaObject::invokeMethod(about, "open"));
    QTRY_VERIFY(about->property("opened").toBool());
    QTest::keyClick(window, Qt::Key_Q, Qt::ControlModifier);
    QVERIFY(window->isVisible() && about->property("visible").toBool());
    QVERIFY(!dialog()->property("visible").toBool());
    QVERIFY(QMetaObject::invokeMethod(about, "close"));
    QTRY_VERIFY(!about->property("visible").toBool());

    QTest::keyClick(window, Qt::Key_Q, Qt::ControlModifier);
    QTRY_VERIFY(dialog()->property("opened").toBool());
    QCOMPARE(window->property("pendingAction").toString(), QString("quit"));
    click("protectionCancel");
    QTRY_VERIFY(!dialog()->property("visible").toBool());
    QVERIFY(window->isVisible() && session->ready() && session->dirty() &&
            undo->enabled && !redo->enabled);
    QCOMPARE(session->documentEpoch(), dirtyEpoch);
    QCOMPARE(bytes(editable), beforeEdit);

    // Save-before-Exit persists the edit, closes the typed session and only
    // then permits the application window to close.
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    openExitEntry(entry);
    list->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(dialog()->property("visible").toBool());
    click("protectionSave");
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !window->isVisible(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                              lm::DocumentSession::Ready, 10000);
    QVERIFY(!session->dirty());
    QVERIFY(bytes(editable) != beforeEdit);

    // A read-only document exits directly and remains byte-identical. Closing
    // the test-owned session afterwards must not synthesize dirty/history.
    restoreWindow();
    const auto readOnly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath("readonly mixed script.odt");
    const auto readOnlyBytes = bytes(readOnly);
    QVERIFY(!readOnlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readOnly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 15000);
    QVERIFY(!session->dirty());
    openExitEntry(entry);
    click(entry->objectName());
    QTRY_VERIFY(!window->isVisible());
    QVERIFY(session->ready() && session->readOnly() && !session->dirty());
    QVERIFY(!undo->enabled && !redo->enabled);
    QCOMPARE(bytes(readOnly), readOnlyBytes);
    session->close(true);
    QTRY_VERIFY(!session->ready());
    QTRY_COMPARE_WITH_TIMEOUT(session->lifecycle(),
                              lm::DocumentSession::Ready, 10000);

    // Restore the shared fixture for the independent window-manager close
    // regression that follows this test.
    restoreWindow();
    const auto windowClose = work.path() + "/Window close editable.odt";
    QVERIFY(QFile::copy(editable, windowClose));
    session->open(QUrl::fromLocalFile(windowClose));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 15000);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->textContextValid() && session->firstTileMs() >= 0 &&
            view->visibleTileCount() > 0 && session->pendingTileCount() == 0,
        20000);
    QVERIFY(!session->dirty());
    cleanup.dismiss();
  }
  void windowCloseCancelAndDiscard() {
    session->paste("UiWindowCloseMarker ");
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText().contains("UiWindowCloseMarker"), 5000);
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
  void classicSelectedImageFrameToolbar() {
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->resize(1280, 864);
    // The window-manager discard test closes the shared test window.
    window->setProperty("allowWindowClose", false);
    window->show();
    window->requestActivate();
    QTRY_VERIFY(window->isVisible());
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = work.path() + "/Frame toolbar Writer.odt";
    QVERIFY(QFile::copy(fixture, source));
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->imageInsertionAvailable(), 20000);
    auto *format = findItem("classicFormatToolbar");
    QTRY_VERIFY((format = findItem("classicFormatToolbar")) && format->isVisible());
    const auto bandHeight = format->height();
    QImage image(210, 155, QImage::Format_RGB32);
    image.fill(QColor(43, 79, 211));
    const auto picture = work.path() + "/Frame toolbar picture.png";
    QVERIFY(image.save(picture, "PNG"));
    QVERIFY(session->insertImage(QUrl::fromLocalFile(picture), session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(session->imageWrapAvailable(".uno:WrapThrough")
                                 && session->imageAlignAvailable(".uno:ObjectAlignLeft")
                                 && session->imageArrangeAvailable(".uno:SendToBack"),
                             10000);
    QQuickItem *frame = nullptr;
    QTRY_VERIFY((frame = findItem("classicFrameToolbar")) && frame->isVisible());
    QCOMPARE(frame->height(), bandHeight);
    QVERIFY(!findItem("classicFormatToolbar"));
    auto *anchor = findItem("classic-reference-.uno:AnchorMenu", frame);
    QVERIFY(anchor && anchor->isVisible() && anchor->isEnabled());
    const auto targets = QStringList{"None", "Parallel", "Optimal", "Before", "After", "Through"};
    const auto arrangeIds = QStringList{
        "writer.imageArrangeBringToFront", "writer.imageArrangeForwardOne",
        "writer.imageArrangeBackOne", "writer.imageArrangeSendToBack"};
    const auto arrangeLabels = QStringList{
        "Bring to Front", "Forward One", "Back One", "Send to Back"};
    const auto arrangeZhLabels = QStringList{
        QStringLiteral("置于顶层"), QStringLiteral("上移一层"),
        QStringLiteral("下移一层"), QStringLiteral("置于底层")};
    // The Frame model is installed when the native selection arrives. Its
    // Row gets real positions on the next visual polish, after the delegates
    // already report visible. Require their rendered order before interaction.
    const auto frameControlsPositioned = [&] {
      qreal precedingX = anchor->mapToItem(frame, QPointF()).x();
      for (const auto &target : targets) {
        auto *button = findItem("tool-writer.imageWrap" + target, frame);
        if (!button || !button->isVisible() || button->width() <= 0)
          return false;
        const auto x = button->mapToItem(frame, QPointF()).x();
        if (x <= precedingX)
          return false;
        precedingX = x;
      }
      auto *alignPrimary = findItem("classic-reference-.uno:ObjectAlign", frame);
      auto *alignDrop = findItem("classic-dropdown-.uno:ObjectAlign", frame);
      if (!alignPrimary || !alignPrimary->isVisible() || alignPrimary->width() <= 0
          || !alignDrop || !alignDrop->isVisible() || alignDrop->width() <= 0)
        return false;
      const auto alignX = alignPrimary->mapToItem(frame, QPointF()).x();
      const auto dropX = alignDrop->mapToItem(frame, QPointF()).x();
      if (alignX <= precedingX || dropX <= alignX)
        return false;
      precedingX = dropX;
      for (const auto &id : arrangeIds) {
        auto *button = findItem("tool-" + id, frame);
        if (!button || !button->isVisible() || button->width() <= 0)
          return false;
        const auto x = button->mapToItem(frame, QPointF()).x();
        if (x <= precedingX)
          return false;
        precedingX = x;
      }
      return true;
    };
    QTRY_VERIFY(frameControlsPositioned());
    QVERIFY(!window->grabWindow().isNull());
    for (const auto &target : targets) {
      auto *button = findItem("tool-writer.imageWrap" + target, frame);
      QVERIFY(button && button->isVisible() && button->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), target);
    }
    for (int i = 0; i < arrangeIds.size(); ++i) {
      auto *button = findItem("tool-" + arrangeIds[i], frame);
      QVERIFY(button && button->isVisible() && button->isEnabled());
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QCOMPARE(accessible->text(QAccessible::Name), arrangeLabels[i]);
    }
    auto *frameAccessible = QAccessible::queryAccessibleInterface(frame);
    auto *anchorAccessible = QAccessible::queryAccessibleInterface(anchor);
    auto *alignPrimary = findItem("classic-reference-.uno:ObjectAlign", frame);
    auto *alignDrop = findItem("classic-dropdown-.uno:ObjectAlign", frame);
    auto *through = findItem("tool-writer.imageWrapThrough", frame);
    QVERIFY(frameAccessible && anchorAccessible && alignPrimary && alignDrop && through);
    QVERIFY(alignPrimary->isEnabled() && alignDrop->isEnabled());
    auto *alignAccessible = QAccessible::queryAccessibleInterface(alignPrimary);
    auto *throughAccessible = QAccessible::queryAccessibleInterface(through);
    QVERIFY(alignAccessible && throughAccessible);
    QCOMPARE(frameAccessible->role(), QAccessible::ToolBar);
    QCOMPARE(frameAccessible->text(QAccessible::Name), QString("Frame"));
    QCOMPARE(anchorAccessible->text(QAccessible::Name), QString("Anchor Menu"));
    QCOMPARE(alignAccessible->text(QAccessible::Name), QString("Align Objects"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(frameAccessible->text(QAccessible::Name), QStringLiteral("框架"));
    QTRY_COMPARE(anchorAccessible->text(QAccessible::Name), QStringLiteral("锚点菜单"));
    QTRY_COMPARE(alignAccessible->text(QAccessible::Name), QStringLiteral("对象对齐"));
    QTRY_COMPARE(throughAccessible->text(QAccessible::Name), QStringLiteral("贯穿环绕"));
    for (int i = 0; i < arrangeIds.size(); ++i) {
      auto *button = findItem("tool-" + arrangeIds[i], frame);
      QVERIFY(button);
      auto *accessible = QAccessible::queryAccessibleInterface(button);
      QVERIFY(accessible);
      QTRY_COMPARE(accessible->text(QAccessible::Name), arrangeZhLabels[i]);
    }
    window->resize(800, 760);
    QTRY_VERIFY(frame->parentItem() && !frame->parentItem()->property("overflowed").toBool());
    auto *sendToBack = findItem("tool-writer.imageArrangeSendToBack", frame);
    QVERIFY(sendToBack);
    QTRY_VERIFY(sendToBack->mapToItem(frame, QPointF(sendToBack->width(), 0)).x() <= frame->width());
    window->resize(1280, 864);
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(throughAccessible->text(QAccessible::Name), QString("Through"));
    QTRY_COMPARE(alignAccessible->text(QAccessible::Name), QString("Align Objects"));
    anchor->forceActiveFocus();
    QTRY_VERIFY(anchor->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    QVERIFY(menu);
    QTRY_VERIFY(menu->property("visible").toBool());
    for (const auto &id : QStringList{"writer.imageAnchorParagraph",
                                      "writer.imageAnchorCharacter",
                                      "writer.imageAnchorAsCharacter"}) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + id)) &&
                  item->isVisible() && item->isEnabled());
    }
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    alignPrimary->forceActiveFocus();
    QTRY_VERIFY(alignPrimary->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(menu->property("visible").toBool());
    auto *chrome = findItem("classicChrome");
    QVERIFY(chrome);
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Align Objects"));
    QVERIFY(commands->get("writer.imageAlignCenter")->checked &&
            !commands->get("writer.imageAlignLeft")->checked &&
            !commands->get("writer.imageAlignRight")->checked);
    for (const auto &id : QStringList{"writer.imageAlignLeft",
                                      "writer.imageAlignCenter",
                                      "writer.imageAlignRight"}) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + id)) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc && acc->state().checkable &&
              acc->state().checked == commands->get(id)->checked);
    }
    for (const auto &id : QStringList{"writer.imageAlignTop",
                                      "writer.imageAlignMiddle",
                                      "writer.imageAlignBottom"}) {
      QQuickItem *item = nullptr;
      QTRY_VERIFY((item = findItem("classic-menu-entry-" + id)) &&
                  item->isVisible() && item->isEnabled());
      auto *acc = QAccessible::queryAccessibleInterface(item);
      QVERIFY(acc && !acc->state().checkable && !acc->state().checked);
    }
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool());
    auto *document = qobject_cast<lm::ModernDocumentView *>(findItem("documentView"));
    QVERIFY(document);
    const auto selection = session->graphicSelectionId();
    const auto generation = session->graphicSelectionGeneration();
    const auto imageCenter = document->mapToScene(document->documentRectToItem(
        session->graphicSelectionBounds()).center()).toPoint();
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, imageCenter);
    QTRY_VERIFY(menu->property("opened").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Image context menu"));
    QCOMPARE(session->graphicSelectionId(), selection);
    QCOMPARE(session->graphicSelectionGeneration(), generation);
    QQuickItem *replace = nullptr;
    QTRY_VERIFY((replace = findItem("classic-menu-entry-writer.replaceImage"))
                && replace->isVisible() && replace->isEnabled());
    auto *replaceAccessible = QAccessible::queryAccessibleInterface(replace);
    QVERIFY(replaceAccessible);
    QCOMPARE(replaceAccessible->text(QAccessible::Name), QString("Replace..."));
    QQuickItem *alignMenu = nullptr;
    QTRY_VERIFY((alignMenu = findItem("classic-menu-entry-.uno:ObjectAlign"))
                && alignMenu->isVisible() && alignMenu->isEnabled());
    auto *alignCtxAccessible = QAccessible::queryAccessibleInterface(alignMenu);
    QVERIFY(alignCtxAccessible);
    QCOMPARE(alignCtxAccessible->text(QAccessible::Name), QString("Align Objects"));
    QQuickItem *arrangeMenu = nullptr;
    QTRY_VERIFY((arrangeMenu = findItem("classic-menu-entry-.uno:ArrangeFrameMenu"))
                && arrangeMenu->isVisible() && arrangeMenu->isEnabled());
    auto *arrangeAccessible = QAccessible::queryAccessibleInterface(arrangeMenu);
    QVERIFY(arrangeAccessible);
    QCOMPARE(arrangeAccessible->text(QAccessible::Name), QString("Arrange"));
    QVERIFY(uiLanguage->setLocale("zh_CN"));
    QTRY_COMPARE(replaceAccessible->text(QAccessible::Name), QStringLiteral("替换..."));
    QTRY_COMPARE(alignCtxAccessible->text(QAccessible::Name), QStringLiteral("对象对齐"));
    QTRY_COMPARE(arrangeAccessible->text(QAccessible::Name), QStringLiteral("排序"));
    QVERIFY(uiLanguage->setLocale("en"));
    QTRY_COMPARE(replaceAccessible->text(QAccessible::Name), QString("Replace..."));
    QTRY_COMPARE(alignCtxAccessible->text(QAccessible::Name), QString("Align Objects"));
    QTRY_COMPARE(arrangeAccessible->text(QAccessible::Name), QString("Arrange"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(session->graphicSelectionId(), selection);
    QTRY_VERIFY(session->undoRedoHistoryKnown());
    const auto historyBeforeCopy = session->undoHistory();
    const auto redoBeforeCopy = session->redoHistory();
    const bool dirtyBeforeCopy = session->dirty();
    auto *clipboard = QGuiApplication::clipboard();
    clipboard->setText("Example previous clipboard");
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, imageCenter);
    QTRY_VERIFY(menu->property("opened").toBool());
    QQuickItem *copy = nullptr;
    QTRY_VERIFY((copy = findItem("classic-menu-entry-edit.copy"))
                && copy->isVisible() && copy->isEnabled());
    const auto *copyAccessible = QAccessible::queryAccessibleInterface(copy);
    QVERIFY(copyAccessible);
    QCOMPARE(copyAccessible->text(QAccessible::Name), QString("Copy"));
    click(copy->objectName());
    QTRY_VERIFY(clipboard->mimeData() && clipboard->mimeData()->hasFormat("image/png"));
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    const auto copiedBytes = clipboard->mimeData()->data("image/png");
    const auto copied = QImage::fromData(copiedBytes, "PNG");
    QCOMPARE(copied.convertToFormat(QImage::Format_RGB32), image);
    clipboard->setText("Example previous shortcut clipboard");
    QTest::keyClick(window, Qt::Key_C, Qt::ControlModifier);
    QTRY_VERIFY(clipboard->mimeData() && clipboard->mimeData()->hasFormat("image/png"));
    const auto shortcutCopy = QImage::fromData(clipboard->mimeData()->data("image/png"), "PNG");
    QCOMPARE(shortcutCopy.convertToFormat(QImage::Format_RGB32), image);
    QCOMPARE(session->dirty(), dirtyBeforeCopy);
    QCOMPARE(session->undoHistory(), historyBeforeCopy);
    QCOMPARE(session->redoHistory(), redoBeforeCopy);
    QCOMPARE(session->graphicSelectionId(), selection);
    if (QGuiApplication::platformName() == QStringLiteral("offscreen")) {
      // Offscreen stores local MIME data without an OS clipboard owner.
      // A candidate image must survive Ctrl+X when publication is unconfirmed.
      QVERIFY(!clipboard->ownsClipboard());
      QTest::keyClick(window, Qt::Key_X, Qt::ControlModifier);
      QTRY_COMPARE(session->error(), QString(
          "The image was not cut because the clipboard or image selection changed."));
      QCOMPARE(session->graphicSelectionId(), selection);
      QCOMPARE(session->dirty(), dirtyBeforeCopy);
      QCOMPARE(session->undoHistory(), historyBeforeCopy);
      QCOMPARE(session->redoHistory(), redoBeforeCopy);
    }
    QTest::keyPress(window, Qt::Key_Shift, Qt::ShiftModifier);
    QCOMPARE(session->graphicSelectionId(), selection);
    QCOMPARE(session->graphicSelectionGeneration(), generation);
    QTest::keyRelease(window, Qt::Key_Shift, Qt::ShiftModifier);
    QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
    QTRY_VERIFY(menu->property("opened").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Image context menu"));
    auto *caption = window->findChild<QObject *>("tableCaptionDialog");
    QVERIFY(caption);
    QQuickItem *captionEntry = nullptr;
    QTRY_VERIFY((captionEntry = findItem("classic-menu-entry-writer.insertTableCaption"))
                && captionEntry->isVisible() && captionEntry->isEnabled());
    click(captionEntry->objectName());
    QTRY_VERIFY(caption->property("visible").toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!caption->property("visible").toBool() && document->hasActiveFocus());
    QCOMPARE(session->graphicSelectionId(), selection);
    QSignalSpy changed(session.get(), &lm::DocumentSession::imageWrapFinished);
    click("tool-writer.imageWrapThrough");
    QTRY_COMPARE_WITH_TIMEOUT(changed.size(), 1, 10000);
    QCOMPARE(changed.first()[1].toString(), QString(".uno:WrapThrough"));
    QVERIFY(changed.first()[2].toBool());
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(session->graphicSelectionId().isEmpty());
    QTRY_VERIFY((format = findItem("classicFormatToolbar")) && format->isVisible());
    QCOMPARE(format->height(), bandHeight);
    QVERIFY(!findItem("classicFrameToolbar"));

    QTRY_VERIFY(session->undoRedoHistoryKnown());
    const auto undoHistory = session->undoHistory();
    const auto redoHistory = session->redoHistory();
    const bool wasDirty = session->dirty();
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, imageCenter);
    QTRY_VERIFY(menu->property("opened").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Image context menu"));
    QVERIFY(!session->graphicSelectionId().isEmpty());
    QCOMPARE(session->dirty(), wasDirty);
    QCOMPARE(session->undoHistory(), undoHistory);
    QCOMPARE(session->redoHistory(), redoHistory);
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(session->graphicSelectionId().isEmpty());

    // Capture a genuine menu choice, then switch document before the
    // deferred action can release focus and open a modal for the old image.
    QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, imageCenter);
    QTRY_VERIFY(!session->graphicSelectionId().isEmpty());
    QTest::keyClick(window, Qt::Key_F10, Qt::ShiftModifier);
    QTRY_VERIFY(menu->property("opened").toBool());
    QTRY_VERIFY((captionEntry = findItem("classic-menu-entry-writer.insertTableCaption"))
                && captionEntry->isVisible() && captionEntry->isEnabled());
    const auto newDocument = work.path() + "/Frame toolbar next document.odt";
    QVERIFY(QFile::copy(fixture, newDocument));
    const auto epoch = session->documentEpoch();
    const QString previousClipboard = "Example retained during document switch";
    clipboard->setText(previousClipboard);
    QVERIFY(session->imageCopyAvailable());
    session->copy(false);
    QVERIFY(QMetaObject::invokeMethod(chrome, "activate", Q_ARG(QVariant, captionEntry->property("modelData"))));
    session->open(QUrl::fromLocalFile(newDocument), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() != epoch, 20000);
    QVERIFY(!caption->property("visible").toBool());
    QCOMPARE(clipboard->text(), previousClipboard);
    QVERIFY(!session->dirty());

    // The same pointer position now belongs to a document without a picture.
    QSignalSpy menuReceipt(session.get(), &lm::DocumentSession::pointerMenuReady);
    QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, imageCenter);
    QTRY_VERIFY(menu->property("opened").toBool());
    QCOMPARE(chrome->property("menuTitle").toString(), QString("Text context menu"));
    QCOMPARE(menuReceipt.size(), 1);
    QVERIFY(!menuReceipt.first()[1].toBool());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!menu->property("visible").toBool() && document->hasActiveFocus());

    menuReceipt.clear();
    const auto textEpoch = session->documentEpoch();
    QVERIFY(session->requestPointerMenu(QPoint(), 1));
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() != textEpoch, 20000);
    QVERIFY(menuReceipt.isEmpty());
    QVERIFY(!menu->property("visible").toBool());
    QVERIFY(!session->dirty());
    auto *incubation = engine->incubationController();
    QVERIFY(incubation);
    QTRY_COMPARE(incubation->incubatingObjectCount(), 0);
  }
  void classicImageClipboardPaste() {
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    window->setProperty("allowWindowClose", false);
    window->resize(1280, 864);
    window->show();
    window->requestActivate();
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("mixed script formatting.odt");
    const auto source = work.path() + "/Paste clipboard picture.odt";
    QVERIFY(QFile::copy(fixture, source));
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->imageInsertionAvailable() &&
                             session->undoRedoHistoryKnown(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    const auto bodyPoint = [document] {
      return document->mapToScene(
          QPointF(document->width() / 2, document->height() / 2)).toPoint();
    };
    QRectF previousLastCaret;
    const auto establishBodyCaret = [&]() -> QString {
      const auto failure = [&](const QString &stage) {
        const auto *focus = window->activeFocusItem();
        const auto caret = session->caret();
        return QStringLiteral("%1: windowActive=%2 focus=%3 paragraph=%4 cursor=%5 "
                              "caret=(%6,%7 %8x%9) insertionAvailable=%10")
            .arg(stage).arg(window->isActive())
            .arg(focus ? focus->objectName() : QStringLiteral("<none>"))
            .arg(session->surroundingText()).arg(session->cursorPosition())
            .arg(caret.x()).arg(caret.y()).arg(caret.width()).arg(caret.height())
            .arg(session->imageInsertionAvailable());
      };
      const auto beforeClickText = session->surroundingText();
      const auto beforeClickCaret = session->caret();
      QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, bodyPoint());
      if (!QTest::qWaitFor([&] { return document->hasActiveFocus(); }, 5000))
        return failure(QStringLiteral("focus after clicking the document"));
      QSignalSpy selection(session.get(), &lm::DocumentSession::selectionReady);
      session->requestSelection();
      if (!QTest::qWaitFor([&] { return !selection.isEmpty(); }, 5000))
        return failure(QStringLiteral("worker barrier after clicking the document"));
      if (!QTest::qWaitFor([&] {
            const auto text = session->surroundingText();
            const auto caret = session->caret();
            return text.startsWith("Beta") &&
                   session->cursorPosition() == text.size() &&
                   caret.height() > 0 &&
                   (!beforeClickText.startsWith("Alpha") ||
                    beforeClickCaret.height() == 0 ||
                    caret.top() > beforeClickCaret.top());
          }, 5000))
        return failure(QStringLiteral("body click paragraph before Ctrl+Home"));
      previousLastCaret = session->caret();
      QTest::keyClick(window, Qt::Key_Home, Qt::ControlModifier);
      if (!QTest::qWaitFor([&] {
            // The paragraph receipt can arrive before the geometry receipt.
            // All copies of this fixture put Alpha above the known Beta line.
            const auto caret = session->caret();
            return session->surroundingText().startsWith("Alpha") &&
                   session->cursorPosition() == 0 && caret.height() > 0 &&
                   caret.top() < previousLastCaret.top();
          }, 5000))
        return failure(QStringLiteral("first paragraph after Ctrl+Home"));
      const auto firstCaret = session->caret();
      QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
      if (!QTest::qWaitFor([&] {
            const auto text = session->surroundingText();
            const auto caret = session->caret();
            return text.startsWith("Beta") && session->cursorPosition() == text.size() &&
                   caret.height() > 0 && caret.top() > firstCaret.top() &&
                   session->imageInsertionAvailable();
          }, 5000))
        return failure(QStringLiteral("last paragraph after Ctrl+End"));
      previousLastCaret = session->caret();
      return {};
    };
    auto caretError = establishBodyCaret();
    QVERIFY2(caretError.isEmpty(), qPrintable(caretError));
    const auto before = session->undoHistory().size();
    auto *clipboard = QGuiApplication::clipboard();

    const auto setClipboard = [&](const QByteArray &bytes) {
      auto *mime = new QMimeData;
      mime->setData("image/png", bytes);
      clipboard->setMimeData(mime);
    };
    setClipboard("Example invalid PNG");
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE(session->error(), QString("The clipboard did not provide a valid PNG within 2 MiB."));
    QCOMPARE(session->undoHistory().size(), before);
    QVERIFY(!session->dirty());

    QImage image(44, 28, QImage::Format_RGB32);
    image.fill(QColor(37, 88, 194));
    QBuffer png;
    QVERIFY(png.open(QIODevice::WriteOnly) && image.save(&png, "PNG"));
    setClipboard(png.data());
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_COMPARE_WITH_TIMEOUT(session->undoHistory().size(), before + 1, 15000);
    QVERIFY(session->dirty());
    QTRY_VERIFY(session->error().isEmpty());
    QTRY_VERIFY(document->hasActiveFocus());

    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(session->undoHistory().size(), before);
    QTRY_COMPARE(session->redoHistory().size(), 1);
    // This fixture has no native save point at load. Writer removes the
    // image on Undo but does not report a clean document until a real save.
    QVERIFY(session->dirty());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty() && saved.last().first().toBool() &&
                             !session->dirty(), 15000);
    caretError = establishBodyCaret();
    QVERIFY2(caretError.isEmpty(), qPrintable(caretError));

    const auto *pasteCommand = commands->get("edit.paste");
    QVERIFY(pasteCommand);
    QTRY_VERIFY(pasteCommand->enabled);
    QQuickItem *paste = nullptr;
    QTRY_VERIFY((paste = findItem("tool-edit.paste")) && paste->isVisible() &&
                paste->isEnabled());
    const auto *accessible = QAccessible::queryAccessibleInterface(paste);
    QVERIFY(accessible && !accessible->text(QAccessible::Name).isEmpty());
    click(paste->objectName());
    QTRY_COMPARE_WITH_TIMEOUT(session->undoHistory().size(), before + 1, 15000);
    QVERIFY(session->dirty());
    QTRY_VERIFY(document->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(session->undoHistory().size(), before);
    QTRY_COMPARE(session->redoHistory().size(), 1);
    QTRY_VERIFY(!session->dirty());
    QTest::keyClick(window, Qt::Key_Y, Qt::ControlModifier);
    QTRY_COMPARE(session->undoHistory().size(), before + 1);
    QTRY_VERIFY(session->dirty());
    saved.clear();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty() && saved.last().first().toBool() &&
                             !session->dirty(), 15000);
    const auto epoch = session->documentEpoch();
    session->open(QUrl::fromLocalFile(source), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() != epoch, 15000);
    QVERIFY(!session->dirty());

    const auto chooserPath = work.path() + "/Paste Special bitmap destination.odt";
    QVERIFY(QFile::copy(fixture, chooserPath));
    session->open(QUrl::fromLocalFile(chooserPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->imageInsertionAvailable() &&
                             session->undoRedoHistoryKnown(), 15000);
    caretError = establishBodyCaret();
    QVERIFY2(caretError.isEmpty(), qPrintable(caretError));
    QTRY_COMPARE(commands->pasteSpecialFormats(), QStringList{"png"});
    auto *mixed = new QMimeData;
    mixed->setData("image/png", png.data());
    mixed->setText("Example plain content");
    mixed->setHtml("<p><strong>Example rich content</strong></p>");
    clipboard->setMimeData(mixed);
    QTRY_COMPARE(commands->pasteSpecialFormats(), (QStringList{"html", "png", "plain"}));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(window->property("pasteSpecialOpen").toBool());
    QQuickItem *bitmap = nullptr;
    QTRY_VERIFY((bitmap = findItem("pasteSpecialFormat-png")) && bitmap->isVisible());
    const auto *label = QAccessible::queryAccessibleInterface(bitmap);
    QVERIFY(label);
    QCOMPARE(label->text(QAccessible::Name), QString("Bitmap Image (BMP)"));
    auto *formats = findItem("pasteSpecialFormatList");
    QVERIFY(formats);
    QTRY_VERIFY(formats->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Down);
    QCOMPARE(formats->property("currentIndex").toInt(), 1);
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(!window->property("pasteSpecialOpen").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_COMPARE_WITH_TIMEOUT(session->undoHistory().size(), 1, 15000);
    QVERIFY(session->dirty());
    QTRY_VERIFY(session->error().isEmpty());
    QVERIFY(!session->surroundingText().contains("Example rich content"));
    saved.clear();
    QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty() && saved.last().first().toBool() &&
                             !session->dirty(), 15000);
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_image_anchor.py"),
                  "--clipboard", fixture, source, chooserPath});
    QVERIFY(oracle.waitForStarted());
    QCOMPARE(oracle.write(png.data()), png.data().size());
    oracle.closeWriteChannel();
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());

    const auto writableEpoch = session->documentEpoch();
    const auto protectedPath = work.path() + "/Read-only clipboard destination.odt";
    QVERIFY(QFile::copy(fixture, protectedPath));
    QVERIFY(QFile::setPermissions(protectedPath, QFileDevice::ReadOwner));
    QFile protectedDocument(protectedPath);
    QVERIFY(protectedDocument.open(QIODevice::ReadOnly));
    const auto bytesBefore = protectedDocument.readAll();
    protectedDocument.close();
    session->open(QUrl::fromLocalFile(protectedPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly() &&
                             session->undoRedoHistoryKnown(), 15000);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(!commands->get("edit.paste")->enabled);
    const auto protectedHistory = session->undoHistory();
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QVERIFY(!session->pasteImageClipboard(writableEpoch));
    QVERIFY(!session->pasteImageClipboard(session->documentEpoch()));
    QVERIFY(!session->dirty());
    QCOMPARE(session->undoHistory(), protectedHistory);
    QVERIFY(protectedDocument.open(QIODevice::ReadOnly));
    QCOMPARE(protectedDocument.readAll(), bytesBefore);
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
