#include "commands/CommandSearchModel.h"
#include "document/ModernDocumentView.h"
#include "models/RecentDocuments.h"
#include "models/StressModels.h"
#include "ui/UiLanguageController.h"
#include <QAccessible>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJSValue>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <cmath>
#ifdef Q_OS_UNIX
#include <csignal>
#endif

class TableToolbarTests : public QObject {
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
  std::unique_ptr<QObject> theme;
  QQuickWindow *window = nullptr;
  QString evidence;
  QStringList warnings;
  QStringList capturedFiles;

  static QVariant scriptVariant(const QVariant &value) {
    return value.metaType() == QMetaType::fromType<QJSValue>()
               ? value.value<QJSValue>().toVariant()
               : value;
  }

  static QByteArray readBytes(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }

  QQuickItem *findItem(const QString &name, QQuickItem *parent = nullptr) {
    if (!parent)
      parent = window->contentItem();
    QQuickItem *first = nullptr, *attached = nullptr, *rendered = nullptr;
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

  void pressRenderedButton(QQuickItem *button) {
    QVERIFY2(button, "Rendered button must exist before interaction");
    button->ensurePolished();
    auto *surface = button->window();
    QVERIFY(surface);
    QVERIFY(!surface->grabWindow().isNull());
    QVERIFY(button->window() == surface);
    QVERIFY(button->width() > 0 && button->height() > 0);
    QTest::mouseClick(
        surface, Qt::LeftButton, {},
        button->mapToScene(QPointF(button->width() / 2, button->height() / 2))
            .toPoint());
  }

  void configure(int skin, int density, bool dark, bool contrast,
                 const QString &language, int mode = 0) {
    QVERIFY(uiLanguage->setLocale(language == "zh" ? "zh_CN" : "en"));
    QVERIFY(QMetaObject::invokeMethod(
        theme.get(), "configure", Q_ARG(QVariant, skin),
        Q_ARG(QVariant, density), Q_ARG(QVariant, dark),
        Q_ARG(QVariant, contrast), Q_ARG(QVariant, language),
        Q_ARG(QVariant, mode)));
  }

  void verifyRenderedDocumentViewport(const QImage &image,
                                      const QString &name) {
    auto *document = findItem("documentView");
    QVERIFY2(document && document->width() > 0 && document->height() > 0,
             qPrintable(name));
    const QRectF sceneRect = document->mapRectToScene(
        QRectF(0, 0, document->width(), document->height()));
    const qreal sx = image.width() / qMax<qreal>(1.0, window->width());
    const qreal sy = image.height() / qMax<qreal>(1.0, window->height());
    const QRect docRect =
        QRect(int(std::round(sceneRect.left() * sx)),
              int(std::round(sceneRect.top() * sy)),
              int(std::round(sceneRect.width() * sx)),
              int(std::round(sceneRect.height() * sy)))
            .intersected(image.rect());
    QVERIFY2(docRect.width() > 32 && docRect.height() > 32, qPrintable(name));
    const int x0 = docRect.left() + docRect.width() / 5;
    const int x1 = docRect.left() + (docRect.width() * 3) / 4;
    const int y0 = docRect.top() + docRect.height() / 10;
    const int y1 = docRect.top() + (docRect.height() * 17) / 20;
    qint64 sampled = 0, brightPage = 0, darkContent = 0;
    for (int y = y0; y < y1; y += 2) {
      for (int x = x0; x < x1; x += 2) {
        const QRgb px = image.pixel(x, y);
        const int r = qRed(px), g = qGreen(px), b = qBlue(px);
        ++sampled;
        if (r >= 245 && g >= 245 && b >= 245)
          ++brightPage;
        else if (r <= 80 && g <= 80 && b <= 80)
          ++darkContent;
      }
    }
    QVERIFY2(sampled > 0, qPrintable(name));
    QVERIFY2(
        brightPage * 4 >= sampled && darkContent * 500 >= sampled,
        qPrintable(QStringLiteral(
                       "%1: rendered document viewport failed pixel check "
                       "(sampled=%2 brightPage=%3 darkContent=%4)")
                       .arg(name)
                       .arg(sampled)
                       .arg(brightPage)
                       .arg(darkContent)));
  }

  void waitForPaintedTiles(quint64 paintedBefore) {
    QTRY_VERIFY_WITH_TIMEOUT(session->paintedTiles() > paintedBefore &&
                                 session->pendingTileCount() == 0,
                             10000);
    // Drain any queued QTimer::singleShot(0, pumpTiles) scheduled by a
    // coincident DocumentSession::invalidate() before settling on 0 pending.
    QCoreApplication::processEvents();
    QTRY_VERIFY_WITH_TIMEOUT(session->paintedTiles() > paintedBefore &&
                                 session->pendingTileCount() == 0,
                             10000);
  }

  void capturePng(const QString &name) {
    window->update();
    QTest::qWait(25);
    const auto image = window->grabWindow();
    QVERIFY2(!image.isNull(), qPrintable(name));
    verifyRenderedDocumentViewport(image, name);
    const auto path = evidence + "/" + name + ".png";
    QVERIFY2(image.save(path, "PNG"), qPrintable(path));
    const auto raw = readBytes(path);
    QVERIFY2(raw.size() > 24 && raw.startsWith("\x89PNG\r\n\x1a\n"),
             qPrintable(path));
    QImage reloaded(path);
    QVERIFY2(!reloaded.isNull() && reloaded.width() > 0 &&
                 reloaded.height() > 0,
             qPrintable(path));
    capturedFiles.append(path);
  }

  QList<QQuickItem *> toolbarLoaders(QQuickItem *bar) {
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

  QStringList toolbarSequence(const QString &name) {
    QStringList result;
    for (auto *loader : toolbarLoaders(findItem(name))) {
      const auto entry = scriptVariant(loader->property("entry")).toMap();
      result.append(entry.value("separator").toBool()
                        ? QStringLiteral("|")
                        : entry.value("uno").toString());
    }
    return result;
  }

  bool receipt(const QSignalSpy &results, const QString &uno, int from) const {
    for (int i = from; i < results.size(); ++i)
      if (QJsonDocument::fromJson(results[i][0].toByteArray())
              .object()
              .value("commandName")
              .toString() == uno)
        return true;
    return false;
  }

  void verifyTableIcons(const QString &mode) {
    auto *bar = findItem("classicTableToolbar");
    QVERIFY(bar && bar->isVisible());
    QFile sources(
        QStringLiteral(LM_QML_DIR "/../docs/ui/classic-table-icon-sources.json"));
    QVERIFY(sources.open(QIODevice::ReadOnly));
    QMap<QString, QString> hashes, identities;
    for (const auto &value : QJsonDocument::fromJson(sources.readAll())
                                 .object()
                                 .value("icons")
                                 .toArray()) {
      const auto record = value.toObject();
      if (record.value("mode").toString() == mode) {
        const auto assetPath =
            QStringLiteral(LM_QML_DIR "/../") + record.value("asset").toString();
        QFile asset(assetPath);
        QVERIFY2(asset.open(QIODevice::ReadOnly), qPrintable(assetPath));
        const auto digest = QString::fromLatin1(
            QCryptographicHash::hash(asset.readAll(), QCryptographicHash::Sha256)
                .toHex());
        QCOMPARE(digest, record.value("sha256").toString());
        hashes.insert(QFileInfo(assetPath).fileName(), digest);
        identities.insert(record.value("uno").toString(),
                          QFileInfo(assetPath).fileName());
      }
    }
    QCOMPARE(hashes.size(), 17);
    QList<QQuickItem *> icons;
    const auto collect = [&](auto &&self, QQuickItem *item) -> void {
      if (item->objectName() == "buttonIcon" &&
          !item->property("source").toUrl().isEmpty())
        icons.append(item);
      for (auto *child : item->childItems())
        self(self, child);
    };
    collect(collect, bar);
    QCOMPARE(icons.size(), 17);
    for (auto *icon : icons) {
      QTRY_COMPARE(icon->property("status").toInt(), 1); // Image.Ready
      const auto source = icon->property("source").toUrl();
      QVERIFY2(source.path().contains(QStringLiteral("/colibre/%1/").arg(mode)),
               qPrintable(source.toString()));
      QVERIFY2(QFileInfo::exists(source.toLocalFile()),
               qPrintable(source.toLocalFile()));
      const auto digest = QString::fromLatin1(
          QCryptographicHash::hash(readBytes(source.toLocalFile()),
                                   QCryptographicHash::Sha256)
              .toHex());
      QCOMPARE(digest, hashes.value(QFileInfo(source.toLocalFile()).fileName()));
      auto *button = icon->parentItem()->parentItem();
      QVERIFY(button);
      const auto entry = scriptVariant(button->property("entry")).toMap();
      QCOMPARE(QFileInfo(source.toLocalFile()).fileName(),
               identities.value(entry.value("uno").toString()));
    }
  }

  void createSampleTableDoc(const QString &fixtureName, const QString &outPath,
                            int rows, int cols,
                            const QStringList &cellTexts,
                            QSignalSpy &results, QSignalSpy &saved) {
    const auto fixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir()
            .filePath(fixtureName);
    const auto scratch = outPath + ".src.odt";
    QVERIFY(QFile::copy(fixture, scratch));
    session->open(QUrl::fromLocalFile(scratch), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->tableInsertionAvailable(),
                             20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    auto from = results.size();
    session->command(".uno:GoToEndOfDoc");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:GoToEndOfDoc", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText() == QStringLiteral("Beta 字体测试。") &&
            session->cursorPosition() == session->surroundingText().size() &&
            session->tableInsertionAvailable(),
        10000);
    from = results.size();
    QVERIFY(session->insertTable(rows, cols, session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:InsertTable", from), 10000);
    for (int i = 0; i < cellTexts.size(); ++i) {
      if (i > 0)
        QTest::keyClick(window, Qt::Key_Tab);
      QGuiApplication::clipboard()->setText(cellTexts.at(i));
      QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
      QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(), cellTexts.at(i),
                                10000);
    }
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    const int savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(outPath));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
  }

  void focusTableToolbarButton(const QString &objectName) {
    auto *first = findItem("tool-writer.tableRowsBefore");
    auto *target = findItem(objectName);
    QVERIFY(first && target && target->isVisible() && target->isEnabled());
    for (int i = 0; i < 6 && !first->hasActiveFocus(); ++i)
      QTest::keyClick(window, Qt::Key_F6);
    QTRY_VERIFY(first->hasActiveFocus());
    for (int i = 0; i < 20 && !target->hasActiveFocus(); ++i)
      QTest::keyClick(window, Qt::Key_Right);
    QTRY_VERIFY(target->hasActiveFocus());
  }

  QQuickItem *findOverflowMenuEntry(const QString &objectName) {
    auto *list = findItem("classicMenuEntries");
    if (!list)
      return nullptr;
    const int count = list->property("count").toInt();
    for (int i = 0; i < count; ++i) {
      list->setProperty("currentIndex", i);
      QCoreApplication::processEvents();
      auto *candidate = list->property("currentItem").value<QQuickItem *>();
      if (candidate && candidate->objectName() == objectName) {
        if (!QMetaObject::invokeMethod(list, "positionViewAtIndex",
                                       Q_ARG(int, i), Q_ARG(int, 0)))
          return nullptr;
        QCoreApplication::processEvents();
        return list->property("currentItem").value<QQuickItem *>();
      }
    }
    return nullptr;
  }

private slots:
  void initTestCase() {
    QVERIFY(work.isValid());
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1"));
    evidence = qEnvironmentVariable(
        "LM_DESIGN_EVIDENCE", work.path() + "/table-toolbar-evidence");
    QVERIFY(QDir().mkpath(evidence));
    QVERIFY2(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).isFile(),
             "LM_TEST_DOCUMENT must point to the generated validation ODT");
    auto runtime = lm::RuntimeConfig::discover();
    runtime.profile = work.path() + "/profile";
    QVERIFY2(runtime.validate().isEmpty(), qPrintable(runtime.validate()));
    session = std::make_unique<lm::DocumentSession>(runtime);
    commands = std::make_unique<lm::CommandRegistry>(session.get());
    search = std::make_unique<lm::CommandSearchModel>(commands.get());
    recentDocuments = std::make_unique<lm::RecentDocuments>(
        work.path() + "/recent-documents.json");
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
    window->setProperty("developmentToolsVisible", false);
    window->setProperty("designMode", false);
    window->setProperty("scaleMode", false);
    QTRY_VERIFY(window->isVisible());
    window->requestActivate();
    QQmlComponent harness(engine.get());
    harness.setData(
        "import QtQuick; import 'components'; QtObject { "
        "property int densityIndex: LmTheme.density; "
        "property bool effectiveDark: LmTheme.effectiveDark; "
        "function configure(s,d,n,h,l,m) { "
        "LmTheme.skin=s; LmTheme.density=d; LmTheme.colorMode=m; "
        "LmTheme.dark=n; LmTheme.highContrast=h } }",
        QUrl::fromLocalFile(
            QStringLiteral(LM_QML_DIR "/TableToolbarThemeHarness.qml")));
    theme.reset(harness.create());
    QVERIFY2(theme, qPrintable(harness.errorString()));
  }

  void classicTableToolbarLayoutIconsAndLabels() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    const auto docPath = work.path() + "/layout-table.odt";
    createSampleTableDoc("mixed script formatting.odt", docPath, 2, 2,
                         {"A1", "B1"}, results, saved);
    const auto paintedBefore = session->paintedTiles();
    session->open(QUrl::fromLocalFile(docPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable() &&
                                 session->tableCaptionAvailable(),
                             10000);
    auto *dock = findItem("classicBottomDock");
    auto *toolbar = findItem("classicTableToolbar");
    QVERIFY(dock && toolbar);
    QTRY_VERIFY(dock->isVisible() && toolbar->isVisible());

    const QStringList expectedSequence{
        ".uno:InsertRowsBefore",    ".uno:InsertRowsAfter",
        ".uno:InsertColumnsBefore", ".uno:InsertColumnsAfter",
        "|",
        ".uno:DeleteRows",          ".uno:DeleteColumns",
        ".uno:DeleteTable",
        "|",
        ".uno:EntireCell",          ".uno:SelectTable",
        "|",
        ".uno:SplitCell",           ".uno:SplitTable",
        "|",
        ".uno:CellVertTop",         ".uno:CellVertCenter",
        ".uno:CellVertBottom",
        "|",
        ".uno:InsertCaptionDialog", ".uno:TableSort",
        "|",
        ".uno:TableDialog",
    };
    QCOMPARE(toolbarSequence("classicTableToolbar"), expectedSequence);
    auto *overflow = findItem("classicTableOverflow");
    QVERIFY(overflow && !overflow->isVisible());

    verifyTableIcons("light");
    waitForPaintedTiles(paintedBefore);
    capturePng("table-toolbar-layout-light-en-1440");

    // 1024x800 Compact must also fit all 17 buttons with zero overflow.
    window->resize(1024, 800);
    QTest::qWait(30);
    QCOMPARE(toolbarSequence("classicTableToolbar"), expectedSequence);
    QVERIFY(!overflow->isVisible());

    struct LabelSpec {
      const char *id;
      const char *enName;
      const char *zhName;
      bool vertAlign;
      bool enabledOnCollapsedCell;
    };
    const LabelSpec specs[] = {
        {"writer.tableCellVertTop", "Align Top", "向上对齐", true, true},
        {"writer.tableCellVertCenter", "Center Vertically", "垂直居中", true,
         true},
        {"writer.tableCellVertBottom", "Align Bottom", "向下对齐", true, true},
        {"writer.insertTableCaption", "Caption", "题注", false, true},
        {"writer.tableSort", "Sort", "排序", false, false},
    };
    const QString enDesc = QStringLiteral(
        "Applies an official Writer cell vertical-alignment action; current checked state is unavailable");
    const QString zhDesc = QString::fromUtf8(
        "应用 Writer 官方单元格垂直对齐操作；当前选中状态不可用");

    for (const auto &spec : specs) {
      auto *button = findItem(QStringLiteral("tool-") + spec.id);
      QVERIFY2(button && button->isVisible(), spec.id);
      QCOMPARE(button->isEnabled(), spec.enabledOnCollapsedCell);
      auto *cmd = commands->get(spec.id);
      QVERIFY(cmd && !cmd->checkable && !cmd->checked);
      if (spec.vertAlign)
        QVERIFY(!cmd->stateObserved && cmd->value.isEmpty());
      auto *a11y = QAccessible::queryAccessibleInterface(button);
      QVERIFY(a11y);
      QCOMPARE(a11y->text(QAccessible::Name), QString::fromUtf8(spec.enName));
      QVERIFY(!a11y->state().checkable && !a11y->state().checked);
      if (spec.vertAlign)
        QCOMPARE(a11y->text(QAccessible::Description), enDesc);
    }

    configure(0, 0, true, false, "zh", 1);
    QTest::qWait(30);
    verifyTableIcons("dark");
    for (const auto &spec : specs) {
      auto *button = findItem(QStringLiteral("tool-") + spec.id);
      QVERIFY2(button && button->isVisible(), spec.id);
      auto *a11y = QAccessible::queryAccessibleInterface(button);
      QVERIFY(a11y);
      QCOMPARE(a11y->text(QAccessible::Name), QString::fromUtf8(spec.zhName));
      QVERIFY(!a11y->state().checkable && !a11y->state().checked);
      if (spec.vertAlign)
        QCOMPARE(a11y->text(QAccessible::Description), zhDesc);
    }
    capturePng("table-toolbar-layout-dark-zh-1024");
  }

  void classicTableToolbarCellVerticalAlignmentWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    auto cleanup = qScopeGuard([&] {
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("mixed script formatting.odt");
    const auto prefix = work.path() + "/toolbar-cellvert";
    const auto baseline = prefix + "-baseline.odt";
    const auto centered = prefix + "-centered.odt";
    const auto undone = prefix + "-undone.odt";
    const auto redone = prefix + "-redone.odt";
    const auto reopened = prefix + "-reopened.odt";
    const auto bottom = prefix + "-bottom.odt";
    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy alignments(
        session.get(),
        &lm::DocumentSession::tableCellVerticalAlignmentFinished);

    createSampleTableDoc("mixed script formatting.odt", baseline, 1, 1,
                         {"Alignment cell 中文"}, results, saved);
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    auto from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable(),
                             10000);

    // 1. Mouse click on tool-writer.tableCellVertCenter keeps document focus.
    auto *centerBtn = findItem("tool-writer.tableCellVertCenter");
    QVERIFY(centerBtn && centerBtn->isVisible() && centerBtn->isEnabled());
    int alignBefore = alignments.size();
    pressRenderedButton(centerBtn);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(), alignBefore + 1, 10000);
    QCOMPARE(alignments.last()[2].toString(), QString("center"));
    QVERIFY2(alignments.last()[3].toBool(),
             qPrintable(alignments.last()[4].toString()));
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    auto *centerCmd = commands->get("writer.tableCellVertCenter");
    QVERIFY(centerCmd && !centerCmd->checked && !centerCmd->stateObserved &&
            centerCmd->value.isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    int savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(centered));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // 2. Undo / Redo / Reopen cycle.
    from = results.size();
    session->command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:Undo", from), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(undone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    from = results.size();
    session->command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:Redo", from), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(redone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(reopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // 3. Keyboard F6 -> Right -> Return on tool-writer.tableCellVertBottom;
    // focus stays on button until Escape restores document focus.
    auto *bottomBtn = findItem("tool-writer.tableCellVertBottom");
    QVERIFY(bottomBtn && bottomBtn->isVisible() && bottomBtn->isEnabled());
    focusTableToolbarButton("tool-writer.tableCellVertBottom");
    alignBefore = alignments.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(), alignBefore + 1, 10000);
    QCOMPARE(alignments.last()[2].toString(), QString("bottom"));
    QVERIFY2(alignments.last()[3].toBool(),
             qPrintable(alignments.last()[4].toString()));
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable(),
                             10000);
    QTRY_VERIFY(bottomBtn->hasActiveFocus());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(bottom));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());

    // 4. Independent ODF oracle for direct / Undo / Redo / Reopen / Bottom.
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                  "--vertical-alignment", fixture, baseline, centered, undone,
                  redone, reopened, bottom});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());

    // 5. Rejected / unchanged click surfaces documentErrorNotice without
    // sticking dirty or blocking subsequent vertical alignment.
