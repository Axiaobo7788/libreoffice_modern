#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "engine/FormattingCatalogue.h"
#include "engine/KitCharacterState.h"
#include "engine/KitCharacterTransaction.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/writer/formatting/CharacterFormatState.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QProcess>
#include <QScopeGuard>
#include <QSet>
#include <QSignalSpy>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class WriterCharacterStylesTests : public QObject {
  Q_OBJECT
  lm::test::WorkerSessionHarness harness;
  lm::DocumentSession *session = nullptr;
  lm::CommandRegistry *commands = nullptr;
  QString owned;
  int documentNumber = 0;

  void resetSession() {
    harness.reset();
    session = nullptr;
    commands = nullptr;
  }
  void createEmptySession(const QString &caseTag = {}) {
    QString err;
    QVERIFY2(harness.createEmptySession(caseTag, &err), qPrintable(err));
    session = harness.session();
    commands = harness.commands();
  }
  void ensureSession() {
    if (!harness.session())
      createEmptySession();
  }
  void barrier() {
    QString err;
    QVERIFY2(harness.barrier(10000, &err), qPrintable(err));
  }
  void key(int code) {
    QString err;
    QVERIFY2(harness.sendKey(code, 0, false, true, 10000, &err),
             qPrintable(err));
  }
  void open(const QString &name = QStringLiteral("formatting validation.odt"),
            const QString &dataTag = {}) {
    auto caseName = QString::fromLatin1(QTest::currentTestFunction());
    if (!dataTag.isEmpty())
      caseName += QStringLiteral("-") + dataTag;
    QString err;
    QVERIFY2(harness.openOwnedDocument(
                 name, caseName, 20000, &err,
                 caseName + QStringLiteral(" 中文 font.odt")),
             qPrintable(err));
    owned = harness.ownedDocumentPath();
    session = harness.session();
    commands = harness.commands();
  }
  void openInSession(const QString &path) {
    ensureSession();
    const auto copy =
        harness.workPath() + QStringLiteral("/document-%1.odt").arg(++documentNumber);
    QFile::remove(copy);
    QVERIFY2(QFile::copy(path, copy), qPrintable(path));
    owned = copy;
    session->open(QUrl::fromLocalFile(copy), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                             20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
  }
  QString formattingEvidenceDir() const {
    const QString base = qEnvironmentVariable("LM_FORMATTING_EVIDENCE");
    return base.isEmpty() ? QString()
                          : QDir(base).filePath(QStringLiteral("writer-character-styles"));
  }
  void verifyResetSave(const QString &phase) {
    QProcess checker;
    checker.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                  {QStringLiteral(LM_TEST_SCRIPTS "/verify_reset_odt.py"), owned, phase});
    QVERIFY(checker.waitForFinished(10000));
    const auto errors = checker.readAllStandardError();
    QVERIFY2(checker.exitStatus() == QProcess::NormalExit && checker.exitCode() == 0,
             errors.constData());
    qInfo().noquote() << checker.readAllStandardOutput();
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
  void fontCatalogueBounds() {
    QString error;
    const auto valid = R"({"commandName":".uno:CharFontName","FontNames":["Font.With.Dots","中文字体","Font.With.Dots"]})";
    QCOMPARE(lm::parseFontFamilies(valid, &error), (QStringList{"Font.With.Dots", "中文字体"}));
    QVERIFY(error.isEmpty());
    for (const auto &invalid : {QByteArray(), QByteArray("{}"),
          QByteArray(R"({"commandName":".uno:CharFontName","FontNames":[]})"),
          QByteArray(R"({"commandName":".uno:CharFontName","FontNames":["Good",5]})"),
          QByteArray(R"({"commandName":".uno:CharFontName","FontNames":["bad\nname"]})"),
          QByteArray(lm::MaximumFormattingCatalogueBytes + 1, ' ')}) {
      QVERIFY(lm::parseFontFamilies(invalid, &error).isEmpty());
      QVERIFY(!error.isEmpty());
    }
    QJsonArray many;
    for (int i=0; i<8193; ++i) many.append(QString::number(i));
    const auto oversized = QJsonDocument(QJsonObject{{"commandName", ".uno:CharFontName"}, {"FontNames", many}}).toJson();
    QVERIFY(lm::parseFontFamilies(oversized, &error).isEmpty());
    QVERIFY(!error.isEmpty());
  }
  void characterTransactionPayloadGuards() {
    using State = lm::CharacterValueState;
    QString error;
    const auto uniform = lm::KitCharacterState{
        5,
        {State::Uniform, QStringLiteral("Liberation Serif")},
        {State::Uniform, 240},
        {State::Uniform, false},
        {State::Uniform, true}};
    const auto data = lm::kitCharacterBasicData(
        uniform, {QStringLiteral("Liberation Serif"),
                  QStringLiteral("Liberation Mono")}, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(lm::characterFormatBasicDataValid(data));
    QCOMPARE(data.value("fontNameIndex").toInt(), 0);
    QCOMPARE(data.value("fontSize").toString(), QStringLiteral("12 pt"));
    QCOMPARE(data.value("fontStyle").toString(), QStringLiteral("italic"));
    QCOMPARE(data.value("fontStyleIndex").toInt(), 2);

    const auto mixed = lm::KitCharacterState{
        5,
        {State::Mixed, std::nullopt}, {State::Mixed, std::nullopt},
        {State::Mixed, std::nullopt}, {State::Mixed, std::nullopt}};
    const auto mixedData = lm::kitCharacterBasicData(
        mixed, {QStringLiteral("Liberation Serif")}, &error);
    QVERIFY(lm::characterFormatBasicDataValid(mixedData));
    QCOMPARE(mixedData.value("fontNameIndex").toInt(), -1);
    QCOMPARE(mixedData.value("fontStyleIndex").toInt(), -1);
    QCOMPARE(mixedData.value("fontSizeIndex").toInt(), -1);

    auto invalid = data;
    invalid.insert(QStringLiteral("viewId"), 6);
    QVERIFY(!lm::characterFormatBasicCataloguesEqual(data, invalid));
    invalid = data;
    invalid.insert(QStringLiteral("fontStyle"), QStringLiteral("Bold"));
    QVERIFY(!lm::characterFormatBasicDataValid(invalid));
    invalid = data;
    invalid.insert(QStringLiteral("fontSize"), QStringLiteral("12.001 pt"));
    invalid.insert(QStringLiteral("fontSizeIndex"), -1);
    QVERIFY(!lm::characterFormatBasicDataValid(invalid));
    auto unlistedSize = data;
    unlistedSize.insert(QStringLiteral("fontSize"), QStringLiteral("13.7 pt"));
    unlistedSize.insert(QStringLiteral("fontSizeIndex"), -1);
    QVERIFY(lm::characterFormatBasicDataValid(unlistedSize));
    unlistedSize.insert(QStringLiteral("fontSizeIndex"),
                        QVariant::fromValue<qlonglong>(-1));
    QVERIFY(!lm::characterFormatBasicDataValid(unlistedSize));

    const QByteArray applied = R"({"schema":2,"viewId":5,"status":"applied","history":{"undoBefore":3,"undoAfter":4,"redoBefore":2,"redoAfter":0},"fontName":{"state":"uniform","value":"Liberation Mono"},"fontHeightTwips":{"state":"uniform","value":280},"fontWeight":{"state":"uniform","bold":true},"fontPosture":{"state":"uniform","italic":false}})";
    const auto receipt = lm::parseKitCharacterTransactionReceipt(
        applied, 5, &error);
    QVERIFY2(receipt.has_value(), qPrintable(error));
    QCOMPARE(receipt->status, lm::KitCharacterTransactionStatus::Applied);
    QVERIFY(receipt->readback.has_value());
    QCOMPARE(receipt->readback->fontName.value,
             std::optional<QString>(QStringLiteral("Liberation Mono")));
    QCOMPARE(receipt->readback->fontHeightTwips.value, std::optional<int>(280));
    QCOMPARE(receipt->undoBefore, 3);
    QCOMPARE(receipt->undoAfter, 4);
    QCOMPARE(receipt->redoBefore, 2);
    QCOMPARE(receipt->redoAfter, 0);
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(applied, 4, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(
        QByteArray(8193, 'x'), 5, &error));
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"invalid-request","history":{"undoBefore":3,"undoAfter":3,"redoBefore":0,"redoAfter":0},"extra":true})",
        5, &error));
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"applied","history":{"undoBefore":3,"undoAfter":3,"redoBefore":0,"redoAfter":0},"fontName":{"state":"uniform","value":"Liberation Mono"},"fontHeightTwips":{"state":"uniform","value":280},"fontWeight":{"state":"uniform","bold":true},"fontPosture":{"state":"uniform","italic":false}})",
        5, &error));
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"readonly","history":{"undoBefore":3,"undoAfter":4,"redoBefore":0,"redoAfter":0}})",
        5, &error));
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"invalid","history":{"undoBefore":3,"undoAfter":4,"redoBefore":0,"redoAfter":0}})",
        5, &error));
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"future-status","history":{"undoBefore":3,"undoAfter":3,"redoBefore":0,"redoAfter":0}})",
        5, &error));
    QVERIFY(!lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"readback-mismatch","history":{"undoBefore":3,"undoAfter":3,"redoBefore":0,"redoAfter":0},"fontName":{"state":"uniform","value":"Liberation Mono"},"fontHeightTwips":{"state":"uniform","value":280},"fontWeight":{"state":"uniform","bold":true},"fontPosture":{"state":"uniform","italic":false}})",
        5, &error));
    const auto invalidReceipt = lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"invalid","history":{"undoBefore":3,"undoAfter":3,"redoBefore":1,"redoAfter":1}})",
        5, &error);
    QVERIFY(invalidReceipt.has_value());
    QCOMPARE(invalidReceipt->status,
             lm::KitCharacterTransactionStatus::Rejected);
    const auto contextChanged = lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"context-changed","history":{"undoBefore":3,"undoAfter":4,"redoBefore":1,"redoAfter":0}})",
        5, &error);
    QVERIFY(contextChanged.has_value());
    QCOMPARE(contextChanged->status,
             lm::KitCharacterTransactionStatus::Rejected);
    const auto readonly = lm::parseKitCharacterTransactionReceipt(
        R"({"schema":2,"viewId":5,"status":"readonly","history":{"undoBefore":3,"undoAfter":3,"redoBefore":1,"redoAfter":1}})",
        5, &error);
    QVERIFY(readonly.has_value());
    QCOMPARE(readonly->status, lm::KitCharacterTransactionStatus::ReadOnly);
  }
  void nativeFontCatalogue() {
    open();
    QVERIFY2(session->fontCatalogueError().isEmpty(), qPrintable(session->fontCatalogueError()));
    const auto fonts = session->fontFamilies();
    QVERIFY(fonts.contains("Liberation Serif") && fonts.contains("Liberation Sans") && fonts.contains("Liberation Mono"));
    QVERIFY(fonts.size() <= 8192);
    qInfo() << "native font catalogue" << fonts.size() << "families";
    auto *family = commands->get("writer.fontName");
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(!session->dirty());
    // Documents retain a requested family even when Core substitutes glyphs.
    // Catalogue membership must never replace the actual stored/native value.
    const auto missing = QString("LM Missing Test Font 20261012");
    QVERIFY(!fonts.contains(missing));
    QVERIFY(commands->setValue(family->id, missing)); barrier();
    QTRY_COMPARE(family->value, missing);
    QCOMPARE(session->fontFamilies(), fonts);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->close(true);
    QVERIFY(session->fontFamilies().isEmpty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(session->fontFamilies().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    QCOMPARE(session->fontFamilies(), fonts);
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(!session->dirty());
  }
  void nativeParagraphStyleContract() {
    open("styles validation.odt");
    QVERIFY2(session->styleCatalogueError().isEmpty(), qPrintable(session->styleCatalogueError()));
    const auto styles = session->paragraphStyles();
    qInfo() << "native paragraph styles" << styles.size() << styles;
    for (const auto &quickStyle : QStringList{
             "Text body", "Title", "Subtitle", "Heading 1", "Heading 2",
             "Heading 3", "Quotations", "Preformatted Text",
             "Horizontal Line"})
      QVERIFY2(styles.contains(quickStyle), qPrintable(quickStyle));
    QTRY_VERIFY(harness.commandStates().contains(".uno:StyleApply"));
    const auto initial = harness.commandStates().value(".uno:StyleApply");
    qInfo() << "initial paragraph style" << initial;
    QVERIFY(!initial.isEmpty() && !session->dirty());
    key(1029 | 0x2000);
    QTRY_VERIFY(harness.commandStates().value(".uno:StyleApply") != initial);
    const auto other = harness.commandStates().value(".uno:StyleApply");
    qInfo() << "cursor paragraph style" << other;
    session->command(".uno:SelectAll"); barrier();
    qInfo() << "mixed paragraph style" << harness.commandStates().value(".uno:StyleApply");
    // A selection barrier does not flush async state callbacks. Wait for the
    // representative paragraph value; it is not an aggregate mixed flag.
    QTRY_COMPARE(harness.commandStates().value(".uno:StyleApply"), initial);
    qInfo() << "settled representative paragraph style" << harness.commandStates().value(".uno:StyleApply");
    // Official sfx.sdi accepts the internal style name and family. Writer's
    // docst.cxx resolves DisplayName before applying; do not invent an enum.
    session->command(".uno:StyleApply", R"({"Style":{"type":"string","value":"Heading 1"},"FamilyName":{"type":"string","value":"ParagraphStyles"}})"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:StyleApply"), QString("Heading 1"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    key(1028 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(".uno:StyleApply"), initial);
    key(1029 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(".uno:StyleApply"), other);
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:StyleApply"), QString("Heading 1"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:StyleApply"), QString("Heading 1"));
    key(1029 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(".uno:StyleApply"), QString("Heading 1"));
    QVERIFY(!session->dirty());
  }
  void nativeCharacterStyleContract() {
    open("styles validation.odt");
    QVERIFY2(session->characterStyleCatalogueError().isEmpty(),
             qPrintable(session->characterStyleCatalogueError()));
    const auto characterStyles = session->characterStyles();
    qInfo() << "native character styles" << characterStyles.size()
            << characterStyles;
    for (const auto &quickStyle : QStringList{
             "Standard", "Emphasis", "Strong Emphasis", "Citation",
             "Source Text"})
      QVERIFY2(characterStyles.contains(quickStyle), qPrintable(quickStyle));
    QVERIFY(characterStyles.size() <= 8192);
    auto *characterStyle = commands->get("writer.characterStyle");
    QVERIFY(characterStyle && characterStyle->requiresValue);
    QTRY_VERIFY(session->textContextValid());
    QVERIFY(!characterStyle->stateObserved && characterStyle->value.isEmpty());
    QTRY_VERIFY(harness.commandStates().contains(".uno:StyleApply"));
    const auto paragraphStyle = harness.commandStates().value(".uno:StyleApply");
    QVERIFY(!paragraphStyle.isEmpty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();

    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(session->characterStyleApplicationAvailable());
    QTRY_VERIFY(characterStyle->enabled);
    QVERIFY(commands->setValue("writer.characterStyle", "Strong Emphasis"));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QCOMPARE(harness.commandStates().value(".uno:StyleApply"), paragraphStyle);
    QVERIFY(!characterStyle->stateObserved && characterStyle->value.isEmpty());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!commands->get("writer.bold")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(commands->get("writer.bold")->checked);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_character_style.py"),
                  owned, QStringLiteral("Strong Emphasis")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    qInfo().noquote() << oracle.readAllStandardOutput();
    if (const auto evidence = formattingEvidenceDir();
        !evidence.isEmpty()) {
      QDir().mkpath(evidence);
      QVERIFY(QFile::copy(owned, evidence + "/character-style-applied.odt"));
    }
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    const auto reopenedCharacterStyles = session->characterStyles();
    QCOMPARE(QSet<QString>(reopenedCharacterStyles.begin(),
                           reopenedCharacterStyles.end()),
             QSet<QString>(characterStyles.begin(), characterStyles.end()));
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QVERIFY(!session->dirty());

    const auto fixtureDir = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    session->open(QUrl::fromLocalFile(
        fixtureDir.filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    QVERIFY(!characterStyle->enabled);
    QVERIFY(!commands->setValue("writer.characterStyle", "Strong Emphasis"));
    QVERIFY(!session->dirty());
    QVERIFY(!session->applyCharacterStyle("Strong Emphasis", epoch, generation));
    QVERIFY(!session->dirty());
    QVERIFY(!session->applyCharacterStyle(
        "Missing Character Style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());
  }
  void paragraphStyleUpdateWorkflow() {
    const auto verify = [&](const QString &mode, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS
                                   "/verify_style_update.py"),
                    mode, path});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto savePhase = [&](const QString &phase,
                               const QString &mode) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot =
          harness.workPath() + "/style-update-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, snapshot));
      verify(mode, snapshot);
    };

    open("style update validation.odt");
    auto *style = commands->get("writer.paragraphStyle");
    auto *update = commands->get("writer.updateParagraphStyle");
    QVERIFY(style && update && !update->requiresValue &&
            update->uno == ".uno:StyleUpdateByExample");
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(update->enabled && update->stateObserved &&
                update->value == "LMBodyA" &&
                session->paragraphStyleUpdateAvailable());
    verify("direct", owned);

    session->command(".uno:StyleUpdateByExample");
    QTRY_VERIFY(session->error().contains("typed API"));
    QTRY_VERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->updateParagraphStyle("LMBodyA", epoch - 1, generation));
    QVERIFY(!session->updateParagraphStyle("LMBodyA", epoch, generation - 1));
    QVERIFY(!session->updateParagraphStyle("", epoch, generation));

    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleUpdateFinished);
    QVERIFY(commands->trigger(update->id));
    QVERIFY(session->paragraphStyleUpdatePending() &&
            !session->paragraphStyleUpdateAvailable() && !update->enabled);
    QVERIFY(!session->updateParagraphStyle("LMBodyA", epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    savePhase("applied", "updated");
    const auto applied = harness.workPath() + "/style-update-applied.odt";

    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    key(1028 | 0x2000);
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    savePhase("undo", "direct");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    key(1028 | 0x2000);
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    savePhase("redo", "updated");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());
    verify("updated", applied);

    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY(!session->paragraphStyleUpdateAvailable() &&
                !update->enabled);
    QVERIFY(!session->updateParagraphStyle(
        style->value, session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly style update.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(!update->enabled &&
                !session->paragraphStyleUpdateAvailable());
    QVERIFY(!session->updateParagraphStyle(
        "LMBodyA", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

  }
  void paragraphStyleCreationWorkflow() {
    const QString styleName = QStringLiteral("LM New Style 中文");
    const auto verify = [&](const QString &mode, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS
                                   "/verify_style_creation.py"),
                    mode, path});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto savePhase = [&](const QString &phase) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot = harness.workPath() + "/style-create-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, snapshot));
      verify(phase, snapshot);
    };

    open("style update validation.odt");
    auto *style = commands->get("writer.paragraphStyle");
    auto *create = commands->get("writer.createParagraphStyle");
    auto *update = commands->get("writer.updateParagraphStyle");
    QVERIFY(style && create && update && !create->requiresValue &&
            create->uno == ".uno:StyleNewByExample");
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_VERIFY(create->enabled &&
                session->paragraphStyleCreationAvailable());
    QVERIFY(!session->paragraphStyles().contains(styleName));

    session->command(".uno:StyleNewByExample",
                     R"({"Param":{"type":"string","value":"unsafe"}})");
    QTRY_VERIFY(session->error().contains("typed API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->createParagraphStyle("", epoch, generation));
    QVERIFY(!session->createParagraphStyle(" padded ", epoch, generation));
    QVERIFY(!session->createParagraphStyle("LMBodyA", epoch, generation));
    QVERIFY(!session->createParagraphStyle(styleName, epoch - 1, generation));
    QVERIFY(!session->createParagraphStyle(styleName, epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleCreationFinished);
    QVERIFY(session->createParagraphStyle(styleName, epoch, generation));
    QVERIFY(session->paragraphStyleCreationPending() &&
            !session->paragraphStyleCreationAvailable() &&
            !create->enabled && !update->enabled);
    QVERIFY(!session->createParagraphStyle(styleName, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_COMPARE(style->value, styleName);
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    savePhase("created");

    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    savePhase("undo");
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(style->value, styleName);
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(style->value, styleName);
    QVERIFY(session->paragraphStyles().contains(styleName));
    QVERIFY(!session->dirty());
    QVERIFY(!session->createParagraphStyle(
        styleName, session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY(!session->paragraphStyleCreationAvailable() &&
                !create->enabled);
    QVERIFY(!session->createParagraphStyle(
        "Mixed selection style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly style update.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(!create->enabled &&
                !session->paragraphStyleCreationAvailable());
    QVERIFY(!session->createParagraphStyle(
        "Readonly style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(!session->dirty());

  }
  void paragraphStyleDeletionWorkflow() {
    const QString styleName = QStringLiteral("LMBodyB");
    const auto verify = [&](const QString &mode, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS
                                   "/verify_style_deletion.py"),
                    mode, path});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto savePhase = [&](const QString &phase) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot = harness.workPath() + "/style-delete-" + phase + ".odt";
      QVERIFY(QFile::copy(owned, snapshot));
      verify(phase, snapshot);
    };

    open("style update validation.odt");
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QVERIFY(session->paragraphStyleCatalogueGeneration() > 0);
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    session->command(".uno:DeleteStyle",
                     R"({"Param":{"type":"string","value":"LMBodyB"}})");
    QTRY_VERIFY(session->error().contains("typed API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->paragraphStyleCatalogueGeneration();
    QVERIFY(!session->deleteParagraphStyle("", generation, epoch));
    QVERIFY(!session->deleteParagraphStyle(" padded ", generation, epoch));
    QVERIFY(!session->deleteParagraphStyle("MissingStyle", generation, epoch));
    QVERIFY(!session->deleteParagraphStyle(styleName, generation - 1, epoch));
    QVERIFY(!session->deleteParagraphStyle(styleName, generation, epoch - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleDeletionFinished);
    QVERIFY(session->deleteParagraphStyle(styleName, generation, epoch));
    QVERIFY(session->paragraphStyleDeletionPending() &&
            !session->paragraphStyleDeletionAvailable() && session->dirty());
    QVERIFY(!session->deleteParagraphStyle(styleName, generation, epoch));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[3].toBool(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    QTRY_VERIFY(!session->paragraphStyles().contains(styleName));
    QVERIFY(session->paragraphStyleCatalogueGeneration() > generation);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(!session->paragraphStyles().contains(styleName));
    savePhase("redo");

    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->paragraphStyles().contains(styleName));
    QVERIFY(!session->dirty());
    verify("reopened", owned);

    // Built-in paragraph styles remain in the native catalogue. The typed
    // path reports Core's refusal and proves the speculative dirty guard was
    // removed without weakening deletion success checks.
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    const auto builtinGeneration = session->paragraphStyleCatalogueGeneration();
    const auto before = finished.size();
    QVERIFY(session->deleteParagraphStyle("Title", builtinGeneration,
                                          session->documentEpoch()));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), before + 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("did not delete"));
    QVERIFY(session->paragraphStyles().contains("Title"));
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly style update.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->paragraphStyleDeletionAvailable());
    QVERIFY(!session->deleteParagraphStyle(
        styleName, session->paragraphStyleCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(!session->dirty());

  }
  void escapementWorkflow() {
    open("reset validation.odt");
    auto *super=commands->get("writer.superscript"), *sub=commands->get("writer.subscript");
    QVERIFY(super && sub && super->checkable && sub->checkable && !super->requiresValue && !sub->requiresValue);
    const auto check=[&](bool raised,bool lowered) {
      QTRY_VERIFY(super->stateObserved && sub->stateObserved && super->enabled && sub->enabled);
      QTRY_COMPARE(super->checked,raised); QTRY_COMPARE(sub->checked,lowered);
    };
    check(false,false); QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto savePhase=[&](const QString &phase) {
      const auto count=saved.size(); session->save(); QTRY_COMPARE_WITH_TIMEOUT(saved.size(),count+1,10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty()); verifyResetSave("escapement-"+phase);
      const auto evidence=formattingEvidenceDir();
      if(!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned,evidence+"/native-escapement-"+phase+".odt")); }
    };
    for(const auto &phase:{QString("super"),QString("sub"),QString("undo"),QString("redo"),QString("off"),QString("clear")}) {
      if(phase=="clear") { QVERIFY(commands->trigger(super->id)); barrier(); check(true,false); }
      const auto id=phase=="super"?super->id:phase=="undo"?QString("edit.undo"):phase=="redo"?QString("edit.redo"):phase=="clear"?QString("writer.clearDirectFormatting"):sub->id;
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      check(phase=="super" || phase=="undo",phase=="sub" || phase=="redo");
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase(phase);
    }
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!super->stateObserved && !sub->stateObserved && !super->enabled && !sub->enabled);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); check(false,false); QVERIFY(!session->dirty());
    key(1028|0x2000); key(1027); QVERIFY(commands->trigger(super->id)); barrier(); check(true,false); savePhase("collapsed-super");
    key(1029|0x2000); check(false,false); QVERIFY(commands->trigger("edit.selectAll")); barrier(); check(false,false);
    QVERIFY(commands->trigger(sub->id)); barrier(); check(false,true); savePhase("mixed-sub");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier(); check(false,false); savePhase("mixed-undo");
    for(auto *c:{super,sub}) { emit session->commandState(c->uno,"invalid"); QVERIFY(!c->stateObserved && !c->checked && !c->enabled && !commands->trigger(c->id)); }
    session->close(true); QVERIFY(super->value.isEmpty() && sub->value.isEmpty());
    open("readonly reset.odt"); QVERIFY(session->readOnly());
    for(const auto &id:{QString("writer.superscript"),QString("writer.subscript")}) {
      auto *c=commands->get(id); QVERIFY(!c->enabled && !commands->trigger(id));
      emit session->commandState(c->uno,"true"); QVERIFY(!c->enabled && !commands->trigger(id));
    }
    QVERIFY(!session->dirty());
  }
  void strikeoutWorkflow() {
    open("reset validation.odt");
    auto *strike = commands->get("writer.strikeout");
    QVERIFY(strike && strike->checkable && !strike->requiresValue);
    QCOMPARE(strike->label, QString("Strikethrough"));
    QTRY_VERIFY(strike->stateObserved && strike->enabled && !strike->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count=saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count+1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("strike-"+phase);
      const auto evidence=formattingEvidenceDir();
      if (!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned,evidence+"/native-strike-"+phase+".odt")); }
    };
    for(const auto &phase:{QString("on"),QString("undo"),QString("redo"),QString("off")}) {
      const auto id=phase=="undo"?QString("edit.undo"):phase=="redo"?QString("edit.redo"):strike->id;
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(strike->checked,phase=="on" || phase=="redo");
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase(phase);
    }
    session->open(QUrl::fromLocalFile(owned)); QVERIFY(!strike->enabled && !strike->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000); barrier();
    QTRY_VERIFY(strike->enabled && !strike->checked); QVERIFY(!session->dirty());
    key(1028|0x2000); key(1027); // caret inside Alpha, not a selection
    QVERIFY(commands->trigger(strike->id)); barrier(); QTRY_VERIFY(strike->checked);
    savePhase("collapsed");
    key(1029|0x2000); QTRY_VERIFY(!strike->checked); // unformatted Beta
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Official IsActivePayload reports false for this mixed range, not a
    // fabricated uniform assertion or a synthetic checked state.
    QTRY_VERIFY(strike->stateObserved && strike->enabled && !strike->checked);
    QVERIFY(commands->trigger(strike->id)); barrier(); QTRY_VERIFY(strike->checked);
    savePhase("mixed-on");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier(); QTRY_VERIFY(!strike->checked);
    savePhase("mixed-undo");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(strike->checked);
    QVERIFY(commands->trigger("writer.clearDirectFormatting")); barrier(); QTRY_VERIFY(!strike->checked);
    savePhase("clear");
    emit session->commandState(".uno:Strikeout","invalid");
    QVERIFY(!strike->stateObserved && !strike->enabled && !strike->checked && !commands->trigger(strike->id));
    session->close(true); QVERIFY(!strike->enabled && !strike->stateObserved && strike->value.isEmpty());
    open("readonly reset.odt"); strike=commands->get("writer.strikeout");
    QVERIFY(session->readOnly() && !strike->enabled && !commands->trigger(strike->id));
    emit session->commandState(".uno:Strikeout","true");
    QVERIFY(!strike->enabled && !commands->trigger(strike->id)); QVERIFY(!session->dirty());
  }
  void shadowAndOutlineFontWorkflow() {
    open("reset validation.odt");
    auto *shadow = commands->get("writer.shadow");
    auto *outline = commands->get("writer.outlineFont");
    QVERIFY(shadow && shadow->checkable && !shadow->requiresValue);
    QVERIFY(outline && outline->checkable && !outline->requiresValue);
    QCOMPARE(shadow->uno, QString(".uno:Shadowed"));
    QCOMPARE(outline->uno, QString(".uno:OutlineFont"));
    QCOMPARE(shadow->label, QString("Shadow"));
    QCOMPARE(outline->label, QString("Outline Font Effect"));
    QVERIFY(shadow->shortcut.isEmpty() && outline->shortcut.isEmpty());
    QTRY_VERIFY(shadow->stateObserved && shadow->enabled && !shadow->checked);
    QTRY_VERIFY(outline->stateObserved && outline->enabled && !outline->checked);

    for (const auto &uno : {QString(".uno:Shadowed"), QString(".uno:OutlineFont")}) {
      session->command(uno, R"({"Value":{"type":"boolean","value":true}})");
      QVERIFY(!session->error().isEmpty());
      QVERIFY(!session->dirty());
    }

    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave(phase);
      const auto evidence = formattingEvidenceDir();
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QFile::remove(evidence + "/native-" + phase + ".odt");
        QVERIFY(QFile::copy(owned, evidence + "/native-" + phase + ".odt"));
      }
    };

    for (const auto &phase : {QString("on"), QString("undo"), QString("redo"), QString("off")}) {
      const auto id = phase == "undo" ? QString("edit.undo")
                    : phase == "redo" ? QString("edit.redo") : shadow->id;
      QTRY_VERIFY(commands->get(id)->enabled);
      QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(shadow->checked, phase == "on" || phase == "redo");
      QVERIFY(!outline->checked);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      savePhase("shadow-" + phase);
    }

    for (const auto &phase : {QString("on"), QString("undo"), QString("redo"), QString("off")}) {
      const auto id = phase == "undo" ? QString("edit.undo")
                    : phase == "redo" ? QString("edit.redo") : outline->id;
      QTRY_VERIFY(commands->get(id)->enabled);
      QVERIFY(commands->trigger(id)); barrier();
      QTRY_COMPARE(outline->checked, phase == "on" || phase == "redo");
      QVERIFY(!shadow->checked);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      savePhase("outline-" + phase);
    }

    QVERIFY(commands->trigger(shadow->id)); barrier();
    QTRY_VERIFY(shadow->checked && !outline->checked);
    QVERIFY(commands->trigger(outline->id)); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);

    QSignalSpy prepared(session, &lm::DocumentSession::characterFormatPrepared);
    QTRY_VERIFY(session->characterFormatAvailable());
    QVERIFY(session->requestCharacterFormat(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
    const auto dialogValues = prepared.last()[3].toMap();
    QVERIFY(dialogValues.value("shadow").toBool());
    QVERIFY(dialogValues.value("outline").toBool());

    savePhase("shadow-outline-both");
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!shadow->enabled && !shadow->stateObserved);
    QVERIFY(!outline->enabled && !outline->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(shadow->enabled && shadow->checked);
    QTRY_VERIFY(outline->enabled && outline->checked);
    QVERIFY(!session->dirty());

    QVERIFY(commands->trigger("writer.clearDirectFormatting")); barrier();
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    savePhase("shadow-outline-clear");

    key(1028 | 0x2000); key(1027); // collapsed caret inside Alpha
    QVERIFY(commands->trigger(shadow->id)); barrier();
    QVERIFY(commands->trigger(outline->id)); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);
    savePhase("shadow-outline-collapsed");

    key(1029 | 0x2000); // unformatted Beta
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Official IsActivePayload reports false for mixed ranges.
    QTRY_VERIFY(shadow->stateObserved && shadow->enabled && !shadow->checked);
    QTRY_VERIFY(outline->stateObserved && outline->enabled && !outline->checked);
    QVERIFY(commands->trigger(shadow->id)); barrier();
    QVERIFY(commands->trigger(outline->id)); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);
    savePhase("shadow-outline-mixed-on");

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    savePhase("shadow-outline-mixed-undo");

    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(shadow->checked && outline->checked);
    QVERIFY(commands->trigger("writer.clearDirectFormatting")); barrier();
    QTRY_VERIFY(!shadow->checked && !outline->checked);
    savePhase("shadow-outline-clear");

    emit session->commandState(".uno:Shadowed", "invalid");
    emit session->commandState(".uno:OutlineFont", "disabled");
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked && !commands->trigger(shadow->id));
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked && !commands->trigger(outline->id));
    session->close(true);
    QVERIFY(!shadow->enabled && !shadow->stateObserved && shadow->value.isEmpty());
    QVERIFY(!outline->enabled && !outline->stateObserved && outline->value.isEmpty());

    open("readonly reset.odt");
    QFile roFile(owned);
    QVERIFY(roFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = roFile.readAll();
    roFile.close();
    shadow = commands->get("writer.shadow");
    outline = commands->get("writer.outlineFont");
    QVERIFY(session->readOnly());
    for (auto *cmd : {shadow, outline}) {
      QVERIFY(!cmd->enabled && !commands->trigger(cmd->id));
      emit session->commandState(cmd->uno, "true");
      QVERIFY(!cmd->enabled && !commands->trigger(cmd->id));
    }
    QVERIFY(!session->dirty());
    QVERIFY(roFile.open(QIODevice::ReadOnly));
    QCOMPARE(roFile.readAll(), readonlyBytes);
  }
  void clearDirectFormattingWorkflow() {
    open("reset validation.odt");
    auto *reset = commands->get("writer.clearDirectFormatting");
    QVERIFY(reset && !reset->checkable && !reset->requiresValue);
    QCOMPARE(reset->shortcut, QString("Ctrl+M"));
    QTRY_VERIFY(reset->stateObserved && reset->enabled);
    QVERIFY(!session->dirty());
    key(1029 | 0x2000); key(1028 | 0x2000);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Arrange the controlled selection with the previously verified typed
    // native contract. Inherited-style initial family state remains PARKED;
    // this test does not claim the font selector bootstraps that state.
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})"); barrier();
    QTRY_COMPARE(commands->get("writer.fontName")->value, QString("Liberation Mono"));
    QVERIFY(commands->setValue("writer.fontSize", "18.5")); barrier();
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold" )->enabled);
    QVERIFY(commands->trigger("writer.bold")); barrier();
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    for (const auto *id : {"writer.italic", "writer.underline"}) {
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      QTRY_VERIFY(commands->get(id)->checked);
    }
    QTRY_VERIFY(commands->get("writer.strikeout")->enabled);
    QVERIFY(commands->trigger("writer.strikeout")); barrier();
    QTRY_VERIFY(commands->get("writer.strikeout")->checked);
    QTRY_VERIFY(commands->get("writer.alignCenter" )->enabled);
    QVERIFY(commands->trigger("writer.alignCenter")); barrier();
    QTRY_VERIFY(commands->get("writer.alignCenter")->checked);
    QTRY_VERIFY(commands->get("writer.bullets")->enabled);
    QVERIFY(commands->trigger("writer.bullets")); barrier();
    QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentIncrease")->enabled);
    QVERIFY(commands->trigger("writer.indentIncrease")); barrier();
    QTRY_VERIFY(commands->get("writer.indentDecrease")->enabled);
    QTRY_VERIFY(commands->get("writer.lineSpacing15" )->enabled);
    QVERIFY(commands->trigger("writer.lineSpacing15")); barrier();
    QTRY_VERIFY(commands->get("writer.lineSpacing15")->checked);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto evidence = formattingEvidenceDir();
    const auto appliedCopy = harness.workPath() + "/BIU applied 中文.odt";
    for (const auto &phase : {QString("direct"), QString("reset"), QString("undo"), QString("redo")}) {
      if (phase != "direct") {
        const auto id = phase == "reset" ? reset->id : phase == "undo" ? QString("edit.undo") : QString("edit.redo");
        QTRY_VERIFY(commands->get(id)->enabled);
        QVERIFY(commands->trigger(id)); barrier();
      }
      const bool direct = phase == "direct" || phase == "undo";
      QTRY_COMPARE(commands->get("writer.fontSize")->value, direct ? QString("18.5") : QString());
      QTRY_COMPARE(commands->get("writer.fontName")->value, direct ? QString("Liberation Mono") : QString("Liberation Serif"));
      QTRY_COMPARE(commands->get("writer.bold")->checked, direct);
      QTRY_COMPARE(commands->get("writer.italic")->checked, direct);
      QTRY_COMPARE(commands->get("writer.underline")->checked, direct);
      QTRY_COMPARE(commands->get("writer.strikeout")->checked, direct);
      QTRY_COMPARE(commands->get("writer.alignCenter")->checked, direct);
      QTRY_COMPARE(commands->get("writer.lineSpacing15")->checked, direct);
      // Pinned Core clears direct character/paragraph attributes but keeps
      // the existing list identity and level. Do not assume list removal.
      QTRY_VERIFY(commands->get("writer.bullets")->checked && commands->get("writer.indentDecrease")->enabled);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("combined-" + phase);
      if (phase == "direct") QVERIFY(QFile::copy(owned, appliedCopy));
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-reset-" + phase + ".odt"));
      }
    }
    session->open(QUrl::fromLocalFile(appliedCopy));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); key(1028 | 0x2000); key(1027);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    for (const auto *id : {"writer.bold", "writer.italic", "writer.underline"})
      QTRY_VERIFY(commands->get(id)->checked && commands->get(id)->enabled);
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!reset->enabled && !reset->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    for (const auto &position : {qMakePair(1028 | 0x2000, QString("12")), qMakePair(1029 | 0x2000, QString("18"))}) {
      key(position.first);
      QTRY_COMPARE(commands->get("writer.fontSize")->value, position.second);
      QTRY_VERIFY(reset->enabled && commands->get("writer.bullets")->checked && commands->get("writer.indentDecrease")->enabled);
      QTRY_VERIFY(commands->get("writer.alignLeft")->checked && commands->get("writer.lineSpacing1")->checked);
    }
    QVERIFY(!session->dirty());
    // A real collapsed caret inside the first word must reset that word only,
    // retain surrounding direct formatting and restore it through Undo/Redo.
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})"); barrier();
    QTRY_COMPARE(commands->get("writer.fontName")->value, QString("Liberation Mono"));
    QVERIFY(commands->setValue("writer.fontSize", "18.5")); barrier();
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QTRY_VERIFY(commands->get("writer.bold")->enabled && !commands->get("writer.bold")->checked);
    QVERIFY(commands->trigger("writer.bold")); barrier(); QTRY_VERIFY(commands->get("writer.bold")->checked);
    key(1028 | 0x2000); key(1027); // Ctrl+Home then Right: inside Alpha, no selection
    for (const auto &phase : {QString("reset"), QString("undo"), QString("redo")}) {
      const auto id = phase == "reset" ? reset->id : phase == "undo" ? QString("edit.undo") : QString("edit.redo");
      QTRY_VERIFY(commands->get(id)->enabled); QVERIFY(commands->trigger(id)); barrier();
      const bool direct = phase == "undo";
      QTRY_COMPARE(commands->get("writer.fontSize")->value, direct ? QString("18.5") : QString("12"));
      QTRY_COMPARE(commands->get("writer.fontName")->value, direct ? QString("Liberation Mono") : QString("Liberation Serif"));
      QTRY_COMPARE(commands->get("writer.bold")->checked, direct);
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("collapsed-" + phase);
      if (!evidence.isEmpty()) QVERIFY(QFile::copy(owned, evidence + "/native-reset-collapsed-" + phase + ".odt"));
    }
    session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    key(1028 | 0x2000); key(1027); QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("12"));
    key(1029 | 0x2000); QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));
    QVERIFY(!session->dirty());
    // Invalid/disabled availability must block both UI and the registered
    // shortcut; swallowing it prevents raw-key fallback to a second dispatch.
    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    for (const auto &payload : {QString("invalid"), QString("disabled")}) {
      emit session->commandState(".uno:ResetAttributes", payload);
      QVERIFY(!reset->enabled && !commands->trigger(reset->id));
      QKeyEvent shortcut(QEvent::KeyPress, Qt::Key_M, Qt::ControlModifier);
      QVERIFY(commands->dispatchKey(&shortcut));
      QCOMPARE(triggered.size(), 0); QVERIFY(!session->dirty());
    }
    session->close(true);
    QVERIFY(!reset->enabled && !reset->stateObserved && reset->value.isEmpty());
    open("readonly reset.odt"); reset = commands->get("writer.clearDirectFormatting");
    QTRY_COMPARE(harness.commandStates().value(".uno:ResetAttributes"), QString("disabled"));
    QVERIFY(session->readOnly() && !reset->enabled && !commands->trigger(reset->id));
    emit session->commandState(".uno:ResetAttributes", "enabled"); // stale writable callback fault injection
    QVERIFY(!reset->enabled && !commands->trigger(reset->id));
    QSignalSpy readonlyTriggered(commands, &lm::CommandRegistry::triggered);
    QKeyEvent readonlyShortcut(QEvent::KeyPress, Qt::Key_M, Qt::ControlModifier);
    QVERIFY(commands->dispatchKey(&readonlyShortcut));
    QCOMPARE(readonlyTriggered.size(), 0); QVERIFY(!session->dirty());
  }
  void clearDirectFormattingNativeNoOp() {
    open("styles validation.odt");
    auto *reset = commands->get("writer.clearDirectFormatting");
    QTRY_VERIFY(reset->enabled);
    QTRY_COMPARE(harness.commandStates().value(".uno:ModifiedStatus"), QString("false"));
    QTRY_COMPARE(harness.commandStates().value(".uno:Undo"), QString("disabled"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    // No hidden selection change: first call is at the initial collapsed caret.
    // Native Core reports modified even with no undo item. Preserve that signal
    // rather than clearing dirty based on our assumption that nothing changed.
    for (const bool select : {false, true}) {
      if (select) { QVERIFY(commands->trigger("edit.selectAll")); barrier(); }
      QVERIFY(commands->trigger(reset->id)); barrier();
      QTRY_COMPARE(harness.commandStates().value(".uno:ModifiedStatus"), QString("true"));
      QTRY_COMPARE(harness.commandStates().value(".uno:Undo"), QString("disabled"));
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      QSignalSpy protectedClose(session, &lm::DocumentSession::protectedAction);
      session->close();
      QCOMPARE(protectedClose.size(), 1);
      QVERIFY(session->ready() && session->dirty());
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("no-op");
    }
  }
  void paragraphStyleRegistryWorkflow() {
    open("styles validation.odt");
    auto *style = commands->get("writer.paragraphStyle");
    QVERIFY(style && style->requiresValue);
    QTRY_VERIFY(style->enabled);
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QVERIFY(session->paragraphStyles().contains("LMBodyA") && session->paragraphStyles().contains("LMBodyB"));
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(style->id));
    for (const auto &invalid : {QString(), QString("Unknown style must not be created"), QString(".uno:ResetAttributes")})
      QVERIFY(!commands->setValue(style->id, invalid));
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    key(1029 | 0x2000);
    QTRY_COMPARE(style->value, QString("LMBodyB"));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_COMPARE(style->value, QString("LMBodyA"));
    QVERIFY(commands->setValue(style->id, "Heading 1")); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    key(1028 | 0x2000); QTRY_COMPARE(style->value, QString("LMBodyA"));
    key(1029 | 0x2000); QTRY_COMPARE(style->value, QString("LMBodyB"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!style->enabled && style->value.isEmpty() && session->paragraphStyles().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    key(1029 | 0x2000); QTRY_COMPARE(style->value, QString("Heading 1"));
    QVERIFY(commands->setValue(style->id, "Text body")); barrier();
    QTRY_VERIFY(!style->value.isEmpty() && style->value != "Heading 1");
    const auto bodyDisplay = style->value;
    qInfo() << "native body display alias" << bodyDisplay;
    QVERIFY(!session->paragraphStyles().contains(bodyDisplay));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_COMPARE(style->value, QString("Heading 1"));
    // Same cursor value is not a no-op for a mixed selection: the first
    // paragraph is still Heading 1. Apply the actual native display alias.
    QVERIFY(commands->setValue(style->id, bodyDisplay)); barrier();
    key(1028 | 0x2000); QTRY_COMPARE(style->value, bodyDisplay);
    key(1029 | 0x2000); QTRY_COMPARE(style->value, bodyDisplay);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_COMPARE(style->value, bodyDisplay);
    key(1029 | 0x2000); QTRY_COMPARE(style->value, bodyDisplay);
    session->close();
    QVERIFY(!style->enabled && style->value.isEmpty());
    session->open(QUrl::fromLocalFile(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly styles.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly() && !style->enabled);
    QVERIFY(!commands->setValue(style->id, "Heading 1"));
    QVERIFY(!session->dirty());
    QString error;
    QVERIFY(lm::parseParagraphStyles(R"({"commandName":".uno:StyleApply","commandValues":{"ParagraphStyles":["Heading 1"],"Commands":[{"id":".uno:ResetAttributes"}]}})", &error)==QStringList{"Heading 1"});
    QVERIFY(error.isEmpty());
    QVERIFY(lm::parseCharacterStyles(R"({"commandName":".uno:StyleApply","commandValues":{"CharacterStyles":["Strong Emphasis"],"ParagraphStyles":["Heading 1"]}})", &error)==QStringList{"Strong Emphasis"});
    QVERIFY(error.isEmpty());
    QVERIFY(lm::parseParagraphStyles(R"({"commandName":".uno:StyleApply","commandValues":{"Commands":[{"id":".uno:ResetAttributes"}]}})", &error).isEmpty());
    QVERIFY(!error.isEmpty());
    QVERIFY(lm::parseCharacterStyles(R"({"commandName":".uno:StyleApply","commandValues":{"ParagraphStyles":["Heading 1"]}})", &error).isEmpty());
    QVERIFY(!error.isEmpty());
  }
  void nativeSelectionAndTypedArguments() {
    open();
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:FontHeight"), QString("12"), 10000);
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"), QString("Liberation Serif"));
    QVERIFY(!session->dirty());
    key(1029 | 0x2000); // Native document end, last uniform paragraph.
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"), QString("Liberation Sans"));
    QVERIFY(!session->dirty());
    session->command(".uno:SelectAll");
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("0"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"), QString());
    qInfo() << "mixed text context" << session->textContextValid();
    // Official svx.sdi/svxitems.sdi member identities and types.
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})");
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18.5"));
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("0"));
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18.5"));
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"), QString("Liberation Mono"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"), QString());
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"), QString("Liberation Mono"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(!session->dirty());
    harness.clearCommandStates();
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18.5"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"), QString("Liberation Mono"));
    QVERIFY(!session->dirty());
  }
  void authoritativeCharacterSelectionStateGuards() {
    const auto caseName = QString::fromLatin1(QTest::currentTestFunction());
    QString openError;
    if (!harness.openOwnedDocument(
            QStringLiteral("formatting validation.odt"), caseName, 20000,
            &openError, caseName + QStringLiteral(" 中文 font.odt")))
      QFAIL(qPrintable(openError));
    owned = harness.ownedDocumentPath();
    session = harness.session();
    commands = harness.commands();
    auto *family = commands->get("writer.fontName");
    auto *size = commands->get("writer.fontSize");
    auto *bold = commands->get("writer.bold");
    auto *italic = commands->get("writer.italic");
    QVERIFY(family && size && bold && italic);
    QTRY_VERIFY_WITH_TIMEOUT(session->textContextValid(), 10000);

    auto *state = lm::test::SessionTestAccess::characterFormatState(*session);
    auto *engine = lm::test::SessionTestAccess::engine(*session);
    QVERIFY(state && engine);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const bool dirty = session->dirty();
    const bool undo = commands->get("edit.undo")->enabled;
    const bool redo = commands->get("edit.redo")->enabled;
    const auto arm = [&](quint64 ticket) {
      state->selectionTicket = ticket;
      state->selectionContextGeneration = generation;
      state->selectionDeadline->start(60000);
    };
    const auto uniform = lm::KitCharacterState{
        7,
        {lm::CharacterValueState::Uniform,
         QStringLiteral("Liberation Mono")},
        {lm::CharacterValueState::Uniform, 370},
        {lm::CharacterValueState::Uniform, true},
        {lm::CharacterValueState::Uniform, false}};
    const auto mixed = lm::KitCharacterState{
        7,
        {lm::CharacterValueState::Mixed, std::nullopt},
        {lm::CharacterValueState::Mixed, std::nullopt},
        {lm::CharacterValueState::Mixed, std::nullopt},
        {lm::CharacterValueState::Mixed, std::nullopt}};

    arm(101);
    emit engine->characterSelectionStateResult(epoch, 101, generation,
                                                uniform.payload(), true, {});
    QCOMPARE(family->value, QString("Liberation Mono"));
    QCOMPARE(size->value, QString("18.5"));
    QVERIFY(bold->checked && !bold->indeterminate);
    QVERIFY(!italic->checked && !italic->indeterminate);
    QCOMPARE(session->dirty(), dirty);
    QCOMPARE(commands->get("edit.undo")->enabled, undo);
    QCOMPARE(commands->get("edit.redo")->enabled, redo);

    arm(102);
    emit engine->characterSelectionStateResult(epoch - 1, 102, generation,
                                                mixed.payload(), true, {});
    QCOMPARE(family->value, QString("Liberation Mono"));
    QCOMPARE(state->selectionTicket, quint64(102));
    emit engine->characterSelectionStateResult(epoch, 102, generation + 1,
                                                mixed.payload(), true, {});
    QCOMPARE(family->value, QString("Liberation Mono"));
    QCOMPARE(state->selectionTicket, quint64(102));
    emit engine->characterSelectionStateResult(epoch, 103, generation,
                                                mixed.payload(), true, {});
    QCOMPARE(family->value, QString("Liberation Mono"));
    QCOMPARE(state->selectionTicket, quint64(102));

    emit engine->characterSelectionStateResult(epoch, 102, generation,
                                                mixed.payload(), true, {});
    QVERIFY(family->indeterminate && size->indeterminate &&
            bold->indeterminate && italic->indeterminate);
    QCOMPARE(family->value, QString());
    QCOMPARE(size->value, QString());
    QVERIFY(!state->selectionTicket && !state->selectionDeadline->isActive());
    QCOMPARE(session->dirty(), dirty);

    arm(104);
    emit engine->characterSelectionStateResult(
        epoch, 104, generation, {}, false,
        QStringLiteral("controlled character-state failure"));
    QVERIFY(!family->enabled && !size->enabled && !bold->enabled &&
            !italic->enabled);
    QVERIFY(state->selectionError.contains("controlled"));
    QCOMPARE(session->dirty(), dirty);

    arm(105);
    state->selectionDeadline->start(1);
    QTRY_VERIFY_WITH_TIMEOUT(!state->selectionDeadline->isActive(), 1000);
    QVERIFY(!state->selectionTicket &&
            state->selectionError.contains("timed out"));
    QVERIFY(!family->enabled && !size->enabled);

    arm(106);
    lm::test::SessionTestAccess::resetDocument(*session);
    QVERIFY(!state->selectionTicket && state->selectionData.isEmpty());
    emit engine->characterSelectionStateResult(epoch, 106, generation,
                                                uniform.payload(), true, {});
    QVERIFY(!family->enabled && !size->enabled && !session->dirty());
  }
  void formatPaintbrushWorkflow() {
    open();
    auto *action = commands->get("writer.formatPaintbrush");
    QVERIFY(action && action->uno == ".uno:FormatPaintbrush" &&
            action->checkable && !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->formatPaintbrushKnown() &&
                                 session->formatPaintbrushAvailable() &&
                                 action->stateObserved && action->enabled &&
                                 !action->checked,
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:FontHeight"), QString("12"),
                              10000);
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"),
                 QString("Liberation Serif"));
    for (int i = 0; i < 3; ++i)
      key(1027);
    const QPoint target(qRound(session->caret().x()),
                        qRound(session->caret().y() +
                               session->caret().height() / 2.0));
    key(1029 | 0x2000); // Native document end, 18 pt Liberation Sans.
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->setFormatPaintbrushActive(true, false, epoch - 1));
    QVERIFY(!session->dirty());
    session->command(
        ".uno:FormatPaintbrush",
        R"({"PersistentCopy":{"type":"boolean","value":false}})");
    QVERIFY(session->error().contains("typed Clone Formatting"));
    QVERIFY(!session->dirty());
    QSignalSpy stateFinished(
        session, &lm::DocumentSession::formatPaintbrushStateFinished);
    QSignalSpy applied(
        session, &lm::DocumentSession::formatPaintbrushApplyFinished);
    QVERIFY(commands->trigger("writer.formatPaintbrush"));
    QVERIFY(session->formatPaintbrushPending() && !action->enabled);
    QTRY_COMPARE_WITH_TIMEOUT(stateFinished.size(), 1, 10000);
    QVERIFY2(stateFinished.last()[3].toString().isEmpty(),
             qPrintable(stateFinished.last()[3].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:FormatPaintbrush"),
                              QString("true"), 10000);
    QTRY_VERIFY(session->formatPaintbrushActive() && action->checked &&
                action->enabled);
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, target, 1, 1, 0);
    QVERIFY(session->formatPaintbrushPending() && !action->enabled);
    session->command(".uno:Bold", {});
    QVERIFY(session->error().contains("Wait for Clone Formatting"));
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, target, 1, 1, 0);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 10000);
    QVERIFY2(applied.last()[1].toBool(),
             qPrintable(applied.last()[2].toString()));
    QTRY_COMPARE_WITH_TIMEOUT(harness.commandStates().value(".uno:FormatPaintbrush"),
                              QString("false"), 10000);
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown() &&
                commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("12"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"),
                 QString("Liberation Serif"));
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QSignalSpy commandResults(session,
                              &lm::DocumentSession::commandResult);
    QVERIFY(commands->trigger("edit.redo"));
    QTRY_VERIFY_WITH_TIMEOUT(!commandResults.isEmpty(), 10000);
    QCOMPARE(QJsonDocument::fromJson(commandResults.last()[0].toByteArray())
                 .object().value("commandName").toString(),
             QString(".uno:Redo"));
    barrier();
    key(1029 | 0x2000);
    key(1028 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    QTRY_VERIFY(session->dirty());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    for (int i = 0; i < 3; ++i)
      key(1027);
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"),
                 QString("Liberation Sans"));
    QVERIFY(!session->dirty());

    const auto readonly = harness.workPath() + "/clone formatting readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(session->formatPaintbrushKnown());
    QVERIFY(!session->formatPaintbrushAvailable() && !action->enabled &&
            !commands->trigger("writer.formatPaintbrush"));
    QVERIFY(!session->setFormatPaintbrushActive(
        true, false, session->documentEpoch()));
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);

  }
  void mixedScriptFontWorkflow() {
    open("mixed script formatting.odt");
    auto *family = commands->get("writer.fontName"), *size = commands->get("writer.fontSize");
    QVERIFY(family && size);
    // Real script-specific navigation, measured against the pinned Core.
    // No catalogue value or hidden application bootstrap stands in for state.
    const auto cursorState = [&](const QString &font, const QString &height) {
      QTRY_VERIFY(family->enabled && size->enabled);
      QTRY_COMPARE(family->value, font); QTRY_COMPARE(size->value, height);
      QVERIFY(!family->indeterminate && !size->indeterminate);
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    };
    key(1028 | 0x2000); key(1027); cursorState("Liberation Serif", "12");
    for (int i = 0; i < 6; ++i) key(1027);
    cursorState("DejaVu Sans", "20"); key(1026 | 0x1000);
    QSignalSpy selected(session, &lm::DocumentSession::selectionReady);
    session->requestSelection(); QTRY_VERIFY(!selected.isEmpty());
    QCOMPARE(selected.last()[0].toString(), QString("中")); cursorState("DejaVu Sans", "20");
    key(1029 | 0x2000); cursorState("DejaVu Sans", "24");
    key(1028 | 0x2000); for (int i = 0; i < 13; ++i) key(1027);
    cursorState("Liberation Serif", "12");
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(family->enabled && size->enabled && family->indeterminate && size->indeterminate);
    QCOMPARE(harness.commandStates().value(".uno:FontHeight"), QString("0"));
    QCOMPARE(harness.commandStates().value(".uno:CharFontName"), QString());
    QVERIFY(!session->dirty());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyResetSave("cjk-" + phase);
      const auto evidence = formattingEvidenceDir();
      if (!evidence.isEmpty()) { QVERIFY(QDir().mkpath(evidence)); QVERIFY(QFile::copy(owned, evidence + "/native-cjk-" + phase + ".odt")); }
    };
    QVERIFY(commands->setValue(family->id, "Liberation Mono")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QTRY_VERIFY(size->indeterminate && session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(family->indeterminate && size->indeterminate);
    QVERIFY(session->dirty()); // Native Modified=false cannot erase an unsaved operation guard.
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QTRY_VERIFY(size->indeterminate && session->dirty() && !session->dirtyStateUnknown());
    savePhase("family");
    QVERIFY(commands->setValue(size->id, "18.5")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase("size");
    QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(size->indeterminate && session->dirty() && !session->dirtyStateUnknown()); savePhase("undo-size");
    QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown()); savePhase("redo-size");
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!family->stateObserved && !size->stateObserved && !family->enabled && !size->enabled);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    // Real user navigation flushes inherited state; no hidden bootstrap or
    // font-catalogue fallback is added to the application.
    key(1028 | 0x2000); key(1027);
    QTRY_COMPARE(family->value, QString("Liberation Mono")); QTRY_COMPARE(size->value, QString("18.5"));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(!family->indeterminate && !size->indeterminate); QVERIFY(!session->dirty());
    open("readonly mixed script.odt"); QVERIFY(session->readOnly());
    for (const auto &id : {QString("writer.fontName"), QString("writer.fontSize")}) {
      auto *c = commands->get(id);
      const auto value = id == "writer.fontName" ? QString("Liberation Mono") : QString("18.5");
      emit session->commandState(c->uno, value);
      QVERIFY(!c->enabled && !commands->setValue(c->id, value));
    }
    QVERIFY(!session->dirty());
  }
  void readOnlyRejectsFormatting() {
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    auto *size = commands->get("writer.fontSize");
    auto *family = commands->get("writer.fontName");
    QVERIFY(size && family);
    // Read-only controls remain disabled, but the typed selection snapshot is
    // still authoritative and readable. Wait for that snapshot instead of
    // accidentally preserving the transient native "disabled" callback seen
    // during document loading.
    QTRY_VERIFY(size->stateObserved && family->stateObserved);
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(!size->enabled && !family->enabled);
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"),
                 QString("12"));
    QTRY_COMPARE(harness.commandStates().value(".uno:CharFontName"),
                 QString("Liberation Serif"));
    const auto beforeHeight = harness.commandStates().value(".uno:FontHeight");
    const auto beforeFamily = harness.commandStates().value(".uno:CharFontName");
    QVERIFY(!commands->setValue(size->id, "18.5"));
    QVERIFY(!commands->setValue(family->id, "Liberation Mono"));
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})");
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    barrier();
    QCOMPARE(harness.commandStates().value(".uno:FontHeight"), beforeHeight);
    QCOMPARE(harness.commandStates().value(".uno:CharFontName"), beforeFamily);
    QVERIFY(!session->increaseFontSizeAvailable() &&
            !session->decreaseFontSizeAvailable());
    QVERIFY(!commands->get("writer.increaseFontSize")->enabled &&
            !commands->get("writer.decreaseFontSize")->enabled);
    QVERIFY(!session->increaseFontSize(session->documentEpoch(),
                                       session->textContextGeneration()));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
  }
  void registryFontWorkflow() {
    open();
    auto *size = commands->get("writer.fontSize");
    auto *family = commands->get("writer.fontName");
    QVERIFY(size && family && size->requiresValue && family->requiresValue);
    QTRY_VERIFY(size->enabled && family->enabled);
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(size->stateObserved && !size->indeterminate);
    key(1029 | 0x2000);
    QTRY_COMPARE(size->value, QString("18"));
    QTRY_COMPARE(family->value, QString("Liberation Sans"));
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(size->indeterminate && family->indeterminate);
    QVERIFY(size->value.isEmpty() && family->value.isEmpty());
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(size->id));
    QVERIFY(!commands->trigger(family->id));
    for (const auto *value : {"", "1", "0", "-1", "1000", "12.55", "nan", "1e2", "12pt"})
      QVERIFY(!commands->setValue(size->id, value));
    for (const auto &value : {QString(), QString("   "), QString("a\nb"), QString(257, 'x')})
      QVERIFY(!commands->setValue(family->id, value));
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    QVERIFY(commands->setValue(size->id, "18.5")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QVERIFY(!size->indeterminate);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(size->indeterminate);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(size->value, QString("18.5"));
    QVERIFY(commands->setValue(family->id, "Liberation Mono")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QVERIFY(!family->indeterminate && session->dirty());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(family->indeterminate);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!size->enabled && !family->enabled);
    QVERIFY(!size->stateObserved && size->value.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(size->enabled && family->enabled);
    QTRY_COMPARE(size->value, QString("18.5"));
    QTRY_COMPARE(family->value, QString("Liberation Mono"));
    session->close(true);
    QVERIFY(!size->enabled && !family->enabled);
    QVERIFY(size->value.isEmpty() && family->value.isEmpty());
    QVERIFY(!commands->setValue(size->id, "12"));
    QVERIFY(!commands->setValue(family->id, "Liberation Serif"));
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly formatting.odt");
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(session->readOnly() && !size->enabled && !family->enabled);
    QVERIFY(!commands->setValue(size->id, "12"));
    QVERIFY(!commands->setValue(family->id, "Liberation Serif"));
    QVERIFY(!session->dirty());
  }
  void fontSizeAfterCaretMotion() {
    open();
    auto *size = commands->get("writer.fontSize");
    auto *grow = commands->get("writer.increaseFontSize");
    auto *shrink = commands->get("writer.decreaseFontSize");
    QVERIFY(size && grow && shrink);
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_COMPARE(session->cursorPosition(), 0);
    QTRY_VERIFY(grow->enabled && shrink->enabled);
    for (int i = 1; i <= 3; ++i) {
      const auto before = session->textContextGeneration();
      key(1027); // Right inside Alpha
      barrier();
      QTRY_COMPARE(session->cursorPosition(), i);
      QVERIFY(session->textContextGeneration() > before);
      QVERIFY(!session->increaseFontSize(session->documentEpoch(), before));
      QTRY_VERIFY(grow->enabled && shrink->enabled);
      QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    }
    QSignalSpy done(session, &lm::DocumentSession::fontSizeStepFinished);
    QVERIFY(commands->trigger(grow->id));
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 10000);
    QVERIFY2(done.last()[4].toBool(), qPrintable(done.last()[5].toString()));
    QTRY_COMPARE(size->value, QString("14"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(size->indeterminate && !grow->enabled && !shrink->enabled);
  }
  void fontSizeAtSavedRunBoundary() {
    open();
    auto *size = commands->get("writer.fontSize");
    auto *grow = commands->get("writer.increaseFontSize");
    auto *shrink = commands->get("writer.decreaseFontSize");
    QVERIFY(size && grow && shrink);
    QTRY_COMPARE(size->value, QString("12"));
    for (int i = 0; i < 3; ++i)
      key(1027);
    for (int i = 0; i < 3; ++i)
      key(1026 | 0x1000); // Select Alp backwards.
    QTRY_COMPARE(session->cursorPosition(), 0);
    QTRY_COMPARE(session->anchorPosition(), 3);
    QTRY_VERIFY(grow->enabled && shrink->enabled);
    QSignalSpy done(session, &lm::DocumentSession::fontSizeStepFinished);
    QVERIFY(commands->trigger(grow->id));
    QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 10000);
    QVERIFY2(done.last()[4].toBool(), qPrintable(done.last()[5].toString()));
    QTRY_COMPARE(size->value, QString("14"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    if (const auto dir = formattingEvidenceDir(); !dir.isEmpty()) {
      QVERIFY(QDir().mkpath(dir));
      QVERIFY(QFile::copy(owned, dir + "/height-range.odt"));
    }
    const auto previous = session->documentEpoch();
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->documentEpoch() != previous, 20000);
    QTRY_COMPARE(size->value, QString("14"));
    QTRY_VERIFY(grow->enabled && shrink->enabled);
    key(1028 | 0x2000);
    for (int position : {1, 2, 3, 4, 5, 4, 3, 2}) {
      const auto generation = session->textContextGeneration();
      key(position > session->cursorPosition() ? 1027 : 1026);
      QTRY_COMPARE(session->cursorPosition(), position);
      // The new text context itself must carry the new size.
      QCOMPARE(size->value, position <= 3 ? QString("14") : QString("12"));
      QVERIFY(grow->enabled && shrink->enabled);
      QVERIFY(!session->decreaseFontSize(session->documentEpoch(), generation));
      QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    }
  }
  void fontSizeStepWorkflow() {
    open();
    auto *size = commands->get("writer.fontSize");
    auto *increase = commands->get("writer.increaseFontSize");
    auto *decrease = commands->get("writer.decreaseFontSize");
    QVERIFY(size && increase && decrease);
    QCOMPARE(increase->uno, QString(".uno:Grow"));
    QCOMPARE(decrease->uno, QString(".uno:Shrink"));
    QVERIFY(!increase->requiresValue && !decrease->requiresValue);
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(size->indeterminate);
    QVERIFY(commands->setValue(size->id, "12"));
    barrier();
    QTRY_COMPARE(size->value, QString("12"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(session->increaseFontSizeAvailable() &&
                session->decreaseFontSizeAvailable() &&
                increase->enabled && decrease->enabled);
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->increaseFontSize(epoch - 1, generation));
    QVERIFY(!session->increaseFontSize(epoch, generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session,
                        &lm::DocumentSession::fontSizeStepFinished);
    QVERIFY(commands->trigger(increase->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    QCOMPARE(finished.last()[2].toString(), QString(".uno:Grow"));
    QCOMPARE(finished.last()[3].toDouble(), 14.0);
    QTRY_COMPARE(size->value, QString("14"));
    QVERIFY(!session->fontSizeStepPending() &&
            session->fontSizeStepError().isEmpty());
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown() &&
                commands->get("edit.undo")->enabled);

    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled &&
                increase->enabled && decrease->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(size->value, QString("14"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_COMPARE(size->value, QString("14"));

    const auto mixed = harness.workPath() + "/font step mixed selection.odt";
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("mixed script formatting.odt"),
        mixed));
    owned = mixed;
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(size->indeterminate && !increase->enabled &&
                !decrease->enabled);
    QVERIFY(!session->increaseFontSize(session->documentEpoch(),
                                       session->textContextGeneration()));
    QVERIFY(!session->dirty());

    QVERIFY(commands->setValue(size->id, "2"));
    barrier();
    QTRY_COMPARE(size->value, QString("2"));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(increase->enabled && !decrease->enabled);
    const auto resultCount = finished.size();
    session->command(".uno:Shrink");
    QCoreApplication::processEvents();
    QCOMPARE(finished.size(), resultCount);
    QVERIFY(!session->dirty());
    QVERIFY(session->fontSizeStepError().contains("limit"));

    QVERIFY(commands->setValue(size->id, "999.9"));
    barrier();
    QTRY_COMPARE(size->value, QString("999.9"));
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 4, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QTRY_VERIFY(!increase->enabled && decrease->enabled);
    session->command(".uno:Grow", R"({"unexpected":true})");
    QCoreApplication::processEvents();
    QVERIFY(!session->dirty());
    QVERIFY(session->fontSizeStepError().contains("arguments"));
  }
  void fontColorWorkflow() {
    open("font color validation.odt");
    auto *color = commands->get("writer.fontColor");
    QVERIFY(color && color->requiresValue && color->uno == ".uno:Color");
    QTRY_VERIFY(color->enabled && color->stateObserved);
    QTRY_COMPARE(color->value, QString("#ff0000"));
    QVERIFY(!color->indeterminate && !session->dirty());

    const auto verify = [&](const QString &phase, const QString &path) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_font_color.py"),
                    phase, path});
      QVERIFY(oracle.waitForFinished(10000));
      const auto error = oracle.readAllStandardError();
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0, error.constData());
    };
    verify("baseline", owned);

    // Native cursor and selection callbacks own the displayed state.
    key(1029 | 0x2000); // Ctrl+End.
    QTRY_COMPARE(color->value, QString("#0000ff"));
    key(1028 | 0x2000); // Ctrl+Home.
    QTRY_COMPARE(color->value, QString("#ff0000"));
    QVERIFY(!commands->setValue(color->id, "#FF0000")); // exact no-op
    for (const auto *invalid : {"", "red", "#123", "#12345678", "#gg0000",
                                "0xff0000", "#008000\n"})
      QVERIFY(!commands->setValue(color->id, invalid));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);

    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(color->stateObserved && color->indeterminate);
    QVERIFY(color->value.isEmpty());
    QVERIFY(commands->setValue(color->id, "#008000")); barrier();
    QTRY_COMPARE(color->value, QString("#008000"));
    QVERIFY(!color->indeterminate);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown() &&
                commands->get("edit.undo")->enabled);

    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(color->indeterminate && color->value.isEmpty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    // The generic formatting receipt reports success=false even after Core
    // changes history. Preserve the existing fail-safe dirty fence until save;
    // native state and Redo still prove the Undo itself completed.
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_COMPARE(color->value, QString("#008000"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    verify("green", owned);
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!color->enabled && !color->stateObserved && color->value.isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_COMPARE(color->value, QString("#008000"));
    QVERIFY(!color->indeterminate);
    QVERIFY(!commands->setValue(color->id, "#008000"));
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly font color.odt");
    QFile readOnlyFile(readonly); QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    const auto before = readOnlyFile.readAll(); readOnlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QTRY_VERIFY(session->readOnly() && color->stateObserved && !color->enabled);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(color->indeterminate && color->value.isEmpty());
    QVERIFY(!commands->setValue(color->id, "#008000"));
    QVERIFY(!session->dirty() && !commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);
    QVERIFY(readOnlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readOnlyFile.readAll(), before);
    verify("baseline", readonly);
  }
  void saveThenFormatAgain() {
    open();
    session->command(".uno:SelectAll"); barrier();
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})"); barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":12}})"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("12"));
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(), 10000);
    const auto secondPath = harness.workPath() + "/saved again 中文.odt";
    session->save(QUrl::fromLocalFile(secondPath));
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 2, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":14}})"); barrier();
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(), 10000);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 3, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(secondPath));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:FontHeight"), QString("14"));
  }
  void textCaseWorkflow() {
    open("text case validation.odt");
    auto *upper = commands->get("writer.changeCaseUpper");
    auto *lower = commands->get("writer.changeCaseLower");
    QVERIFY(upper && lower && upper->uno == ".uno:ChangeCaseToUpper" &&
            lower->uno == ".uno:ChangeCaseToLower");
    QVERIFY(!upper->checkable && !lower->checkable &&
            !upper->requiresValue && !lower->requiresValue);
    QTRY_VERIFY(session->textCaseAvailable() && upper->enabled && lower->enabled);
    QVERIFY(!upper->stateObserved && !lower->stateObserved);

    // Raw UNO dispatch cannot bypass the typed epoch/context contract.
    session->command(upper->uno);
    QVERIFY(session->error().contains("typed text-case API"));
    QVERIFY(!session->dirty());

    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    const auto select = [&](const QString &text) {
      const auto count = found.size();
      QVERIFY(session->findLiteral(text, false, true, session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->textSelectionValid());
      QCOMPARE(session->hyperlinkSelectionText(), text);
      QTRY_VERIFY(session->textCaseAvailable());
    };
    select("MiXeD 中文 LinkText");
    const auto original = session->surroundingText();
    QCOMPARE(original, QString("MiXeD 中文 LinkText SUF"));
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->changeTextCase(upper->uno, epoch - 1, generation));
    QVERIFY(!session->changeTextCase(upper->uno, epoch, generation - 1));

    QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
    QVERIFY(commands->trigger(upper->id));
    QVERIFY(session->textCasePending());
    QVERIFY(!session->changeTextCase(upper->uno, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(finished.last()[3].toBool());
    QVERIFY2(finished.last()[4].toString().isEmpty(),
             qPrintable(finished.last()[4].toString()));
    barrier();
    const QString upperParagraph = "MIXED 中文 LINKTEXT SUF";
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto saveAndVerify = [&](const QString &expected) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                    owned, expected});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    saveAndVerify(upperParagraph);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    QVERIFY(!session->dirty());

    select("MIXED 中文 LINKTEXT");
    QVERIFY(commands->trigger(lower->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(finished.last()[3].toBool());
    barrier();
    const QString lowerParagraph = "mixed 中文 linktext SUF";
    QTRY_COMPARE(session->surroundingText(), lowerParagraph);
    saveAndVerify(lowerParagraph);

    // A collapsed caret transforms the current word through the same API.
    select("mixed 中文 linktext");
    QVERIFY(commands->trigger(upper->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), upperParagraph);
    saveAndVerify(upperParagraph);
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000); // Ctrl+Home: first paragraph, first word.
    key(1027);          // Right: collapsed caret inside the current word.
    QTRY_VERIFY_WITH_TIMEOUT(session->textCaseAvailable() &&
                                 session->cursorPosition() ==
                                     session->anchorPosition() &&
                                 session->hyperlinkSelectionText().isEmpty(),
                             10000);
    QVERIFY(commands->trigger(lower->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    barrier();
    const QString collapsedParagraph = "mixed 中文 LINKTEXT SUF";
    QTRY_COMPARE(session->surroundingText(), collapsedParagraph);
    saveAndVerify(collapsedParagraph);

    // Core deliberately reports a successful, modified no-op on an already
    // lowercase current word. Preserve that native dirty signal.
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY_WITH_TIMEOUT(session->textCaseAvailable() &&
                                 session->cursorPosition() ==
                                     session->anchorPosition() &&
                                 session->hyperlinkSelectionText().isEmpty(),
                             10000);
    QTRY_VERIFY(!commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger(lower->id));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 5, 10000);
    barrier();
    QCOMPARE(session->surroundingText(), collapsedParagraph);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled);
    saveAndVerify(collapsedParagraph);

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly text case.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->textCaseAvailable() && !upper->enabled && !lower->enabled);
    QVERIFY(!session->changeTextCase(lower->uno, session->documentEpoch(),
                                    session->textContextGeneration()));
    session->command(lower->uno);
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void textCaseExtendedModesWorkflow() {
    open("text case validation.odt");
    auto *cycle = commands->get("writer.changeCaseCycle");
    auto *sentence = commands->get("writer.changeCaseSentence");
    auto *title = commands->get("writer.changeCaseTitle");
    auto *toggle = commands->get("writer.changeCaseToggle");
    QVERIFY(cycle && sentence && title && toggle);
    QCOMPARE(cycle->uno, QString(".uno:ChangeCaseRotateCase"));
    QCOMPARE(cycle->shortcut, QString("Shift+F3"));
    QCOMPARE(sentence->uno, QString(".uno:ChangeCaseToSentenceCase"));
    QCOMPARE(sentence->shortcut, QString());
    QCOMPARE(title->uno, QString(".uno:ChangeCaseToTitleCase"));
    QCOMPARE(title->shortcut, QString());
    QCOMPARE(toggle->uno, QString(".uno:ChangeCaseToToggleCase"));
    QCOMPARE(toggle->shortcut, QString());
    for (auto *cmd : {cycle, sentence, title, toggle}) {
      QVERIFY(!cmd->checkable && !cmd->requiresValue && !cmd->stateObserved);
      QTRY_VERIFY(session->textCaseAvailable() && cmd->enabled);
      session->command(cmd->uno);
      QVERIFY(session->error().contains("typed text-case API"));
      QVERIFY(!session->dirty());
    }

    const auto select = [&](const QString &text) {
      QSignalSpy found(session, &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(text, false, true, session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->textSelectionValid());
      QCOMPARE(session->hyperlinkSelectionText(), text);
      QTRY_VERIFY(session->textCaseAvailable());
    };
    const auto saveAndVerify = [&](const QString &expectedFirst,
                                   const QString &expectedSecond =
                                       QStringLiteral("Second PaRaGraph.")) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_text_case.py"),
                    owned, expectedFirst, expectedSecond});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };

    const QString originalFirst = QStringLiteral("MiXeD 中文 LinkText SUF");
    struct SelectionCase {
      const char *id;
      QString expectedFirst;
    };
    const QList<SelectionCase> selectionCases = {
        {"writer.changeCaseSentence", QStringLiteral("Mixed 中文 linktext SUF")},
        {"writer.changeCaseTitle", QStringLiteral("Mixed 中文 Linktext SUF")},
        {"writer.changeCaseToggle", QStringLiteral("mIxEd 中文 lINKtEXT SUF")},
    };
    for (const auto &item : selectionCases) {
      open("text case validation.odt");
      QTRY_VERIFY(session->textCaseAvailable());
      select("MiXeD 中文 LinkText");
      QCOMPARE(session->surroundingText(), originalFirst);
      QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger(item.id));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(finished.last()[3].toBool());
      QVERIFY2(finished.last()[4].toString().isEmpty(),
               qPrintable(finished.last()[4].toString()));
      barrier();
      QTRY_COMPARE(session->surroundingText(), item.expectedFirst);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), originalFirst);
      QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), item.expectedFirst);
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      saveAndVerify(item.expectedFirst);
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      QTRY_COMPARE(session->surroundingText(), item.expectedFirst);
      QVERIFY(!session->dirty());
    }

    // Cycle Case multi-step selection rotation and step-by-step Undo unwind.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    select("MiXeD 中文 LinkText");
    const QStringList expectedCycle = {
        QStringLiteral("Mixed 中文 Linktext SUF"),
        QStringLiteral("Mixed 中文 linktext SUF"),
        QStringLiteral("MIXED 中文 LINKTEXT SUF"),
        QStringLiteral("mixed 中文 linktext SUF"),
        QStringLiteral("Mixed 中文 Linktext SUF"),
    };
    {
      QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
      for (int step = 0; step < expectedCycle.size(); ++step) {
        QVERIFY(commands->trigger("writer.changeCaseCycle"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), step + 1, 10000);
        QVERIFY2(finished.last()[3].toBool(),
                 qPrintable(finished.last()[4].toString()));
        barrier();
        QTRY_COMPARE(session->surroundingText(), expectedCycle[step]);
        QTRY_VERIFY(commands->get("edit.undo")->enabled);
      }
      for (int step = expectedCycle.size() - 1; step >= 0; --step) {
        QVERIFY(commands->trigger("edit.undo"));
        barrier();
        const QString expectedUndo =
            step == 0 ? originalFirst : expectedCycle[step - 1];
        QTRY_COMPARE(session->surroundingText(), expectedUndo);
      }
      QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(commands->trigger("writer.changeCaseCycle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), expectedCycle.size() + 1, 10000);
      barrier();
      // SwTextShell::m_aRotateCase advances sequentially from Sentence (step 1).
      QTRY_COMPARE(session->surroundingText(), expectedCycle[1]);
      saveAndVerify(expectedCycle[1]);
    }

    // Collapsed caret inside first word: Sentence case expands to sentence.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    key(1028 | 0x2000); // Ctrl+Home
    key(1027);          // Right inside MiXeD
    QTRY_VERIFY_WITH_TIMEOUT(session->textCaseAvailable() &&
                                 session->cursorPosition() ==
                                     session->anchorPosition() &&
                                 session->hyperlinkSelectionText().isEmpty(),
                             10000);
    {
      QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseSentence"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(finished.last()[3].toBool());
      barrier();
      const QString sentenceParagraph = QStringLiteral("Mixed 中文 linktext suf");
      QTRY_COMPARE(session->surroundingText(), sentenceParagraph);
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), originalFirst);
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), sentenceParagraph);
      saveAndVerify(sentenceParagraph);
    }

    // Collapsed caret inside first word: Cycle Case selects word and skips Sentence case.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY(session->textCaseAvailable());
    {
      QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
      const QStringList wordCycle = {
          QStringLiteral("Mixed 中文 LinkText SUF"),
          QStringLiteral("MIXED 中文 LinkText SUF"),
          QStringLiteral("mixed 中文 LinkText SUF"),
          QStringLiteral("Mixed 中文 LinkText SUF"),
      };
      for (int step = 0; step < wordCycle.size(); ++step) {
        QVERIFY(commands->trigger("writer.changeCaseCycle"));
        QTRY_COMPARE_WITH_TIMEOUT(finished.size(), step + 1, 10000);
        QVERIFY2(finished.last()[3].toBool(),
                 qPrintable(finished.last()[4].toString()));
        barrier();
        QTRY_COMPARE(session->surroundingText(), wordCycle[step]);
        QVERIFY(session->textSelectionValid());
        QCOMPARE(session->cursorPosition(), 5);
        QCOMPARE(session->anchorPosition(), 0);
      }
      saveAndVerify(wordCycle.last());
    }

    // No-op Capitalize Every Word on already title-cased word ("Mixed") keeps Undo empty.
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY(session->textCaseAvailable());
    QTRY_VERIFY(!commands->get("edit.undo")->enabled);
    {
      QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseTitle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(finished.last()[3].toBool());
      barrier();
      QCOMPARE(session->surroundingText(), QStringLiteral("Mixed 中文 LinkText SUF"));
      QTRY_VERIFY(!commands->get("edit.undo")->enabled);
      QVERIFY(!session->dirtyStateUnknown());
    }

    // Collapsed caret strictly outside a word (inside trailing spaces) causes Core
    // ChangeCaseRotateCase to return success:false without blocking or dirtying.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    key(1029 | 0x2000); // Ctrl+End
    session->paste(QStringLiteral("   "));
    barrier();
    {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
    }
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    key(1026); // Left: strictly inside trailing spaces
    QTRY_VERIFY(session->textCaseAvailable() && !session->dirty());
    {
      QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseCycle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(!finished.last()[3].toBool());
      QCOMPARE(finished.last()[4].toString(),
               QStringLiteral("LibreOffice rejected text-case conversion"));
      barrier();
      QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!commands->get("edit.undo")->enabled);
      QVERIFY(session->textCaseAvailable());
      // Moving back into "MiXeD" still succeeds without quarantine.
      key(1028 | 0x2000);
      key(1027);
      QTRY_VERIFY(session->textCaseAvailable());
      QVERIFY(commands->trigger("writer.changeCaseCycle"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[4].toString()));
    }

    // Multi-paragraph edit.selectAll converts both paragraphs and preserves ODF formatting.
    open("text case validation.odt");
    QTRY_VERIFY(session->textCaseAvailable());
    QVERIFY(commands->trigger("edit.selectAll"));
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());
    {
      QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
      QVERIFY(commands->trigger("writer.changeCaseUpper"));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[4].toString()));
      barrier();
      QTRY_COMPARE(session->surroundingText(), QStringLiteral("SECOND PARAGRAPH."));
      QTRY_VERIFY(commands->get("edit.undo")->enabled);
      QVERIFY(commands->trigger("edit.undo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), QStringLiteral("Second PaRaGraph."));
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get("edit.redo")->enabled);
      QVERIFY(commands->trigger("edit.redo"));
      barrier();
      QTRY_COMPARE(session->surroundingText(), QStringLiteral("SECOND PARAGRAPH."));
      saveAndVerify(QStringLiteral("MIXED 中文 LINKTEXT SUF"),
                    QStringLiteral("SECOND PARAGRAPH."));
    }

    // LoadReadonly keeps all four new actions disabled and file bytes unchanged.
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly text case.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->textCaseAvailable());
    for (auto *cmd : {commands->get("writer.changeCaseCycle"),
                      commands->get("writer.changeCaseSentence"),
                      commands->get("writer.changeCaseTitle"),
                      commands->get("writer.changeCaseToggle")}) {
      QVERIFY(cmd && !cmd->enabled);
      QVERIFY(!session->changeTextCase(cmd->uno, session->documentEpoch(),
                                       session->textContextGeneration()));
      session->command(cmd->uno);
      QVERIFY(session->error().contains("typed text-case API"));
      QVERIFY(!session->dirty());
    }
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void specialCharacterWorkflow() {
    open("text case validation.odt");
    auto *action = commands->get("writer.insertSpecialCharacter");
    QVERIFY(action && action->uno == ".uno:InsertSymbol" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->specialCharacterAvailable() && action->enabled);
    QVERIFY(!action->stateObserved && !action->checked && action->value.isEmpty());

    // Neither the mutation command nor the native-dialog controller may
    // bypass the typed epoch/selection contract.
    for (const auto &uno : {QString(".uno:InsertSymbol"),
                            QString(".uno:CharmapControl")}) {
      session->command(uno);
      QVERIFY(session->error().contains("typed special-character API"));
      QVERIFY(!session->dirty());
    }
    const auto epoch = session->documentEpoch();
    const auto initialGeneration = session->textContextGeneration();
    QVERIFY(!session->insertSpecialCharacter("", "", epoch,
                                             initialGeneration));
    QVERIFY(!session->insertSpecialCharacter("\n", "", epoch,
                                             initialGeneration));
    QVERIFY(!session->insertSpecialCharacter("\u03a9", "Missing Font 123", epoch,
                                             initialGeneration));
    QVERIFY(!session->dirty());

    QSignalSpy found(session, &lm::DocumentSession::findFinished);
    const auto select = [&](const QString &text) {
      const auto count = found.size();
      QVERIFY(session->findLiteral(text, false, true, session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), count + 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(found.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->textSelectionValid() &&
                  session->specialCharacterAvailable());
      QCOMPARE(session->hyperlinkSelectionText(), text);
    };
    select("MiXeD");
    const auto original = session->surroundingText();
    QCOMPARE(original, QString("MiXeD 中文 LinkText SUF"));
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->insertSpecialCharacter("中Ω", "", epoch - 1,
                                             generation));
    QVERIFY(!session->insertSpecialCharacter("中Ω", "", epoch,
                                             generation - 1));
    QVERIFY(!session->dirty());

    QSignalSpy finished(session,
                        &lm::DocumentSession::specialCharacterFinished);
    QVERIFY(session->insertSpecialCharacter("中Ω", "", epoch, generation));
    QVERIFY(session->specialCharacterPending() && !action->enabled);
    QVERIFY(!session->insertSpecialCharacter("✓", "", epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    barrier();
    const QString replaced = "中Ω 中文 LinkText SUF";
    QTRY_COMPARE(session->surroundingText(), replaced);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), replaced);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);

    // A collapsed caret and an optional available font exercise the exact
    // Symbols:string / FontName:string contract. Writer scopes the font to
    // the inserted run and keeps surrounding direct formatting intact.
    key(1028 | 0x2000); // Ctrl+Home
    key(1027);          // after M
    key(1027);          // after Mi
    QTRY_VERIFY(session->specialCharacterAvailable() &&
                session->cursorPosition() == 2 &&
                session->anchorPosition() == 2);
    QVERIFY(session->fontFamilies().contains("Liberation Mono"));
    const auto collapsedGeneration = session->textContextGeneration();
    QVERIFY(session->insertSpecialCharacter("Ω✓", "Liberation Mono",
                                             epoch, collapsedGeneration));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY2(finished.last()[4].toBool(),
             qPrintable(finished.last()[5].toString()));
    barrier();
    const QString inserted = "MiΩ✓XeD 中文 LinkText SUF";
    QTRY_COMPARE(session->surroundingText(), inserted);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), original);
    QTRY_VERIFY(!session->dirty());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(session->surroundingText(), inserted);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                     "/verify_special_character.py"),
                  owned, inserted, QString("Ω✓"),
                  QString("Liberation Mono")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(session->surroundingText(), inserted);
    QVERIFY(!session->dirty());

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly text case.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->specialCharacterAvailable() && !action->enabled);
    QVERIFY(!session->insertSpecialCharacter(
        "Ω", "", session->documentEpoch(),
        session->textContextGeneration()));
    session->command(".uno:InsertSymbol");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void characterFormatDialogWorkflow() {
#ifdef LM_STOCK_LOK26
    {
      open("mixed script formatting.odt");
      auto *action = commands->get("writer.characterDialog");
      QVERIFY(action && action->uno == ".uno:FontDialog" &&
              !action->checkable && !action->requiresValue);
      key(1028 | 0x2000); // Ctrl+Home.
      key(1027);          // Enter the first paragraph with a collapsed caret.
      QTRY_VERIFY(session->characterFormatAvailable() && action->enabled);

      QSignalSpy prepared(session,
                          &lm::DocumentSession::characterFormatPrepared);
      QSignalSpy updated(session,
                         &lm::DocumentSession::characterFormatUpdated);
      QVariantMap preparedData;
      quint64 preparationTicket = 0;
      const auto prepare = [&]() {
        const auto count = prepared.size();
        QTRY_VERIFY_WITH_TIMEOUT(session->characterFormatAvailable(), 10000);
        QVERIFY(session->requestCharacterFormat(
            session->documentEpoch(), session->textContextGeneration()));
        QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 20000);
        QVERIFY2(prepared.last()[4].toBool(),
                 qPrintable(prepared.last()[5].toString()));
        preparedData = prepared.last()[3].toMap();
        preparationTicket = prepared.last()[2].toULongLong();
        QVERIFY(preparationTicket &&
                lm::characterFormatBasicDataValid(preparedData));
      };
      prepare();
      const auto initial = preparedData;
      const auto names = initial.value("fontNames").toStringList();
      const auto styles = initial.value("fontStyles").toStringList();
      const auto sizes = initial.value("fontSizes").toStringList();
      const auto targetNameValue = initial.value("fontName").toString() ==
                                           QStringLiteral("Liberation Mono")
          ? QStringLiteral("Liberation Serif")
          : QStringLiteral("Liberation Mono");
      const auto targetStyleValue = initial.value("fontStyle").toString() ==
                                            QStringLiteral("bold")
          ? QStringLiteral("regular") : QStringLiteral("bold");
      const auto targetSizeValue = initial.value("fontSize").toString() ==
                                           QStringLiteral("14 pt")
          ? QStringLiteral("12 pt") : QStringLiteral("14 pt");
      const int targetName = names.indexOf(targetNameValue);
      const int targetStyle = styles.indexOf(targetStyleValue);
      const int targetSize = sizes.indexOf(targetSizeValue);
      QVERIFY(targetName >= 0 && targetStyle >= 0 && targetSize >= 0);

      QVERIFY(!session->updateCharacterFormat(
          targetName, targetStyle, targetSize, session->documentEpoch(),
          session->textContextGeneration(), preparationTicket + 1));
      QVERIFY(!session->dirty());
      const auto preparedGeneration = session->textContextGeneration();
      key(1027); // Invalidate the prepared text-context generation.
      QTRY_VERIFY(session->textContextGeneration() != preparedGeneration);
      QVERIFY(!session->updateCharacterFormat(
          targetName, targetStyle, targetSize, session->documentEpoch(),
          preparedGeneration, preparationTicket));
      QVERIFY(!session->dirty());
      prepare();

      const auto updateCount = updated.size();
      QVERIFY(session->updateCharacterFormat(
          targetName, targetStyle, targetSize, session->documentEpoch(),
          session->textContextGeneration(), preparationTicket));
      QVERIFY(session->characterFormatPending() && session->dirty() &&
              !session->characterFormatAvailable());
      QSignalSpy blockedSave(session, &lm::DocumentSession::saved);
      session->save();
      QCOMPARE(blockedSave.size(), 1);
      QVERIFY(!blockedSave.last()[0].toBool());
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 30000);
      QVERIFY2(updated.last()[4].toBool(),
               qPrintable(updated.last()[5].toString()));
      const auto applied = updated.last()[3].toMap();
      QVERIFY(lm::characterFormatBasicDataValid(applied));
      QCOMPARE(applied.value("fontName").toString(), targetNameValue);
      QCOMPARE(applied.value("fontStyle").toString(), targetStyleValue);
      QCOMPARE(applied.value("fontSize").toString(), targetSizeValue);
      QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
              !session->recoveryRequired());

      session->command(".uno:Undo");
      barrier();
      prepare();
      for (const auto *key : {"fontName", "fontStyle", "fontSize"})
        QCOMPARE(preparedData.value(QLatin1StringView(key)),
                 initial.value(QLatin1StringView(key)));
      session->command(".uno:Redo");
      barrier();
      prepare();
      QCOMPARE(preparedData.value("fontName").toString(), targetNameValue);
      QCOMPARE(preparedData.value("fontStyle").toString(), targetStyleValue);
      QCOMPARE(preparedData.value("fontSize").toString(), targetSizeValue);

      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 20000);
      QCOMPARE(saved.last().size(), 1);
      QVERIFY(saved.last()[0].toBool());
      QVERIFY(!session->dirty());
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      prepare();
      QCOMPARE(preparedData.value("fontName").toString(), targetNameValue);
      QCOMPARE(preparedData.value("fontStyle").toString(), targetStyleValue);
      QCOMPARE(preparedData.value("fontSize").toString(), targetSizeValue);
      QVERIFY(!session->dirty());
    }
    return;