#ifdef Q_OS_UNIX
    const auto pid = pid_t(session->engineProcessId());
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([&] { ::kill(pid, SIGCONT); });
    session->command(".uno:SelectAll");
    alignBefore = alignments.size();
    pressRenderedButton(findItem("tool-writer.tableCellVertTop"));
    QVERIFY(session->tableCellVerticalAlignmentPending());
    QVERIFY(::kill(pid, SIGCONT) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(), alignBefore + 1, 10000);
    QVERIFY(!alignments.last()[3].toBool() &&
            !alignments.last()[4].toString().isEmpty());
    QTRY_VERIFY(!session->dirty());
    auto *errorNotice = findItem("documentErrorNotice");
    QVERIFY(errorNotice);
    QTRY_VERIFY(errorNotice->isVisible() && !session->error().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    capturePng("table-toolbar-cellvert-error-notice");
    // Re-enter cell and confirm subsequent toolbar vertical alignment works.
    session->open(QUrl::fromLocalFile(bottom), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable(),
                             10000);
    alignBefore = alignments.size();
    pressRenderedButton(findItem("tool-writer.tableCellVertTop"));
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(), alignBefore + 1, 10000);
    QCOMPARE(alignments.last()[2].toString(), QString("top"));
    QVERIFY2(alignments.last()[3].toBool(),
             qPrintable(alignments.last()[4].toString()));
    QVERIFY(session->error().isEmpty());
#endif

    // 6. Readonly document disables all 5 newly surfaced buttons with zero
    // mutation and unchanged file bytes.
    const auto readonly = prefix + "-readonly.odt";
    QProcess roCopy;
    roCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                  "--readonly-copy", baseline, readonly});
    QVERIFY(roCopy.waitForFinished(10000) && roCopy.exitCode() == 0);
    const auto roBytes = readBytes(readonly);
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    auto *dock = findItem("classicBottomDock");
    QTRY_VERIFY(dock && dock->isVisible());
    for (const auto *id : {"writer.tableCellVertTop",
                           "writer.tableCellVertCenter",
                           "writer.tableCellVertBottom",
                           "writer.insertTableCaption", "writer.tableSort"}) {
      auto *btn = findItem(QStringLiteral("tool-") + id);
      QVERIFY2(btn && btn->isVisible() && !btn->isEnabled(), id);
      QVERIFY(!commands->trigger(id));
    }
    QVERIFY(!session->dirty());
    QCOMPARE(readBytes(readonly), roBytes);
  }

  void classicTableToolbarCaptionAndSortWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    auto *chrome = findItem("classicChrome");
    auto *captionDialog = window->findChild<QObject *>("tableCaptionDialog");
    auto *sortDialog = window->findChild<QObject *>("sortDialog");
    auto *splitTableDialog = window->findChild<QObject *>("splitTableDialog");
    auto *styleCreationDialog =
        window->findChild<QObject *>("paragraphStyleCreationDialog");
    auto *styleDeletionDialog =
        window->findChild<QObject *>("paragraphStyleDeletionDialog");
    QVERIFY(chrome && captionDialog && sortDialog && splitTableDialog &&
            styleCreationDialog && styleDeletionDialog);
    const auto initialTableVisibility =
        chrome->property("tableToolbarVisibility");
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(captionDialog, "close");
      QMetaObject::invokeMethod(sortDialog, "close");
      QMetaObject::invokeMethod(splitTableDialog, "close");
      QMetaObject::invokeMethod(styleCreationDialog, "close");
      QMetaObject::invokeMethod(styleDeletionDialog, "close");
      if (auto *menu = window->findChild<QObject *>("classicReferenceMenu"))
        QMetaObject::invokeMethod(menu, "close");
      chrome->setProperty("tableToolbarVisibility", initialTableVisibility);
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy captionDone(session.get(),
                           &lm::DocumentSession::tableCaptionFinished);
    QSignalSpy sortPrepared(session.get(),
                            &lm::DocumentSession::sortSelectionPrepared);
    QSignalSpy sortDone(session.get(),
                        &lm::DocumentSession::sortSelectionFinished);
    auto *document = findItem("documentView");
    QVERIFY(document);

    // 1. Caption via Table toolbar (keyboard open/cancel + mouse submit + ODF
    // Undo/Redo/Save/Reopen oracle).
    const auto capPrefix = work.path() + "/toolbar-caption";
    const auto capBase = capPrefix + "-baseline.odt";
    const auto capApplied = capPrefix + "-applied.odt";
    const auto capUndone = capPrefix + "-undone.odt";
    const auto capRedone = capPrefix + "-redone.odt";
    const auto capReopened = capPrefix + "-reopened.odt";
    createSampleTableDoc("mixed script formatting.odt", capBase, 2, 2,
                         {"C1", "C2"}, results, saved);
    session->open(QUrl::fromLocalFile(capBase), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    auto from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCaptionAvailable(), 10000);

    focusTableToolbarButton("tool-writer.insertTableCaption");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(captionDialog->property("visible").toBool());
    QCOMPARE(captionDialog->property("target").toString(), QString("table"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!captionDialog->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    pressRenderedButton(findItem("tool-writer.insertTableCaption"));
    QTRY_VERIFY(captionDialog->property("visible").toBool());
    auto *captionText = findItem("tableCaptionText");
    auto *captionAccept = findItem("tableCaptionAccept");
    QVERIFY(captionText && captionAccept);
    QTRY_VERIFY(captionText->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QString::fromUtf8("Example caption 中文"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY(captionAccept->isEnabled());
    int capBefore = captionDone.size();
    pressRenderedButton(captionAccept);
    QTRY_COMPARE_WITH_TIMEOUT(captionDone.size(), capBefore + 1, 15000);
    QVERIFY2(captionDone.last()[4].toBool(),
             qPrintable(captionDone.last()[5].toString()));
    QTRY_VERIFY(!captionDialog->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    int savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(capApplied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    from = results.size();
    session->command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:Undo", from), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(capUndone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    from = results.size();
    session->command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:Redo", from), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(capRedone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    session->open(QUrl::fromLocalFile(capRedone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(capReopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_caption.py"),
                    capBase, capApplied, capUndone, capRedone, capReopened});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    }

    // 2. Manual View > Toolbars > Table outside table with image selected
    // enables Caption (SwView parity, captionTarget == "image").
    const auto imgDoc = work.path() + "/toolbar-image-caption.odt";
    const auto png = work.path() + "/toolbar-image.png";
    const auto mixedFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir()
            .filePath("mixed script formatting.odt");
    QVERIFY(QFile::copy(mixedFixture, imgDoc));
    QImage sampleImg(200, 100, QImage::Format_ARGB32);
    sampleImg.fill(QColor(26, 115, 232));
    QVERIFY(sampleImg.save(png, "PNG"));
    session->open(QUrl::fromLocalFile(imgDoc), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
    QTRY_VERIFY_WITH_TIMEOUT(
        session->surroundingText() == QStringLiteral("Beta 字体测试。") &&
            session->cursorPosition() == session->surroundingText().size() &&
            session->imageInsertionAvailable(),
        10000);
    from = results.size();
    QVERIFY(
        session->insertImage(QUrl::fromLocalFile(png), session->documentEpoch()));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:InsertGraphic", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->imageCaptionAvailable(), 15000);
    auto *dock = findItem("classicBottomDock");
    QVERIFY(dock && !dock->isVisible());
    // Manually show Table toolbar via View > Toolbars > Table.
    pressRenderedButton(findItem("classic-menu-2"));
    QQuickItem *toolbarsMenu = nullptr;
    QTRY_VERIFY((toolbarsMenu =
                     findItem("classic-menu-entry-.uno:AvailableToolbars")) &&
                toolbarsMenu->isVisible());
    pressRenderedButton(toolbarsMenu);
    QQuickItem *tableToolbarToggle = nullptr;
    QTRY_VERIFY((tableToolbarToggle =
                     findItem("classic-menu-entry-toolbar-table")) &&
                tableToolbarToggle->isVisible());
    pressRenderedButton(tableToolbarToggle);
    QTRY_VERIFY(dock->isVisible());
    auto *captionBtn = findItem("tool-writer.insertTableCaption");
    QVERIFY(captionBtn && captionBtn->isVisible() && captionBtn->isEnabled());
    QCOMPARE(session->captionTarget(), QString("image"));
    QVERIFY(!findItem("tool-writer.tableCellVertTop")->isEnabled());
    QVERIFY(!findItem("tool-writer.tableSort")->isEnabled());
    pressRenderedButton(captionBtn);
    QTRY_VERIFY(captionDialog->property("visible").toBool());
    QCOMPARE(captionDialog->property("target").toString(), QString("image"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!captionDialog->property("visible").toBool());
    chrome->setProperty("tableToolbarVisibility", initialTableVisibility);

    // 3. Sort via Table toolbar (disabled on collapsed cell -> click
    // SelectTable -> Sort enables -> descending sort -> Undo/Redo/Save/Reopen).
    const auto sortPrefix = work.path() + "/toolbar-sort";
    const auto sortBase = sortPrefix + "-baseline.odt";
    const auto sortApplied = sortPrefix + "-applied.odt";
    const auto sortUndone = sortPrefix + "-undone.odt";
    const auto sortRedone = sortPrefix + "-redone.odt";
    const auto sortReopened = sortPrefix + "-reopened.odt";
    createSampleTableDoc("mixed script formatting.odt", sortBase, 3, 2,
                         {"Zulu", "3", "Alpha", "1", "Mike", "2"}, results,
                         saved);
    session->open(QUrl::fromLocalFile(sortBase), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSelectionAvailable(), 10000);
    auto *sortBtn = findItem("tool-writer.tableSort");
    auto *selectTableBtn = findItem("tool-writer.tableSelectTable");
    QVERIFY(sortBtn && selectTableBtn);
    QVERIFY(sortBtn->isVisible() && !sortBtn->isEnabled());
    QVERIFY(selectTableBtn->isVisible() && selectTableBtn->isEnabled());
    from = results.size();
    pressRenderedButton(selectTableBtn);
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:SelectTable", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSortAvailable() &&
                                 sortBtn->isEnabled(),
                             10000);
    int prepBefore = sortPrepared.size();
    pressRenderedButton(sortBtn);
    QTRY_COMPARE_WITH_TIMEOUT(sortPrepared.size(), prepBefore + 1, 10000);
    QVERIFY2(sortPrepared.last()[4].toBool(),
             qPrintable(sortPrepared.last()[5].toString()));
    QTRY_VERIFY(sortDialog->property("visible").toBool());
    QCOMPARE(sortDialog->property("mode").toString(), QString("table"));
    pressRenderedButton(findItem("sortDescending"));
    int sortBefore = sortDone.size();
    pressRenderedButton(findItem("sortAccept"));
    QTRY_COMPARE_WITH_TIMEOUT(sortDone.size(), sortBefore + 1, 15000);
    QVERIFY(sortDone.last()[4].toBool());
    QVERIFY2(sortDone.last()[5].toBool(),
             qPrintable(sortDone.last()[6].toString()));
    QTRY_VERIFY(!sortDialog->property("visible").toBool());
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(sortApplied));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    from = results.size();
    session->command(".uno:Undo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:Undo", from), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(sortUndone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    from = results.size();
    session->command(".uno:Redo");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:Redo", from), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(sortRedone));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    session->open(QUrl::fromLocalFile(sortRedone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QTRY_COMPARE_WITH_TIMEOUT(session->pendingTileCount(), 0, 10000);
    savedBefore = saved.size();
    session->save(QUrl::fromLocalFile(sortReopened));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), savedBefore + 1, 30000);
    QVERIFY(saved.last()[0].toBool());
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_sort.py"),
                    "--mode", "table", "--descending", sortBase, sortApplied,
                    sortUndone, sortRedone, sortReopened});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    }

    // 4. Modal-guard parity: with splitTableDialog,
    // paragraphStyleCreationDialog, or paragraphStyleDeletionDialog open,
    // Caption and Sort MUST NOT open.
    const auto splitFixture =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir()
            .filePath("table split validation.odt");
    const auto splitCopy = work.path() + "/toolbar-modal-guard.odt";
    QVERIFY(QFile::copy(splitFixture, splitCopy));
    session->open(QUrl::fromLocalFile(splitCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(), QStringLiteral("H1"),
                              10000);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(), QStringLiteral("R1C1"),
                              10000);
    QTest::keyClick(window, Qt::Key_Down);
    QTRY_COMPARE_WITH_TIMEOUT(session->surroundingText(),
                              QStringLiteral("R2C1 中文"), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->splitTableAvailable() &&
                                 session->tableCaptionAvailable(),
                             10000);
    // Guard against splitTableOpen.
    pressRenderedButton(findItem("tool-writer.tableSplitTable"));
    QTRY_VERIFY(splitTableDialog->property("visible").toBool());
    QVERIFY(commands->trigger("writer.insertTableCaption"));
    QTest::qWait(40);
    QVERIFY(!captionDialog->property("visible").toBool());
    QMetaObject::invokeMethod(splitTableDialog, "close");
    QTRY_VERIFY(!splitTableDialog->property("visible").toBool());

    // Guard against paragraphStyleCreationOpen for Caption.
    QVERIFY(QMetaObject::invokeMethod(styleCreationDialog, "open"));
    QTRY_VERIFY(styleCreationDialog->property("visible").toBool());
    QVERIFY(commands->trigger("writer.insertTableCaption"));
    QTest::qWait(40);
    QVERIFY(!captionDialog->property("visible").toBool());
    QMetaObject::invokeMethod(styleCreationDialog, "close");
    QTRY_VERIFY(!styleCreationDialog->property("visible").toBool());

    // Guard against paragraphStyleDeletionOpen for Caption.
    QVERIFY(QMetaObject::invokeMethod(styleDeletionDialog, "open"));
    QTRY_VERIFY(styleDeletionDialog->property("visible").toBool());
    QVERIFY(commands->trigger("writer.insertTableCaption"));
    QTest::qWait(40);
    QVERIFY(!captionDialog->property("visible").toBool());
    QMetaObject::invokeMethod(styleDeletionDialog, "close");
    QTRY_VERIFY(!styleDeletionDialog->property("visible").toBool());

    // Select table so writer.tableSort is enabled, then verify
    // splitTableOpen, paragraphStyleCreationOpen, and
    // paragraphStyleDeletionOpen all block requestSort("table").
    from = results.size();
    pressRenderedButton(findItem("tool-writer.tableSelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:SelectTable", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSortAvailable(), 10000);
    QVERIFY(QMetaObject::invokeMethod(splitTableDialog, "open"));
    QTRY_VERIFY(splitTableDialog->property("visible").toBool());
    prepBefore = sortPrepared.size();
    QVERIFY(commands->trigger("writer.tableSort"));
    QTest::qWait(60);
    QCOMPARE(sortPrepared.size(), prepBefore);
    QVERIFY(!sortDialog->property("visible").toBool());
    QMetaObject::invokeMethod(splitTableDialog, "close");
    QTRY_VERIFY(!splitTableDialog->property("visible").toBool());

    QVERIFY(QMetaObject::invokeMethod(styleCreationDialog, "open"));
    QTRY_VERIFY(styleCreationDialog->property("visible").toBool());
    prepBefore = sortPrepared.size();
    QVERIFY(commands->trigger("writer.tableSort"));
    QTest::qWait(60);
    QCOMPARE(sortPrepared.size(), prepBefore);
    QVERIFY(!sortDialog->property("visible").toBool());
    QMetaObject::invokeMethod(styleCreationDialog, "close");
    QTRY_VERIFY(!styleCreationDialog->property("visible").toBool());

    QVERIFY(QMetaObject::invokeMethod(styleDeletionDialog, "open"));
    QTRY_VERIFY(styleDeletionDialog->property("visible").toBool());
    prepBefore = sortPrepared.size();
    QVERIFY(commands->trigger("writer.tableSort"));
    QTest::qWait(60);
    QCOMPARE(sortPrepared.size(), prepBefore);
    QVERIFY(!sortDialog->property("visible").toBool());
    QMetaObject::invokeMethod(styleDeletionDialog, "close");
    QTRY_VERIFY(!styleDeletionDialog->property("visible").toBool());
  }

  void classicTableToolbarOverflowAndEpochFence() {
    configure(0, 1, false, false, "en");
    window->resize(800, 900);
    auto *chrome = findItem("classicChrome");
    auto *menu = window->findChild<QObject *>("classicReferenceMenu");
    auto *captionDialog = window->findChild<QObject *>("tableCaptionDialog");
    auto *sortDialog = window->findChild<QObject *>("sortDialog");
    QVERIFY(chrome && menu && captionDialog && sortDialog);
    auto cleanup = qScopeGuard([&] {
      if (menu->property("visible").toBool())
        QMetaObject::invokeMethod(menu, "close");
      QMetaObject::invokeMethod(captionDialog, "close");
      QMetaObject::invokeMethod(sortDialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy alignments(
        session.get(),
        &lm::DocumentSession::tableCellVerticalAlignmentFinished);
    QSignalSpy sortPrepared(session.get(),
                            &lm::DocumentSession::sortSelectionPrepared);
    const auto docA = work.path() + "/overflow-a.odt";
    const auto docB = work.path() + "/overflow-b.odt";
    createSampleTableDoc("mixed script formatting.odt", docA, 2, 2,
                         {"OV1", "OV2"}, results, saved);
    QVERIFY(QFile::copy(docA, docB));

    auto openAndEnterTable = [&](const QString &path) {
      const auto paintedBefore = session->paintedTiles();
      session->open(QUrl::fromLocalFile(path), true);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      auto *document = findItem("documentView");
      QVERIFY(document);
      document->forceActiveFocus();
      auto from = results.size();
      session->command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                               10000);
      QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable() &&
                                   session->tableCaptionAvailable(),
                               10000);
      waitForPaintedTiles(paintedBefore);
    };

    openAndEnterTable(docA);

    // 1. Standard density (1) at 800x900 clips Caption/Sort/Table Properties.
    auto *overflow = findItem("classicTableOverflow");
    QTRY_VERIFY(overflow && overflow->isVisible());
    pressRenderedButton(overflow);
    QTRY_VERIFY(menu->property("opened").toBool());
    auto *capEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.insertTableCaption");
    auto *sortEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.tableSort");
    auto *propsEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.tableProperties");
    QVERIFY(capEntry && sortEntry && propsEntry);
    auto *capA11y = QAccessible::queryAccessibleInterface(capEntry);
    auto *sortA11y = QAccessible::queryAccessibleInterface(sortEntry);
    QVERIFY(capA11y && sortA11y);
    QCOMPARE(capA11y->text(QAccessible::Name), QString("Caption..."));
    QCOMPARE(sortA11y->text(QAccessible::Name), QString("Sort..."));
    QVERIFY(!capA11y->state().checkable && !sortA11y->state().checkable);
    capturePng("table-toolbar-overflow-standard-en");
    QMetaObject::invokeMethod(menu, "close");
    QTRY_VERIFY(!menu->property("visible").toBool());

    // 2. Touch density (2) at 800x900 clips CellVert* + Caption + Sort +
    // Properties; verify zh_CN labels, A11y description, and real activation.
    configure(0, 2, false, false, "zh");
    QTest::qWait(30);
    QTRY_VERIFY(overflow->isVisible());
    pressRenderedButton(overflow);
    QTRY_VERIFY(menu->property("opened").toBool());
    auto *topEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.tableCellVertTop");
    auto *centerEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.tableCellVertCenter");
    auto *bottomEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.tableCellVertBottom");
    capEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.insertTableCaption");
    sortEntry = findOverflowMenuEntry("classic-menu-entry-writer.tableSort");
    QVERIFY(topEntry && centerEntry && bottomEntry && capEntry && sortEntry);
    const QString zhDesc = QString::fromUtf8(
        "应用 Writer 官方单元格垂直对齐操作；当前选中状态不可用");
    QCOMPARE(QAccessible::queryAccessibleInterface(topEntry)->text(
                 QAccessible::Name),
             QString::fromUtf8("向上对齐"));
    QCOMPARE(QAccessible::queryAccessibleInterface(centerEntry)
                 ->text(QAccessible::Name),
             QString::fromUtf8("垂直居中"));
    QCOMPARE(QAccessible::queryAccessibleInterface(bottomEntry)
                 ->text(QAccessible::Name),
             QString::fromUtf8("向下对齐"));
    QCOMPARE(QAccessible::queryAccessibleInterface(capEntry)->text(
                 QAccessible::Name),
             QString::fromUtf8("题注..."));
    QCOMPARE(QAccessible::queryAccessibleInterface(sortEntry)->text(
                 QAccessible::Name),
             QString::fromUtf8("排序..."));
    for (auto *entry : {topEntry, centerEntry, bottomEntry}) {
      auto *a11y = QAccessible::queryAccessibleInterface(entry);
      QVERIFY(a11y && !a11y->state().checkable && !a11y->state().checked);
      QCOMPARE(a11y->text(QAccessible::Description), zhDesc);
    }
    capturePng("table-toolbar-overflow-touch-zh");

    // Real activation from overflow menu applies CellVertCenter.
    centerEntry =
        findOverflowMenuEntry("classic-menu-entry-writer.tableCellVertCenter");
    QVERIFY(centerEntry && centerEntry->isEnabled());
    int alignBefore = alignments.size();
    pressRenderedButton(centerEntry);
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(), alignBefore + 1, 10000);
    QCOMPARE(alignments.last()[2].toString(), QString("center"));
    QVERIFY2(alignments.last()[3].toBool(),
             qPrintable(alignments.last()[4].toString()));
    QTRY_VERIFY(findItem("documentView")->hasActiveFocus());

    // 3. Epoch fence before afterMenuClose suppresses stale dispatch for
    // writer.tableCellVertBottom, writer.insertTableCaption, and
    // writer.tableSort.
    auto verifyEpochFence = [&](const QString &entryObjectName,
                                bool selectWholeTable) {
      openAndEnterTable(docA);
      if (selectWholeTable) {
        auto from = results.size();
        pressRenderedButton(findItem("tool-writer.tableSelectTable"));
        QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:SelectTable", from),
                                 10000);
        QTRY_VERIFY_WITH_TIMEOUT(session->tableSortAvailable(), 10000);
      }
      QTRY_VERIFY(overflow->isVisible());
      pressRenderedButton(overflow);
      QTRY_VERIFY(menu->property("opened").toBool());
      auto *entry = findOverflowMenuEntry(entryObjectName);
      QVERIFY2(entry && entry->isEnabled(), qPrintable(entryObjectName));
      const auto epochBefore = session->documentEpoch();
      const int alignCount = alignments.size();
      const int sortPrepCount = sortPrepared.size();
      QVERIFY(QMetaObject::invokeMethod(
          chrome, "activate", Q_ARG(QVariant, entry->property("modelData"))));
      session->open(QUrl::fromLocalFile(docB), true);
      QTRY_VERIFY_WITH_TIMEOUT(
          session->ready() && session->documentEpoch() != epochBefore, 20000);
      QTest::qWait(80);
      QCOMPARE(alignments.size(), alignCount);
      QCOMPARE(sortPrepared.size(), sortPrepCount);
      QVERIFY(!captionDialog->property("visible").toBool());
      QVERIFY(!sortDialog->property("visible").toBool());
      QVERIFY(!session->dirty());
    };
    verifyEpochFence("classic-menu-entry-writer.tableCellVertBottom", false);
    verifyEpochFence("classic-menu-entry-writer.insertTableCaption", false);
    verifyEpochFence("classic-menu-entry-writer.tableSort", true);
  }

  void classicTableToolbarPrivateWaylandWorkflow() {
    QVERIFY2(QGuiApplication::platformName().contains("wayland"),
             qPrintable(QGuiApplication::platformName()));
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    auto *captionDialog = window->findChild<QObject *>("tableCaptionDialog");
    auto *sortDialog = window->findChild<QObject *>("sortDialog");
    QVERIFY(captionDialog && sortDialog);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(captionDialog, "close");
      QMetaObject::invokeMethod(sortDialog, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy alignments(
        session.get(),
        &lm::DocumentSession::tableCellVerticalAlignmentFinished);
    QSignalSpy captionDone(session.get(),
                           &lm::DocumentSession::tableCaptionFinished);
    QSignalSpy sortPrepared(session.get(),
                            &lm::DocumentSession::sortSelectionPrepared);
    QSignalSpy sortDone(session.get(),
                        &lm::DocumentSession::sortSelectionFinished);
    const auto docPath = work.path() + "/wayland-table.odt";
    createSampleTableDoc("mixed script formatting.odt", docPath, 3, 2,
                         {"Zulu", "3", "Alpha", "1", "Mike", "2"}, results,
                         saved);
    auto paintedBefore = session->paintedTiles();
    session->open(QUrl::fromLocalFile(docPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    auto *document = findItem("documentView");
    QVERIFY(document);
    document->forceActiveFocus();
    auto from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable() &&
                                 session->tableCaptionAvailable() &&
                                 session->tableSelectionAvailable(),
                             10000);
    auto *dock = findItem("classicBottomDock");
    QTRY_VERIFY(dock && dock->isVisible());
    waitForPaintedTiles(paintedBefore);
    capturePng("wayland-table-toolbar-initial");

    // 1. Pointer click CellVertCenter.
    int alignBefore = alignments.size();
    paintedBefore = session->paintedTiles();
    pressRenderedButton(findItem("tool-writer.tableCellVertCenter"));
    QTRY_COMPARE_WITH_TIMEOUT(alignments.size(), alignBefore + 1, 10000);
    QVERIFY2(alignments.last()[3].toBool(),
             qPrintable(alignments.last()[4].toString()));
    QTRY_VERIFY(document->hasActiveFocus());
    waitForPaintedTiles(paintedBefore);
    capturePng("wayland-table-toolbar-cellvert");

    // 2. Keyboard InsertCaptionDialog.
    focusTableToolbarButton("tool-writer.insertTableCaption");
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_VERIFY(captionDialog->property("visible").toBool());
    auto *captionText = findItem("tableCaptionText");
    QTRY_VERIFY(captionText && captionText->hasActiveFocus());
    QGuiApplication::clipboard()->setText(QString::fromUtf8("Example caption 中文"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    int capBefore = captionDone.size();
    paintedBefore = session->paintedTiles();
    pressRenderedButton(findItem("tableCaptionAccept"));
    QTRY_COMPARE_WITH_TIMEOUT(captionDone.size(), capBefore + 1, 15000);
    QVERIFY2(captionDone.last()[4].toBool(),
             qPrintable(captionDone.last()[5].toString()));
    QTRY_VERIFY(!captionDialog->property("visible").toBool());
    // Settle post-caption table context so the capture shows both the inserted
    // caption above the table and the settled bottom Table toolbar state.
    if (!session->tableCellVerticalAlignmentAvailable() ||
        !session->tableCaptionAvailable() ||
        !session->tableSelectionAvailable()) {
      from = results.size();
      session->command(".uno:GoToStartOfDoc");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:GoToStartOfDoc", from),
                               10000);
      from = results.size();
      session->command(".uno:JumpToNextTable");
      QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                               10000);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->tableCellVerticalAlignmentAvailable() &&
                                 session->tableCaptionAvailable() &&
                                 session->tableSelectionAvailable(),
                             10000);
    for (const auto *id : {"writer.tableCellVertTop",
                           "writer.tableCellVertCenter",
                           "writer.tableCellVertBottom",
                           "writer.insertTableCaption"}) {
      auto *btn = findItem(QStringLiteral("tool-") + id);
      QVERIFY2(btn && btn->isVisible() && btn->isEnabled(), id);
    }
    waitForPaintedTiles(paintedBefore);
    capturePng("wayland-table-toolbar-caption");

    // 3. Pointer SelectTable -> TableSort descending.
    from = results.size();
    pressRenderedButton(findItem("tool-writer.tableSelectTable"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:SelectTable", from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSortAvailable(), 10000);
    int prepBefore = sortPrepared.size();
    pressRenderedButton(findItem("tool-writer.tableSort"));
    QTRY_COMPARE_WITH_TIMEOUT(sortPrepared.size(), prepBefore + 1, 10000);
    QVERIFY2(sortPrepared.last()[4].toBool(),
             qPrintable(sortPrepared.last()[5].toString()));
    QTRY_VERIFY(sortDialog->property("visible").toBool());
    pressRenderedButton(findItem("sortDescending"));
    int sortBefore = sortDone.size();
    paintedBefore = session->paintedTiles();
    pressRenderedButton(findItem("sortAccept"));
    QTRY_COMPARE_WITH_TIMEOUT(sortDone.size(), sortBefore + 1, 15000);
    QVERIFY(sortDone.last()[4].toBool());
    QVERIFY2(sortDone.last()[5].toBool(),
             qPrintable(sortDone.last()[6].toString()));
    QTRY_VERIFY(!sortDialog->property("visible").toBool());
    waitForPaintedTiles(paintedBefore);
    capturePng("wayland-table-toolbar-sorted");

    // 4. Readonly verification in real Wayland session.
    const auto readonly = work.path() + "/wayland-readonly.odt";
    QProcess roCopy;
    roCopy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                  "--readonly-copy", docPath, readonly});
    QVERIFY(roCopy.waitForFinished(10000) && roCopy.exitCode() == 0);
    const auto roBytes = readBytes(readonly);
    paintedBefore = session->paintedTiles();
    session->open(QUrl::fromLocalFile(readonly), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    from = results.size();
    session->command(".uno:JumpToNextTable");
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, ".uno:JumpToNextTable", from),
                             10000);
    QTRY_VERIFY(dock->isVisible());
    for (const auto *id : {"writer.tableCellVertTop",
                           "writer.tableCellVertCenter",
                           "writer.tableCellVertBottom",
                           "writer.insertTableCaption", "writer.tableSort"}) {
      auto *btn = findItem(QStringLiteral("tool-") + id);
      QVERIFY2(btn && btn->isVisible() && !btn->isEnabled(), id);
    }
    QVERIFY(!session->dirty());
    QCOMPARE(readBytes(readonly), roBytes);
    waitForPaintedTiles(paintedBefore);
    capturePng("wayland-table-toolbar-readonly");
    QVERIFY(capturedFiles.size() >= 5);
  }

  void classicTableDistributeRowsWorkflow() {
    configure(0, 0, false, false, "en");
    window->resize(1280, 800);
    auto *chrome = findItem("classicChrome");
    auto *document = findItem("documentView");
    auto *menuPopup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascadePopup = window->findChild<QObject *>("classicCascadeMenu");
    auto *palette = window->findChild<QObject *>("commandPalette");
    auto *errorNotice = findItem("documentErrorNotice");
    QVERIFY(chrome && document && menuPopup && cascadePopup && palette &&
            errorNotice);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(cascadePopup, "close");
      QMetaObject::invokeMethod(menuPopup, "close");
      QMetaObject::invokeMethod(palette, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1280, 800);
    });

    const QDir fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const QString naturalFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows.odt"));
    const QString explicitFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows explicit.odt"));
    const QString oneRowFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows one-row.odt"));
    const QString readonlyFixture =
        fixtureDir.filePath(QStringLiteral("readonly table distribute rows.odt"));
    const QString protectedFixture =
        fixtureDir.filePath(QStringLiteral("protected table distribute rows.odt"));
    for (const QString &f : {naturalFixture, explicitFixture, oneRowFixture,
                             readonlyFixture, protectedFixture})
      QVERIFY2(QFileInfo(f).isFile(), qPrintable(f));

    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    QSignalSpy distDone(session.get(),
                        &lm::DocumentSession::tableDistributeRowsFinished);
    QSignalSpy tableSelected(session.get(),
                             &lm::DocumentSession::tableSelectionFinished);

    const auto closeMenus = [&]() {
      if (cascadePopup->property("visible").toBool())
        QMetaObject::invokeMethod(cascadePopup, "close");
      if (menuPopup->property("visible").toBool())
        QMetaObject::invokeMethod(menuPopup, "close");
      if (palette->property("visible").toBool())
        QMetaObject::invokeMethod(palette, "close");
      QTRY_VERIFY(!cascadePopup->property("visible").toBool() &&
                  !menuPopup->property("visible").toBool() &&
                  !palette->property("visible").toBool());
    };
    const auto openTableMenu = [&]() {
      closeMenus();
      auto *top = findItem("classic-menu-6");
      QVERIFY(top && top->isVisible());
      pressRenderedButton(top);
      QTRY_VERIFY(menuPopup->property("visible").toBool());
    };
    const auto openTableSizeMenu = [&]() {
      openTableMenu();
      QQuickItem *sizeEntry = nullptr;
      QTRY_VERIFY((sizeEntry =
                       findItem("classic-menu-entry-.uno:TableAutoFitMenu")) &&
                  sizeEntry->isVisible() && sizeEntry->isEnabled());
      pressRenderedButton(sizeEntry);
      QTRY_VERIFY(cascadePopup->property("visible").toBool());
    };
    const auto enterTable = [&]() {
      document->forceActiveFocus();
      const int from = results.size();
      session->command(QStringLiteral(".uno:JumpToNextTable"));
      QTRY_VERIFY_WITH_TIMEOUT(
          receipt(results, QStringLiteral(".uno:JumpToNextTable"), from), 10000);
      QTRY_VERIFY_WITH_TIMEOUT(session->tableContextGeneration() > 0 &&
                                   session->tableSelectionAvailable(),
                               10000);
    };
    const auto selectWholeTable = [&]() {
      const int selFrom = tableSelected.size();
      QVERIFY(session->selectTableSelection(QStringLiteral(".uno:SelectTable"),
                                            session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(tableSelected.size(), selFrom + 1, 10000);
      QVERIFY2(tableSelected.last()[1].toBool(),
               qPrintable(tableSelected.last()[2].toString()));
    };
    const auto saveFile = [&](const QString &path) {
      const int n = saved.size();
      session->save(QUrl::fromLocalFile(path));
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), n + 1, 10000);
      QVERIFY(saved.last()[0].toBool());
    };

    // Action-only CommandRegistry & absence of PARKED commands.
    auto *distCmd = commands->get(QStringLiteral("writer.tableDistributeRows"));
    QVERIFY(distCmd);
    QCOMPARE(distCmd->uno, QStringLiteral(".uno:DistributeRows"));
    QVERIFY(!distCmd->checkable && !distCmd->checked &&
            !distCmd->stateObserved && distCmd->value.isEmpty());
    QVERIFY(!commands->get(QStringLiteral("writer.tableDistributeColumns")));
    QVERIFY(!commands->get(QStringLiteral("writer.tableMergeTable")));

    const QString docA = work.path() + QStringLiteral("/dist-rows-a.odt");
    const QString baseline = work.path() + QStringLiteral("/dist-rows-base.odt");
    const QString applied = work.path() + QStringLiteral("/dist-rows-app.odt");
    const QString undone = work.path() + QStringLiteral("/dist-rows-undo.odt");
    const QString redone = work.path() + QStringLiteral("/dist-rows-redo.odt");
    const QString reopened = work.path() + QStringLiteral("/dist-rows-reop.odt");
    const QString docB = work.path() + QStringLiteral("/dist-rows-b.odt");
    QVERIFY(QFile::copy(naturalFixture, docA));
    QVERIFY(QFile::copy(naturalFixture, docB));

    session->open(QUrl::fromLocalFile(docA), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    saveFile(baseline);

    // 1. Outside table: Distribute Rows Evenly disabled; PARKED MergeTable &
    //    DistributeColumns visible and disabled.
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    openTableMenu();
    auto *mergeEntry = findItem("classic-menu-entry-.uno:MergeTable");
    QVERIFY(mergeEntry && mergeEntry->isVisible() && !mergeEntry->isEnabled());
    auto *mergeA11y = QAccessible::queryAccessibleInterface(mergeEntry);
    QVERIFY(mergeA11y &&
            mergeA11y->text(QAccessible::Name).contains("not implemented"));
    openTableSizeMenu();
    auto *distEntry =
        findItem("classic-menu-entry-writer.tableDistributeRows");
    auto *distColEntry = findItem("classic-menu-entry-.uno:DistributeColumns");
    QVERIFY(distEntry && distEntry->isVisible() && !distEntry->isEnabled());
    QVERIFY(distColEntry && distColEntry->isVisible() &&
            !distColEntry->isEnabled());
    auto *distColA11y = QAccessible::queryAccessibleInterface(distColEntry);
    QVERIFY(distColA11y &&
            distColA11y->text(QAccessible::Name).contains("not implemented"));
    closeMenus();

    // 2. Inside table collapsed cell: disabled in menu & Command Palette.
    enterTable();
    openTableSizeMenu();
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    QVERIFY(distEntry && distEntry->isVisible() && !distEntry->isEnabled());
    closeMenus();

    // Command Palette collapsed -> disabled; PARKED commands have 0 matches.
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(palette->property("visible").toBool());
    auto *paletteField = findItem("paletteSearch");
    QVERIFY(paletteField);
    QTRY_VERIFY(paletteField->hasActiveFocus());
    search->setQuery(QStringLiteral("Distribute Columns"));
    QCOMPARE(search->rowCount(), 0);
    search->setQuery(QStringLiteral("Merge Table"));
    QCOMPARE(search->rowCount(), 0);
    search->setQuery(QStringLiteral("Distribute Rows Evenly"));
    QCOMPARE(search->rowCount(), 1);
    QQuickItem *palRow = nullptr;
    QTRY_VERIFY((palRow = findItem("palette-writer.tableDistributeRows")) &&
                palRow->isVisible() && !palRow->isEnabled());
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!palette->property("visible").toBool());

    // 3. SelectTable -> Table > Size > Distribute Rows Evenly enabled,
    //    PARKED DistributeColumns & MergeTable STILL disabled, click applies,
    //    returns focus to document, verifies Undo/Redo/Reopen ODF oracle.
    auto paintedBefore = session->paintedTiles();
    selectWholeTable();
    QTRY_VERIFY_WITH_TIMEOUT(session->tableDistributeRowsAvailable() &&
                                 distCmd->enabled,
                             10000);
    waitForPaintedTiles(paintedBefore);
    openTableMenu();
    mergeEntry = findItem("classic-menu-entry-.uno:MergeTable");
    QVERIFY(mergeEntry && mergeEntry->isVisible() && !mergeEntry->isEnabled());
    openTableSizeMenu();
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    distColEntry = findItem("classic-menu-entry-.uno:DistributeColumns");
    QVERIFY(distEntry && distEntry->isVisible() && distEntry->isEnabled());
    QVERIFY(distColEntry && distColEntry->isVisible() &&
            !distColEntry->isEnabled());
    auto *distA11y = QAccessible::queryAccessibleInterface(distEntry);
    QVERIFY(distA11y && !distA11y->state().checkable &&
            !distA11y->state().checked && !distA11y->state().disabled);
    QCOMPARE(distA11y->text(QAccessible::Name),
             QStringLiteral("Distribute Rows Evenly"));
    QCOMPARE(
        distA11y->text(QAccessible::Description),
        QStringLiteral(
            "Equalizes the height of selected rows in a writable single-level table"));
    capturePng("table-distribute-rows-menu-en");

    int distBefore = distDone.size();
    paintedBefore = session->paintedTiles();
    pressRenderedButton(distEntry);
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), distBefore + 1, 15000);
    QVERIFY2(distDone.last()[2].toBool() && !distDone.last()[3].toBool(),
             qPrintable(distDone.last()[4].toString()));
    QTRY_VERIFY(!menuPopup->property("visible").toBool() &&
                !cascadePopup->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());
    QVERIFY(session->dirty());
    QTRY_VERIFY_WITH_TIMEOUT(
        commands->get(QStringLiteral("edit.undo"))->enabled &&
            !commands->get(QStringLiteral("edit.redo"))->enabled,
        10000);
    waitForPaintedTiles(paintedBefore);
    saveFile(applied);
    int from = results.size();
    session->command(QStringLiteral(".uno:Undo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, QStringLiteral(".uno:Undo"), from),
                             10000);
    saveFile(undone);
    from = results.size();
    session->command(QStringLiteral(".uno:Redo"));
    QTRY_VERIFY_WITH_TIMEOUT(receipt(results, QStringLiteral(".uno:Redo"), from),
                             10000);
    saveFile(redone);
    session->open(QUrl::fromLocalFile(redone), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    saveFile(reopened);
    {
      QProcess oracle;
      oracle.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_distribute_rows.py"),
           QStringLiteral("--lifecycle"), QStringLiteral("--rows"),
           QStringLiteral("0,1,2"), QStringLiteral("--min-twips"),
           QStringLiteral("900"), docA, baseline, applied, undone, redone,
           reopened});
      QVERIFY(oracle.waitForFinished(15000));
      QVERIFY2(oracle.exitCode() == 0,
               (oracle.readAllStandardOutput() + "\n" +
                oracle.readAllStandardError())
                   .constData());
    }

    // 4. Command Palette activation on explicit-height table with Shift+Down
    //    partial 2-row selection via real Qt keyboard input.
    const QString expCopy = work.path() + QStringLiteral("/dist-rows-exp.odt");
    QVERIFY(QFile::copy(explicitFixture, expCopy));
    session->open(QUrl::fromLocalFile(expCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    enterTable();
    document->forceActiveFocus();
    QTRY_VERIFY(document->hasActiveFocus());
    // 4 Shift+Down key presses cross from 4-line cell A1 into Row 2 (R2C1 中文).
    for (int i = 0; i < 4; ++i)
      QTest::keyClick(window, Qt::Key_Down, Qt::ShiftModifier);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableDistributeRowsAvailable(), 10000);
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(palette->property("visible").toBool());
    paletteField = findItem("paletteSearch");
    QVERIFY(paletteField);
    QTRY_VERIFY(paletteField->hasActiveFocus());
    QGuiApplication::clipboard()->setText(
        QStringLiteral("Distribute Rows Evenly"));
    QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);
    QTRY_VERIFY((palRow = findItem("palette-writer.tableDistributeRows")) &&
                palRow->isVisible() && palRow->isEnabled());
    auto *palA11y = QAccessible::queryAccessibleInterface(palRow);
    QVERIFY(palA11y && !palA11y->text(QAccessible::Description).isEmpty());
    distBefore = distDone.size();
    QTest::keyClick(window, Qt::Key_Return);
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), distBefore + 1, 15000);
    QVERIFY2(distDone.last()[2].toBool() && !distDone.last()[3].toBool(),
             qPrintable(distDone.last()[4].toString()));
    QTRY_VERIFY(!palette->property("visible").toBool());
    QTRY_VERIFY(document->hasActiveFocus());

    // 5. 1-row table + SelectTable -> disabled in Table > Size.
    const QString oneRowCopy =
        work.path() + QStringLiteral("/dist-rows-one-row.odt");
    QVERIFY(QFile::copy(oneRowFixture, oneRowCopy));
    session->open(QUrl::fromLocalFile(oneRowCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    enterTable();
    selectWholeTable();
    openTableSizeMenu();
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    QVERIFY(distEntry && distEntry->isVisible() && !distEntry->isEnabled());
    closeMenus();

    // 6. Epoch fence before afterMenuClose suppresses stale dispatch across doc switch.
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    enterTable();
    selectWholeTable();
    QTRY_VERIFY_WITH_TIMEOUT(session->tableDistributeRowsAvailable(), 10000);
    openTableSizeMenu();
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    QVERIFY(distEntry && distEntry->isVisible() && distEntry->isEnabled());
    {
      const quint64 epochBefore = session->documentEpoch();
      const int countBefore = distDone.size();
      QVERIFY(QMetaObject::invokeMethod(
          chrome, "activate", Q_ARG(QVariant, distEntry->property("modelData"))));
      session->open(QUrl::fromLocalFile(docB), true);
      QTRY_VERIFY_WITH_TIMEOUT(
          session->ready() && session->documentEpoch() != epochBefore, 20000);
      QTest::qWait(80);
      QCOMPARE(distDone.size(), countBefore);
      QVERIFY(!session->dirty());
    }

    // 7. zh_CN + Dark theme localization & localized documentErrorNotice on protected cell.
    configure(0, 0, true, false, "zh", 1);
    paintedBefore = session->paintedTiles();
    session->open(QUrl::fromLocalFile(baseline), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    enterTable();
    selectWholeTable();
    QTRY_VERIFY_WITH_TIMEOUT(session->tableDistributeRowsAvailable(), 10000);
    waitForPaintedTiles(paintedBefore);
    openTableMenu();
    auto *sizeEntryZh = findItem("classic-menu-entry-.uno:TableAutoFitMenu");
    QVERIFY(sizeEntryZh && sizeEntryZh->isVisible());
    QCOMPARE(QAccessible::queryAccessibleInterface(sizeEntryZh)
                 ->text(QAccessible::Name),
             QString::fromUtf8("大小"));
    pressRenderedButton(sizeEntryZh);
    QTRY_VERIFY(cascadePopup->property("visible").toBool());
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    QVERIFY(distEntry && distEntry->isVisible() && distEntry->isEnabled());
    auto *distZhA11y = QAccessible::queryAccessibleInterface(distEntry);
    QVERIFY(distZhA11y && !distZhA11y->state().checkable &&
            !distZhA11y->state().checked);
    QCOMPARE(distZhA11y->text(QAccessible::Name),
             QString::fromUtf8("平均分布各行"));
    QCOMPARE(distZhA11y->text(QAccessible::Description),
             QString::fromUtf8("平均分配可写单层表格中所选行的行高"));
    capturePng("table-distribute-rows-menu-dark-zh");
    closeMenus();

    // Command Palette in zh_CN displays Chinese official label & description.
    document->forceActiveFocus();
    QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY(palette->property("visible").toBool());
    search->setQuery(QStringLiteral("writer.tableDistributeRows"));
    QCOMPARE(search->rowCount(), 1);
    QTRY_VERIFY((palRow = findItem("palette-writer.tableDistributeRows")) &&
                palRow->isVisible() && palRow->isEnabled());
    auto *palZhA11y = QAccessible::queryAccessibleInterface(palRow);
    QVERIFY(palZhA11y);
    QCOMPARE(palZhA11y->text(QAccessible::Name),
             QString::fromUtf8("平均分布各行"));
    QCOMPARE(palZhA11y->text(QAccessible::Description),
             QString::fromUtf8("平均分配可写单层表格中所选行的行高"));
    QTest::keyClick(window, Qt::Key_Escape);
    QTRY_VERIFY(!palette->property("visible").toBool());

    // Protected cell in zh_CN -> unchanged + localized Chinese documentErrorNotice!
    const QString protCopy = work.path() + QStringLiteral("/dist-rows-prot.odt");
    QVERIFY(QFile::copy(protectedFixture, protCopy));
    session->open(QUrl::fromLocalFile(protCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    enterTable();
    QTRY_VERIFY_WITH_TIMEOUT(session->splitTableCellAvailable(), 10000);
    selectWholeTable();
    QTRY_VERIFY_WITH_TIMEOUT(session->tableDistributeRowsAvailable(), 10000);
    distBefore = distDone.size();
    QVERIFY(commands->trigger(QStringLiteral("writer.tableDistributeRows")));
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), distBefore + 1, 15000);
    QVERIFY(!distDone.last()[2].toBool() && distDone.last()[3].toBool());
    const QString zhUnchanged =
        QString::fromUtf8("LibreOffice 未更改表格行高");
    QCOMPARE(distDone.last()[4].toString(), zhUnchanged);
    QCOMPARE(session->error(), zhUnchanged);
    QTRY_VERIFY(errorNotice->isVisible());
    QVERIFY(!session->recoveryRequired() && !session->dirty());

    // 8. Readonly table in zh_CN -> disabled & unmutated bytes.
    const QString roCopy = work.path() + QStringLiteral("/dist-rows-ro.odt");
    QVERIFY(QFile::copy(readonlyFixture, roCopy));
    const QByteArray roBytes = readBytes(roCopy);
    session->open(QUrl::fromLocalFile(roCopy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    from = results.size();
    session->command(QStringLiteral(".uno:JumpToNextTable"));
    QTRY_VERIFY_WITH_TIMEOUT(
        receipt(results, QStringLiteral(".uno:JumpToNextTable"), from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSelectionAvailable(), 10000);
    selectWholeTable();
    openTableSizeMenu();
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    QVERIFY(distEntry && distEntry->isVisible() && !distEntry->isEnabled());
    closeMenus();
    QVERIFY(!session->dirty());
    QCOMPARE(readBytes(roCopy), roBytes);
  }

  void classicTableDistributeRowsPrivateWaylandWorkflow() {
    QVERIFY2(QGuiApplication::platformName().contains("wayland"),
             qPrintable(QGuiApplication::platformName()));
    configure(0, 0, false, false, "en");
    window->resize(1440, 900);
    auto *document = findItem("documentView");
    auto *menuPopup = window->findChild<QObject *>("classicReferenceMenu");
    auto *cascadePopup = window->findChild<QObject *>("classicCascadeMenu");
    QVERIFY(document && menuPopup && cascadePopup);
    auto cleanup = qScopeGuard([&] {
      QMetaObject::invokeMethod(cascadePopup, "close");
      QMetaObject::invokeMethod(menuPopup, "close");
      session->close(true);
      configure(0, 0, false, false, "en");
      window->resize(1440, 900);
    });

    const QDir fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const QString naturalFixture =
        fixtureDir.filePath(QStringLiteral("table distribute rows.odt"));
    const QString readonlyFixture =
        fixtureDir.filePath(QStringLiteral("readonly table distribute rows.odt"));
    QVERIFY(QFileInfo(naturalFixture).isFile() &&
            QFileInfo(readonlyFixture).isFile());

    QSignalSpy results(session.get(), &lm::DocumentSession::commandResult);
    QSignalSpy distDone(session.get(),
                        &lm::DocumentSession::tableDistributeRowsFinished);
    QSignalSpy tableSelected(session.get(),
                             &lm::DocumentSession::tableSelectionFinished);

    const auto openTableSizeMenu = [&]() {
      if (cascadePopup->property("visible").toBool())
        QMetaObject::invokeMethod(cascadePopup, "close");
      if (menuPopup->property("visible").toBool())
        QMetaObject::invokeMethod(menuPopup, "close");
      QTRY_VERIFY(!cascadePopup->property("visible").toBool() &&
                  !menuPopup->property("visible").toBool());
      pressRenderedButton(findItem("classic-menu-6"));
      QTRY_VERIFY(menuPopup->property("visible").toBool());
      QQuickItem *sizeEntry = nullptr;
      QTRY_VERIFY((sizeEntry =
                       findItem("classic-menu-entry-.uno:TableAutoFitMenu")) &&
                  sizeEntry->isVisible() && sizeEntry->isEnabled());
      pressRenderedButton(sizeEntry);
      QTRY_VERIFY(cascadePopup->property("visible").toBool());
    };

    const QString docPath =
        work.path() + QStringLiteral("/wayland-distribute-rows.odt");
    QVERIFY(QFile::copy(naturalFixture, docPath));
    auto paintedBefore = session->paintedTiles();
    session->open(QUrl::fromLocalFile(docPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    document->forceActiveFocus();
    int from = results.size();
    session->command(QStringLiteral(".uno:JumpToNextTable"));
    QTRY_VERIFY_WITH_TIMEOUT(
        receipt(results, QStringLiteral(".uno:JumpToNextTable"), from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSelectionAvailable(), 10000);
    waitForPaintedTiles(paintedBefore);

    // 1. Collapsed cell: Table > Size > Distribute Rows Evenly disabled.
    openTableSizeMenu();
    auto *distEntry =
        findItem("classic-menu-entry-writer.tableDistributeRows");
    QVERIFY(distEntry && distEntry->isVisible() && !distEntry->isEnabled());
    QMetaObject::invokeMethod(cascadePopup, "close");
    QMetaObject::invokeMethod(menuPopup, "close");
    QTRY_VERIFY(!menuPopup->property("visible").toBool());

    // 2. SelectTable -> Table > Size > Distribute Rows Evenly enabled,
    //    PARKED DistributeColumns disabled -> pointer click applies.
    int selFrom = tableSelected.size();
    QVERIFY(session->selectTableSelection(QStringLiteral(".uno:SelectTable"),
                                          session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(tableSelected.size(), selFrom + 1, 10000);
    QVERIFY(tableSelected.last()[1].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(session->tableDistributeRowsAvailable(), 10000);
    openTableSizeMenu();
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    auto *distColEntry = findItem("classic-menu-entry-.uno:DistributeColumns");
    QVERIFY(distEntry && distEntry->isVisible() && distEntry->isEnabled());
    QVERIFY(distColEntry && distColEntry->isVisible() &&
            !distColEntry->isEnabled());
    capturePng("wayland-table-distribute-rows-menu");

    const int distBefore = distDone.size();
    paintedBefore = session->paintedTiles();
    pressRenderedButton(distEntry);
    QTRY_COMPARE_WITH_TIMEOUT(distDone.size(), distBefore + 1, 15000);
    QVERIFY2(distDone.last()[2].toBool() && !distDone.last()[3].toBool(),
             qPrintable(distDone.last()[4].toString()));
    QTRY_VERIFY(document->hasActiveFocus());
    QTRY_VERIFY_WITH_TIMEOUT(
        commands->get(QStringLiteral("edit.undo"))->enabled &&
            !commands->get(QStringLiteral("edit.redo"))->enabled,
        10000);
    waitForPaintedTiles(paintedBefore);
    capturePng("wayland-table-distribute-rows-applied");

    // 3. Readonly table in private Wayland session -> disabled & unmutated.
    const QString roPath =
        work.path() + QStringLiteral("/wayland-distribute-rows-ro.odt");
    QVERIFY(QFile::copy(readonlyFixture, roPath));
    const QByteArray roBytes = readBytes(roPath);
    paintedBefore = session->paintedTiles();
    session->open(QUrl::fromLocalFile(roPath), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    from = results.size();
    session->command(QStringLiteral(".uno:JumpToNextTable"));
    QTRY_VERIFY_WITH_TIMEOUT(
        receipt(results, QStringLiteral(".uno:JumpToNextTable"), from), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(session->tableSelectionAvailable(), 10000);
    selFrom = tableSelected.size();
    QVERIFY(session->selectTableSelection(QStringLiteral(".uno:SelectTable"),
                                          session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(tableSelected.size(), selFrom + 1, 10000);
    QVERIFY(tableSelected.last()[1].toBool());
    waitForPaintedTiles(paintedBefore);
    openTableSizeMenu();
    distEntry = findItem("classic-menu-entry-writer.tableDistributeRows");
    QVERIFY(distEntry && distEntry->isVisible() && !distEntry->isEnabled());
    capturePng("wayland-table-distribute-rows-readonly");
    QMetaObject::invokeMethod(cascadePopup, "close");
    QMetaObject::invokeMethod(menuPopup, "close");
    QVERIFY(!session->dirty());
    QCOMPARE(readBytes(roPath), roBytes);
  }

  void cleanupTestCase() {
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    if (window)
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
  app.setQuitOnLastWindowClosed(false);
  app.setOrganizationName("LibreOfficeModern");
  app.setApplicationName("TableToolbarTests");
  TableToolbarTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "TableToolbarTests.moc"