#endif
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.characterDialog");
    QVERIFY(action && action->uno == ".uno:FontDialog" &&
            !action->checkable && !action->requiresValue);
    key(1028 | 0x2000); // Ctrl+Home.
    key(1027);          // Enter the first paragraph with a collapsed caret.
    QTRY_VERIFY(session->characterFormatAvailable() && action->enabled);
    QSignalSpy requested(commands,
                         &lm::CommandRegistry::characterDialogRequested);
    QVERIFY(commands->trigger("writer.characterDialog"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(session,
                        &lm::DocumentSession::characterFormatPrepared);
    QSignalSpy updated(session,
                       &lm::DocumentSession::characterFormatUpdated);
    QVariantMap preparedData;
    quint64 preparationTicket = 0;
    const auto prepare = [&]() {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->characterFormatAvailable(), 10000);
      QVERIFY(session->requestCharacterFormat(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 20000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      preparedData = prepared.last()[3].toMap();
      preparationTicket = prepared.last()[2].toULongLong();
      QVERIFY(preparationTicket &&
              lm::characterFormatDataValid(preparedData));
    };
    prepare();
    const auto initial = preparedData;
    const auto names = initial.value("fontNames").toStringList();
    const auto styles = initial.value("fontStyles").toStringList();
    const auto sizes = initial.value("fontSizes").toStringList();
    const auto strikeouts = initial.value("strikeouts").toStringList();
    const auto startBrackets = initial.value("startBrackets").toStringList();
    const auto endBrackets = initial.value("endBrackets").toStringList();
    const int targetName = names.indexOf("Liberation Mono");
    const int targetStyle = styles.indexOf("Bold");
    const int targetSize = sizes.indexOf("14 pt");
    const int targetStrikeout = strikeouts.indexOf("Single");
    const int targetStartBracket = startBrackets.indexOf("(");
    const int targetEndBracket = endBrackets.indexOf(")");
    QVERIFY2(targetName >= 0 && targetStyle >= 0 && targetSize >= 0 &&
                 targetStrikeout >= 0 && targetStartBracket >= 0 &&
                 targetEndBracket >= 0,
             "The pinned runtime omitted validated Character entries");

    QVERIFY(!session->updateCharacterFormat(
        targetName, targetStyle, targetSize, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket + 1));
    QVERIFY(!session->dirty());
    key(1027); // Invalidate the prepared native text generation.
    QVERIFY(!session->updateCharacterFormat(
        targetName, targetStyle, targetSize, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(!session->dirty());
    prepare();

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto ticket = preparationTicket;
    const auto updateCount = updated.size();
    QVERIFY(session->updateCharacterFormatWithAsianLayout(
        targetName, targetStyle, targetSize,
        initial.value("caseEffectIndex").toInt(),
        initial.value("reliefIndex").toInt(),
        initial.value("overlineIndex").toInt(), targetStrikeout,
        initial.value("underlineIndex").toInt(), true,
        initial.value("shadow").toBool(), initial.value("hidden").toBool(),
        initial.value("individualWords").toBool(), 1, 1, true, true, true,
        targetStartBracket, targetEndBracket, epoch, generation, ticket));
    QVERIFY(session->characterFormatPending() && session->dirty() &&
            !session->characterFormatAvailable());
    QSignalSpy blockedSave(session, &lm::DocumentSession::saved);
    session->save();
    QCOMPARE(blockedSave.size(), 1);
    QVERIFY(!blockedSave.last()[0].toBool());
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 30000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[2].toULongLong(), ticket);
    const auto applied = updated.last()[3].toMap();
    QCOMPARE(applied.value("fontName").toString(),
             QStringLiteral("Liberation Mono"));
    QCOMPARE(applied.value("fontStyle").toString(), QStringLiteral("Bold"));
    QCOMPARE(applied.value("fontSize").toString(), QStringLiteral("14 pt"));
    QCOMPARE(applied.value("strikeout").toString(), QStringLiteral("Single"));
    QVERIFY(applied.value("outline").toBool());
    QCOMPARE(applied.value("positionModeIndex").toInt(), 1);
    QCOMPARE(applied.value("rotationIndex").toInt(), 1);
    QVERIFY(applied.value("pairKerning").toBool());
    QVERIFY(applied.value("noHyphenation").toBool());
    QVERIFY(applied.value("twoLines").toBool());
    QCOMPARE(applied.value("startBracketIndex").toInt(), targetStartBracket);
    QCOMPARE(applied.value("endBracketIndex").toInt(), targetEndBracket);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QVERIFY(lm::characterFormatValuesEqual(preparedData, initial));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(preparedData.value("fontName").toString(),
             QStringLiteral("Liberation Mono"));
    QCOMPARE(preparedData.value("fontStyle").toString(),
             QStringLiteral("Bold"));
    QCOMPARE(preparedData.value("fontSize").toString(),
             QStringLiteral("14 pt"));
    QCOMPARE(preparedData.value("strikeout").toString(),
             QStringLiteral("Single"));
    QVERIFY(preparedData.value("outline").toBool());
    QCOMPARE(preparedData.value("positionModeIndex").toInt(), 1);
    QCOMPARE(preparedData.value("rotationIndex").toInt(), 1);
    QVERIFY(preparedData.value("pairKerning").toBool());
    QVERIFY(preparedData.value("noHyphenation").toBool());
    QVERIFY(preparedData.value("twoLines").toBool());
    QCOMPARE(preparedData.value("startBracketIndex").toInt(),
             targetStartBracket);
    QCOMPARE(preparedData.value("endBracketIndex").toInt(),
             targetEndBracket);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_character_format.py"),
                  owned});
    QVERIFY2(oracle.waitForFinished(10000),
             qPrintable(oracle.errorString()));
    QVERIFY2(oracle.exitCode() == 0,
             qPrintable(QString::fromUtf8(oracle.readAllStandardError())));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QCOMPARE(preparedData.value("fontName").toString(),
             QStringLiteral("Liberation Mono"));
    QCOMPARE(preparedData.value("fontStyle").toString(),
             QStringLiteral("Bold"));
    QCOMPARE(preparedData.value("fontSize").toString(),
             QStringLiteral("14 pt"));
    QCOMPARE(preparedData.value("strikeout").toString(),
             QStringLiteral("Single"));
    QVERIFY(preparedData.value("outline").toBool());
    QCOMPARE(preparedData.value("positionModeIndex").toInt(), 1);
    QCOMPARE(preparedData.value("rotationIndex").toInt(), 1);
    QVERIFY(preparedData.value("pairKerning").toBool());
    QVERIFY(preparedData.value("noHyphenation").toBool());
    QVERIFY(preparedData.value("twoLines").toBool());
    QCOMPARE(preparedData.value("startBracketIndex").toInt(),
             targetStartBracket);
    QCOMPARE(preparedData.value("endBracketIndex").toInt(),
             targetEndBracket);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    const auto readonly = harness.workPath() + "/character format readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->characterFormatAvailable() && !action->enabled);
    QVERIFY(!session->requestCharacterFormat(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());

  }
  void characterFormatPreservesUnlistedSize() {
    open("mixed script formatting.odt");
    key(1028 | 0x2000); // Ctrl+Home.
    key(1027);
    key(1027 | 0x1000 | 0x2000); // Ctrl+Shift+Right selects the current word.
    QTRY_VERIFY(session->textSelectionValid());
    QTRY_VERIFY(commands->get("writer.fontSize")->enabled);
    QVERIFY(commands->setValue("writer.fontSize", "18.5"));
    barrier();
    QTRY_COMPARE(commands->get("writer.fontSize")->value, QString("18.5"));

    QSignalSpy prepared(session, &lm::DocumentSession::characterFormatPrepared);
    QSignalSpy updated(session, &lm::DocumentSession::characterFormatUpdated);
    const auto prepare = [&] {
      const auto count = prepared.size();
      QTRY_VERIFY(session->characterFormatAvailable());
      QVERIFY(session->requestCharacterFormat(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 20000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      const auto values = prepared.last()[3].toMap();
      QCOMPARE(values.value("fontSize").toString(), QString("18.5 pt"));
      QCOMPARE(values.value("fontSizeIndex").toInt(), -1);
      QVERIFY(!values.value("fontSizes").toStringList().contains("18.5 pt"));
    };
    prepare();
    const auto initial = prepared.last()[3].toMap();
    const auto styles = initial.value("fontStyles").toStringList();
#ifdef LM_STOCK_LOK26
    const auto bold = styles.indexOf("bold");
    const auto boldIdentity = QStringLiteral("bold");
#else
    const auto bold = styles.indexOf("Bold");
    const auto boldIdentity = QStringLiteral("Bold");
#endif
    QVERIFY(bold >= 0 && bold != initial.value("fontStyleIndex").toInt());
    QVERIFY(session->updateCharacterFormat(
        initial.value("fontNameIndex").toInt(), bold, -1,
        session->documentEpoch(), session->textContextGeneration(),
        prepared.last()[2].toULongLong()));
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), 1, 30000);
    QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("fontSize").toString(),
             QString("18.5 pt"));
    QTRY_VERIFY(commands->get("writer.bold")->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(prepared.last()[3].toMap().value("fontStyle"),
             initial.value("fontStyle"));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(prepared.last()[3].toMap().value("fontStyle").toString(),
             boldIdentity);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    key(1028 | 0x2000);
    key(1027);
    key(1027 | 0x1000 | 0x2000);
    QTRY_VERIFY(session->textSelectionValid() && !session->dirty());
    prepare();
    QCOMPARE(prepared.last()[3].toMap().value("fontStyle").toString(),
             boldIdentity);
  }
  void shadowAndOutlineStateAndArgumentGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/shadow-outline-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    auto *shadow = commands.get("writer.shadow");
    auto *outline = commands.get("writer.outlineFont");
    QVERIFY(shadow && outline);
    QVERIFY(shadow->checkable && !shadow->requiresValue);
    QVERIFY(outline->checkable && !outline->requiresValue);
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked);

    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 42;
    lm::test::SessionTestAccess::contextValid(owned) = true;
    emit owned.changed();
    emit owned.textContextChanged();
    // Never optimistically enable before native LOK_CALLBACK_STATE_CHANGED.
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !commands.trigger(shadow->id));
    QVERIFY(!outline->stateObserved && !outline->enabled && !commands.trigger(outline->id));

    QSignalSpy states(&owned, &lm::DocumentSession::commandState);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=true");
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:OutlineFont=false");
    QCOMPARE(states.size(), 2);
    QVERIFY(shadow->stateObserved && shadow->enabled && shadow->checked);
    QVERIFY(outline->stateObserved && outline->enabled && !outline->checked);

    // Invalid / malformed / disabled / unparsed JSON payloads fail closed.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=invalid");
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:OutlineFont=disabled");
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=");
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, QByteArrayLiteral("{"));
    lm::test::SessionTestAccess::handleCallback(owned,
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:Shadowed","disabled":false,"state":"true"})");
    QCOMPARE(states.size(), 5);
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked);

    // Restore valid state then check non-empty args rejection and readonly guard.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=true");
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:OutlineFont=true");
    QVERIFY(shadow->enabled && shadow->checked);
    QVERIFY(outline->enabled && outline->checked);

    owned.command(".uno:Shadowed", R"({"Shadowed":{"type":"boolean","value":false}})");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());
    lm::test::SessionTestAccess::error(owned).clear();
    owned.command(".uno:OutlineFont", R"({"OutlineFont":{"type":"boolean","value":false}})");
    QVERIFY(!owned.error().isEmpty() && !owned.dirty());

    lm::test::SessionTestAccess::readOnly(owned) = true;
    emit owned.changed();
    QVERIFY(!shadow->enabled && !commands.trigger(shadow->id));
    QVERIFY(!outline->enabled && !commands.trigger(outline->id));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, ".uno:Shadowed=true");
    QVERIFY(!shadow->enabled && !commands.trigger(shadow->id));
    QVERIFY(!owned.dirty());

    lm::test::SessionTestAccess::readOnly(owned) = false;
    owned.close(true);
    QVERIFY(!shadow->stateObserved && !shadow->enabled && !shadow->checked && shadow->value.isEmpty());
    QVERIFY(!outline->stateObserved && !outline->enabled && !outline->checked && outline->value.isEmpty());
  }
  void formattingCrashAndRestart() {
#ifdef Q_OS_UNIX
    open();
    auto *size = commands->get("writer.fontSize");
    auto *family = commands->get("writer.fontName");
    auto *color = commands->get("writer.fontColor");
    QTRY_VERIFY(size->enabled && family->enabled && color->enabled &&
                color->stateObserved);
    QTRY_VERIFY(commands->get("writer.clearDirectFormatting")->enabled && commands->get("writer.clearDirectFormatting")->stateObserved);
    QTRY_VERIFY(commands->get("writer.paragraphSpacingIncrease")->stateObserved &&
                commands->get("writer.paragraphSpacingIncrease")->enabled &&
                commands->get("writer.paragraphSpacingDecrease")->stateObserved);
    QTRY_VERIFY(commands->get("writer.indentIncrease")->stateObserved && commands->get("writer.indentDecrease")->stateObserved);
    QTRY_VERIFY(commands->get("writer.increaseFontSize")->enabled &&
                commands->get("writer.decreaseFontSize")->enabled);
    for (const auto &id : {"writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.alignJustify"})
      QTRY_VERIFY(commands->get(id)->stateObserved && commands->get(id)->enabled);
    QTRY_VERIFY(commands->get("writer.strikeout")->enabled && commands->get("writer.strikeout")->stateObserved);
    for(const auto &id:{"writer.superscript","writer.subscript","writer.shadow","writer.outlineFont"}) QTRY_VERIFY(commands->get(id)->enabled && commands->get(id)->stateObserved);
    const auto pid = session->engineProcessId();
    QSignalSpy fontStepFinished(
        session, &lm::DocumentSession::fontSizeStepFinished);
    QVERIFY(pid > 0 && ::kill(pid_t(pid), SIGSTOP) == 0);
    QVERIFY(commands->trigger("writer.increaseFontSize"));
    QVERIFY(session->fontSizeStepPending() && session->dirty());
    QVERIFY(::kill(pid_t(pid), SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && !session->error().isEmpty(), 10000);
    QTRY_COMPARE(fontStepFinished.size(), 1);
    QVERIFY(!fontStepFinished.last()[4].toBool() &&
            !fontStepFinished.last()[5].toString().isEmpty());
    QVERIFY(session->fontFamilies().isEmpty());
    QVERIFY(session->paragraphStyles().isEmpty());
    QVERIFY(session->dirty() && session->recoveryRequired());
    QVERIFY(!size->enabled && !family->enabled && !color->enabled);
    QVERIFY(!commands->get("writer.increaseFontSize")->enabled &&
            !commands->get("writer.decreaseFontSize")->enabled &&
            !session->fontSizeStepPending());
    QVERIFY(!size->stateObserved && !family->stateObserved &&
            !color->stateObserved);
    QVERIFY(!commands->get("writer.clearDirectFormatting")->enabled && !commands->get("writer.clearDirectFormatting")->stateObserved);
    QVERIFY(!commands->get("writer.strikeout")->enabled && !commands->get("writer.strikeout")->stateObserved && !commands->get("writer.strikeout")->checked);
    for(const auto &id:{"writer.superscript","writer.subscript","writer.shadow","writer.outlineFont"}) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved && !commands->get(id)->checked);
    QVERIFY(!commands->get("writer.bullets")->enabled && !commands->get("writer.bullets")->stateObserved);
    QVERIFY(!commands->get("writer.numbering")->enabled && !commands->get("writer.numbering")->stateObserved);
    for (const auto &id : {"writer.lineSpacing1", "writer.lineSpacing15", "writer.lineSpacing2"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    for (const auto &id : {"writer.paragraphSpacingIncrease", "writer.paragraphSpacingDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    for (const auto &id : {"writer.indentIncrease", "writer.indentDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    for (const auto &id : {"writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.alignJustify"})
      QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved && !commands->get(id)->checked);
    QVERIFY(size->value.isEmpty() && family->value.isEmpty() &&
            color->value.isEmpty());
    QVERIFY(!commands->setValue(size->id, "12"));
    QSignalSpy protectedAction(session, &lm::DocumentSession::protectedAction);
    session->open(QUrl::fromLocalFile(owned));
    QCOMPARE(protectedAction.size(), 1);
    QVERIFY(session->recoveryRequired());
    session->open(QUrl::fromLocalFile(owned), true); // Explicit discard: test-owned copy only.
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    // SIGKILL leaves Core's lock file: IsLoadReadonly=false is not sufficient
    // proof of editability. Observe actual EditDoc=false, don't delete the lock.
    QTRY_COMPARE(harness.commandStates().value(".uno:EditDoc"), QString("false"));
    QTRY_VERIFY(session->readOnly());
    QVERIFY(!size->enabled && !family->enabled);
    QVERIFY(!commands->get("writer.bold")->enabled);
    QVERIFY(!commands->setValue(size->id, "12"));
    QVERIFY(!session->dirty());
    const auto recovered = harness.workPath() + "/fresh recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(size->enabled && family->enabled);
    QTRY_VERIFY(commands->get("writer.increaseFontSize")->enabled &&
                commands->get("writer.decreaseFontSize")->enabled);
    QTRY_COMPARE(size->value, QString("12"));
    QTRY_COMPARE(family->value, QString("Liberation Serif"));
    QVERIFY(session->engineProcessId() != pid && !session->dirty());
    // A malformed native value must fail closed, then recover from real Core
    // state after a cursor change. This injected part is deterministic only.
    emit session->commandState(".uno:FontHeight", "not-a-number");
    QVERIFY(!size->stateObserved && !size->enabled && size->value.isEmpty());
    QVERIFY(!commands->setValue(size->id, "12"));
    key(1029 | 0x2000);
    QTRY_COMPARE(size->value, QString("18"));
    QTRY_VERIFY(size->enabled);
    QVERIFY(!session->dirty());
#endif
  }
  void textCaseCrashRecovery() {
    open("text case validation.odt");
    key(1029 | 0x2000);
    QTRY_VERIFY(session->textCaseAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
    QVERIFY(session->changeTextCase(".uno:ChangeCaseToUpper",
                                    session->documentEpoch(),
                                    session->textContextGeneration()));
    QVERIFY(session->textCasePending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toString().isEmpty());
    QVERIFY(!session->textCasePending() && !session->textCaseAvailable());
    const auto recovered = harness.workPath() + "/text case recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());
    QVERIFY(session->engineProcessId() > 0 && session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void specialCharacterCrashRecovery() {
    open("text case validation.odt");
    key(1028 | 0x2000);
    key(1027);
    key(1027);
    QTRY_VERIFY(session->specialCharacterAvailable());
#ifdef Q_OS_UNIX
    QFile source(owned);
    QVERIFY(source.open(QIODevice::ReadOnly));
    const auto sourceBytes = source.readAll();
    source.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::specialCharacterFinished);
    QVERIFY(session->insertSpecialCharacter(
        "Ω", "", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->specialCharacterPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[5].toString().isEmpty());
    QVERIFY(!session->specialCharacterPending() &&
            !session->specialCharacterAvailable());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), sourceBytes);
    unchanged.close();
    const auto recovered = harness.workPath() + "/special character recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->specialCharacterAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void paragraphStyleUpdateCrashRecovery() {
#ifdef Q_OS_UNIX
    open("style update validation.odt");
    auto *update = commands->get("writer.updateParagraphStyle");
    QVERIFY(update);
    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleUpdateFinished);
    QTRY_VERIFY(update->enabled);
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failures = finished.size();
    QVERIFY(commands->trigger(update->id));
    QVERIFY(session->paragraphStyleUpdatePending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failures + 1, 10000);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty() &&
            !session->paragraphStyleUpdatePending());
    const auto fresh = harness.workPath() + "/style-update-fresh.odt";
    QFile::remove(fresh);
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        fresh));
    session->open(QUrl::fromLocalFile(fresh), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(update->enabled && !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
#endif
  }
  void paragraphStyleCreationCrashRecovery() {
#ifdef Q_OS_UNIX
    open("style update validation.odt");
    auto *create = commands->get("writer.createParagraphStyle");
    QVERIFY(create);
    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleCreationFinished);
    QTRY_VERIFY(create->enabled);
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failures = finished.size();
    QVERIFY(session->createParagraphStyle(
        "Recovery style", session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->paragraphStyleCreationPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failures + 1, 10000);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty() &&
            !session->paragraphStyleCreationPending());
    const auto fresh = harness.workPath() + "/style-create-fresh.odt";
    QFile::remove(fresh);
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        fresh));
    session->open(QUrl::fromLocalFile(fresh), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(create->enabled && !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
#endif
  }
  void paragraphStyleDeletionCrashRecovery() {
#ifdef Q_OS_UNIX
    const QString styleName = QStringLiteral("LMBodyB");
    open("style update validation.odt");
    QSignalSpy finished(
        session, &lm::DocumentSession::paragraphStyleDeletionFinished);
    QTRY_VERIFY(session->paragraphStyles().contains(styleName));
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable());
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failures = finished.size();
    QVERIFY(session->deleteParagraphStyle(
        styleName, session->paragraphStyleCatalogueGeneration(),
        session->documentEpoch()));
    QVERIFY(session->paragraphStyleDeletionPending() && session->dirty());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failures + 1, 10000);
    QVERIFY(!finished.last()[3].toBool() &&
            !finished.last()[4].toString().isEmpty() &&
            !session->paragraphStyleDeletionPending());
    const auto fresh = harness.workPath() + "/style-delete-fresh.odt";
    QFile::remove(fresh);
    QVERIFY(QFile::copy(
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
            .dir().filePath("style update validation.odt"),
        fresh));
    session->open(QUrl::fromLocalFile(fresh), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->paragraphStyleDeletionAvailable() &&
                !session->dirty());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid);
#endif
  }
  void formatPaintbrushCrashRecovery() {
#ifdef Q_OS_UNIX
    open();
    QTRY_VERIFY_WITH_TIMEOUT(session->formatPaintbrushKnown() &&
                                 session->formatPaintbrushAvailable(),
                             10000);
    for (int i = 0; i < 3; ++i)
      key(1027);
    const QPoint target(qRound(session->caret().x()),
                        qRound(session->caret().y() +
                               session->caret().height() / 2.0));
    key(1029 | 0x2000); // Native document end, 18 pt Liberation Sans.
    QTRY_VERIFY(session->formatPaintbrushAvailable());
    QSignalSpy applied(
        session, &lm::DocumentSession::formatPaintbrushApplyFinished);
    QVERIFY(commands->trigger("writer.formatPaintbrush"));
    QTRY_VERIFY(session->formatPaintbrushActive());
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto beforeFailure = applied.size();
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, target, 1, 1, 0);
    session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, target, 1, 1, 0);
    QVERIFY(session->dirty() && session->dirtyStateUnknown());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() &&
                                 session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), beforeFailure + 1, 10000);
    QVERIFY(!applied.last()[1].toBool() &&
            !applied.last()[2].toString().isEmpty());
    const auto recovery = harness.workPath() + "/clone formatting recovery.odt";
    QFile::remove(recovery);
    QVERIFY(QFile::copy(owned, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formatPaintbrushAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void characterFormatDialogCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.characterDialog");
    QVERIFY(action);
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY(session->characterFormatAvailable() && action->enabled);
    QSignalSpy prepared(session,
                        &lm::DocumentSession::characterFormatPrepared);
    QSignalSpy updated(session,
                       &lm::DocumentSession::characterFormatUpdated);
    QVERIFY(session->requestCharacterFormat(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto preparedData = prepared.last()[3].toMap();
    const auto crashTicket = prepared.last()[2].toULongLong();
    QVERIFY(crashTicket && lm::characterFormatDataValid(preparedData));
    QFile original(owned);
    QVERIFY(original.open(QIODevice::ReadOnly));
    const auto originalBytes = original.readAll();
    original.close();
    const auto crashNames = preparedData.value("fontNames").toStringList();
    const auto crashStyles = preparedData.value("fontStyles").toStringList();
    const auto crashSizes = preparedData.value("fontSizes").toStringList();
    const bool alreadyMono =
        preparedData.value("fontName").toString() == QStringLiteral("Liberation Mono");
    const int crashName = crashNames.indexOf(
        alreadyMono ? "Liberation Serif" : "Liberation Mono");
#ifdef LM_STOCK_LOK26
    const int crashStyle = crashStyles.indexOf(
        preparedData.value("fontStyle").toString() == QStringLiteral("bold")
            ? "regular" : "bold");
#else
    const int crashStyle = crashStyles.indexOf(alreadyMono ? "Regular" : "Bold");
#endif
    const int crashSize = crashSizes.indexOf(alreadyMono ? "12 pt" : "14 pt");
    QVERIFY(crashName >= 0 && crashStyle >= 0 && crashSize >= 0);
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto crashCount = updated.size();
    QVERIFY(session->updateCharacterFormat(
        crashName, crashStyle, crashSize, session->documentEpoch(),
        session->textContextGeneration(), crashTicket));
    QVERIFY(session->characterFormatPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), crashCount + 1, 10000);
    QVERIFY(!updated.last()[4].toBool());
    QVERIFY(updated.last()[5].toString().contains("disconnected"));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && !session->characterFormatPending());
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    // SIGKILL leaves Core's lock file. The old identity must remain
    // non-editable until that lock is resolved outside the application.
    QTRY_COMPARE(harness.commandStates().value(".uno:EditDoc"),
                 QString("false"));
    QTRY_VERIFY(session->readOnly());
    QVERIFY(!session->characterFormatAvailable() && !action->enabled);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), originalBytes);
    unchanged.close();

    const auto recovered = harness.workPath() +
        "/fresh character format recovery \u4e2d\u6587.odt";
    QFile::remove(recovered);
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->characterFormatAvailable());
    QVERIFY(action->enabled && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void textCaseGuardsAndRecovery() {
    createEmptySession(QStringLiteral("textcase-guards-profile"));
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir().filePath("text case validation.odt");
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->changeTextCase(QString(), epoch, generation));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToNotReal"),
                                     epoch, generation));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToSentenceCase"),
                                     epoch - 1, generation));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToTitleCase"),
                                     epoch, generation - 1));
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToToggleCase"),
                                     epoch, 0));
    QVERIFY(!session->dirty() && !session->textCasePending());

#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] {
      if (pid > 0) ::kill(pid, SIGCONT);
    });
    QSignalSpy finished(session, &lm::DocumentSession::textCaseFinished);
    QVERIFY(session->changeTextCase(QStringLiteral(".uno:ChangeCaseToSentenceCase"),
                                    epoch, generation));
    QVERIFY(session->textCasePending() && session->dirty());
    const auto pendingIntent = lm::test::SessionTestAccess::pendingTextCaseIntent(*session);
    QVERIFY(pendingIntent > 0);
    // Duplicate pending dispatch must fail without clearing the active intent.
    QVERIFY(!session->changeTextCase(QStringLiteral(".uno:ChangeCaseToTitleCase"),
                                     epoch, generation));
    QCOMPARE(lm::test::SessionTestAccess::pendingTextCaseIntent(*session), pendingIntent);
    QVERIFY(!session->textCaseAvailable() && !session->specialCharacterAvailable() &&
            !session->listActionAvailable());

    // Stale or mismatched receipts are ignored while the real intent is pending.
    emit lm::test::SessionTestAccess::engine(*session)->textCaseResult(
        epoch - 1, pendingIntent, generation,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    emit lm::test::SessionTestAccess::engine(*session)->textCaseResult(
        epoch, pendingIntent + 1, generation,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    emit lm::test::SessionTestAccess::engine(*session)->textCaseResult(
        epoch, pendingIntent, generation - 1,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    emit lm::test::SessionTestAccess::engine(*session)->textCaseResult(
        epoch, pendingIntent, generation,
        QStringLiteral(".uno:ChangeCaseToUpper"), true, QString());
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->textCasePending());

    // Deadline expiry quarantines textCase without dropping unconfirmed dirty state.
    lm::test::SessionTestAccess::textCaseDeadline(*session)->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("timed out"));
    QVERIFY(!session->textCasePending() && lm::test::SessionTestAccess::textCaseBlocked(*session));
    QVERIFY(!session->textCaseAvailable());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(pendingIntent));

    // Late worker completion after timeout must stay ignored.
    emit lm::test::SessionTestAccess::engine(*session)->textCaseResult(
        epoch, pendingIntent, generation,
        QStringLiteral(".uno:ChangeCaseToSentenceCase"), true, QString());
    QTest::qWait(30);
    QCOMPARE(finished.size(), 1);
    QVERIFY(lm::test::SessionTestAccess::textCaseBlocked(*session) && session->dirty());

    ::kill(pid, SIGCONT);
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(!lm::test::SessionTestAccess::textCaseBlocked(*session) && session->textCaseAvailable());
    QVERIFY(!session->dirty());

    // Malformed result (applied=true with non-empty error) quarantines safely.
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0) ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->textContextGeneration();
    QVERIFY(session->changeTextCase(QStringLiteral(".uno:ChangeCaseToToggleCase"),
                                    epoch2, gen2));
    const auto intent2 = lm::test::SessionTestAccess::pendingTextCaseIntent(*session);
    emit lm::test::SessionTestAccess::engine(*session)->textCaseResult(
        epoch2, intent2, gen2, QStringLiteral(".uno:ChangeCaseToToggleCase"),
        true, QStringLiteral("contradictory error"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool());
    QVERIFY(finished.last()[4].toString().contains("Malformed"));
    QVERIFY(lm::test::SessionTestAccess::textCaseBlocked(*session) && !session->textCaseAvailable());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent2));
    ::kill(pid2, SIGCONT);

    // Rapid close/reopen while a conversion is pending clears state cleanly.
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    session->key(LOK_KEYEVENT_KEYUP, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY(session->textCaseAvailable());
    const auto epoch3 = session->documentEpoch();
    QVERIFY(session->changeTextCase(QStringLiteral(".uno:ChangeCaseRotateCase"),
                                    epoch3, session->textContextGeneration()));
    QVERIFY(session->textCasePending());
    openInSession(fixture);
    barrier();
    QVERIFY(!session->textCasePending() && !lm::test::SessionTestAccess::textCaseBlocked(*session));
    QTRY_VERIFY(session->textCaseAvailable());
    QVERIFY(!session->dirty());
    QVERIFY(session->documentEpoch() > epoch3);
#endif
  }
};
QTEST_MAIN(WriterCharacterStylesTests)
#include "WriterCharacterStylesTests.moc"
