#include "engine/LibreOfficeEngine.h"
#include "engine/LiteralSearch.h"
#include "engine/SectionActions.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QRectF>
#include <QVariantList>
#include <QVariantMap>
#include <QtTest>
#include <limits>

class ProtocolSchemaTests : public QObject {
  Q_OBJECT
  QVariantMap validWordCountData() const {
    return {{"title", QStringLiteral("Word Count")},
            {"selectionLabel", QStringLiteral("Selection")},
            {"documentLabel", QStringLiteral("Document")},
            {"wordsLabel", QStringLiteral("Words")},
            {"charactersIncludingSpacesLabel",
             QStringLiteral("Characters including spaces")},
            {"charactersExcludingSpacesLabel",
             QStringLiteral("Characters excluding spaces")},
            {"cjkLabel", QStringLiteral("Asian characters and Korean words")},
            {"standardizedPagesLabel", QStringLiteral("Standardized pages")},
            {"commentsLabel", QStringLiteral("Comments")},
            {"closeLabel", QStringLiteral("Close")},
            {"selectionWords", QStringLiteral("0")},
            {"documentWords", QStringLiteral("3")},
            {"selectionCharacters", QStringLiteral("0")},
            {"documentCharacters", QStringLiteral("13")},
            {"selectionCharactersNoSpaces", QStringLiteral("0")},
            {"documentCharactersNoSpaces", QStringLiteral("13")},
            {"selectionCjk", QStringLiteral("0")},
            {"documentCjk", QStringLiteral("0")},
            {"comments", QStringLiteral("0")},
            {"selectionStandardizedPages", QStringLiteral("0")},
            {"documentStandardizedPages", QStringLiteral("0")},
            {"cjkVisible", true},
            {"standardizedPagesVisible", false}};
  }
  QVariantMap validSpellingDialogData() const {
    return {{"title", QStringLiteral("Spelling: English (USA)")},
            {"language", QStringLiteral("English (USA)")},
            {"suggestions", QVariantList{QStringLiteral("propeller")}},
            {"errorImage", QStringLiteral("data:image/png;base64,AA==")},
            {"identity", QByteArray(32, '\x2a')},
            {"changeLabel", QStringLiteral("Change")},
            {"closeLabel", QStringLiteral("Close")}};
  }
  QVariantMap validDocumentPropertiesData() const {
    return {{"title", QStringLiteral("Example title")},
            {"subject", QStringLiteral("Example subject")},
            {"keywords", QStringLiteral("alpha, beta")},
            {"comments", QStringLiteral("Example description\n中文")}};
  }
private slots:
  void sectionRemovalReceiptSchemaRejectsCoercion() {
    QVariantMap payload{
        {"intent", QVariant::fromValue<quint64>(42)},
        {"previousName", QStringLiteral("Example Section")},
        {"removed", false},
        {"mutationStarted", false},
        {"error", QStringLiteral(
             "This bounded workflow can remove only a document with one ordinary section")}};
    QVERIFY(lm::sectionRemovalResultPayloadValid(payload));
    for (const auto &key : {"intent", "previousName", "removed",
                            "mutationStarted", "error"}) {
      auto missing = payload;
      missing.remove(key);
      QVERIFY(!lm::sectionRemovalResultPayloadValid(missing));
    }
    for (const auto &[key, value] :
         std::initializer_list<std::pair<QString, QVariant>>{
             {"intent", QStringLiteral("42")},
             {"previousName", QByteArray("Example Section")},
             {"removed", 0},
             {"mutationStarted", 0},
             {"error", QByteArray("failure")}}) {
      auto wrongType = payload;
      wrongType.insert(key, value);
      QVERIFY(!lm::sectionRemovalResultPayloadValid(wrongType));
    }
  }
  void literalSearchContractBounds() {
    QVERIFY(lm::validLiteralSearch("中文 alpha")); QVERIFY(lm::validLiteralSearch(" "));
    for (const auto &text : {QString(), QString(1025, 'x'), QString("a\nb"), QString("a\rb"), QString(QChar(0)), QString(QChar(0xd800))})
      QVERIFY(!lm::validLiteralSearch(text));
    const auto args = QJsonDocument::fromJson(lm::literalSearchArguments("中文 alpha", true, true)).object();
    QCOMPARE(args.value("SearchItem.Command").toObject(), (QJsonObject{{"type","short"},{"value",0}}));
    QCOMPARE(args.value("SearchItem.AlgorithmType2").toObject(), (QJsonObject{{"type","short"},{"value",1}}));
    QCOMPARE(args.value("SearchItem.TransliterateFlags").toObject().value("value").toInt(), 0x40000000);
    QCOMPARE(args.value("SearchItem.Backward").toObject().value("value"), QJsonValue(true));
    for (const auto &strict : {
             lm::literalSearchArguments("cafe", true, false, false, true),
             lm::literalFindAllArguments("cafe", false, false, false, true),
             lm::literalReplaceArguments("cafe", "Tea", false, false, false, true),
             lm::literalReplaceAllArguments("cafe", "Tea", false, false, false, true)}) {
      QCOMPARE(QJsonDocument::fromJson(strict).object()
                   .value("SearchItem.TransliterateFlags").toObject(),
               (QJsonObject{{"type", "long"}, {"value", 0x100}}));
    }
    QCOMPARE(lm::literalTransliterationFlags(true, true), 0);
    QVERIFY(lm::literalSelectionMatches("café", "cafe", true, false));
    QVERIFY(lm::literalSelectionMatches("Cafe\u0301", "cafe", false, false));
    QVERIFY(!lm::literalSelectionMatches("Café", "cafe", true, false));
    QVERIFY(!lm::literalSelectionMatches("café", "cafe", false, true));
    QVERIFY(!lm::literalSelectionMatches("decafé", "cafe", false, false));
    QVERIFY(!lm::literalSelectionMatches("\u0301", "\u0300", false, false));
    QVERIFY(!lm::literalSelectionMatches(QString(8193, QChar(0x0301)), "a", false, false));
    const auto findAllArgs = QJsonDocument::fromJson(
        lm::literalFindAllArguments("\u4e2d\u6587 alpha", true)).object();
    QCOMPARE(findAllArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(findAllArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(false));
    QCOMPARE(findAllArgs.value("SearchItem.TransliterateFlags")
                 .toObject()
                 .value("value")
                 .toInt(),
             0x40000000);
    QVERIFY(lm::literalFindAllArguments({}, false).isEmpty());
    const auto regexpFindAll = QJsonDocument::fromJson(
        lm::literalFindAllArguments("Alpha[0-9]+", true, false, false, false, true)).object();
    const auto searchItem = [&](const QString &key) {
      return regexpFindAll.value("SearchItem." + key).toObject();
    };
    QCOMPARE(searchItem("SearchString"),
             (QJsonObject{{"type", "string"}, {"value", "Alpha[0-9]+"}}));
    QCOMPARE(searchItem("Command"), (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(searchItem("AlgorithmType"), (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(searchItem("AlgorithmType2"), (QJsonObject{{"type", "short"}, {"value", 2}}));
    QVERIFY(lm::literalFindAllArguments("Alpha[0-9]+", true, true,
                                        false, false, true).isEmpty());
    QVERIFY(lm::literalSearchArgumentsForCommand("Alpha[0-9]+", false, true, 0,
                                                 false, true, false, true).isEmpty());
    const auto scopedRegexFindAll = QJsonDocument::fromJson(
        lm::literalFindAllArguments("Alpha[0-9]+", true, false, true, false, true)).object();
    QVERIFY(!scopedRegexFindAll.isEmpty());
    QCOMPARE(scopedRegexFindAll.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(scopedRegexFindAll.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(scopedRegexFindAll.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(scopedRegexFindAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1800}}));
    for (const auto &arguments : {
             lm::literalSearchArguments("cat", false, false, true),
             lm::literalFindAllArguments("cat", false, true),
             lm::literalReplaceArguments("cat", "DOG", false, false, true),
             lm::literalReplaceAllArguments("cat", "DOG", false, true)}) {
      const auto flags = QJsonDocument::fromJson(arguments)
                             .object().value("SearchItem.SearchFlags").toObject();
      QCOMPARE(flags.value("type").toString(), QString("long"));
      QCOMPARE(flags.value("value").toInt(), 0x10);
    }
    const auto scopedFindAll = QJsonDocument::fromJson(
        lm::literalFindAllArguments("target", true, true, true)).object();
    QCOMPARE(scopedFindAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1810}}));
    QVERIFY(lm::literalSearchArgumentsForCommand("target", false, true, 0,
                                                 false, true).isEmpty());
    const auto scopedArgs = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("target", "CHANGED", true, true, true))
                                .object();
    QCOMPARE(scopedArgs.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1810}}));
    QVERIFY(lm::literalReplacementArguments("target", "CHANGED", false, true,
                                            2, false, true).isEmpty());
    QVERIFY(lm::validLiteralReplacement(QString()));
    QVERIFY(lm::validLiteralReplacement(QStringLiteral("替换 Beta")));
    for (const auto &text : {QString(1025, 'x'), QString("a\nb"),
                             QString("a\rb"), QString(QChar(0)),
                             QString(QChar(0xd800))})
      QVERIFY(!lm::validLiteralReplacement(text));
    const auto replaceArgs = QJsonDocument::fromJson(
        lm::literalReplaceArguments("中文 alpha", "替换 Beta", true, true))
                                 .object();
    QCOMPARE(replaceArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(replaceArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "替换 Beta"}}));
    QCOMPARE(replaceArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(true));
    const auto replaceAllArgs = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("中文 alpha", "替换 Beta", false))
                                    .object();
    QCOMPARE(replaceAllArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 3}}));
    QCOMPARE(replaceAllArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(false));
    QCOMPARE(replaceAllArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "替换 Beta"}}));
    const auto regexReplaceArgs = QJsonDocument::fromJson(
        lm::literalReplaceArguments("(Alpha)([0-9]+)", "$2-$1", true, true,
                                    false, false, true)).object();
    QCOMPARE(regexReplaceArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "$2-$1"}}));
    QCOMPARE(regexReplaceArgs.value("SearchItem.Backward").toObject().value("value"),
             QJsonValue(true));
    const auto regexReplaceAllArgs = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("(Alpha)([0-9]+)", "", false, false,
                                       false, false, true)).object();
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 3}}));
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(regexReplaceAllArgs.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", ""}}));
    QVERIFY(lm::literalReplaceArguments("Alpha[0-9]+", "$0", false, true, true,
                                        false, true).isEmpty());
    QVERIFY(lm::literalReplacementArguments("Alpha[0-9]+", "$0", false, true, 2,
                                            false, true, false, true).isEmpty());
    QVERIFY(lm::literalReplaceAllArguments("Alpha[0-9]+", "$0", true, true,
                                           false, false, true).isEmpty());
    QVERIFY(lm::literalReplaceAllArguments("Alpha[0-9]+", "$0", true, true,
                                           true, false, true).isEmpty());
    const auto scopedRegexReplaceAll = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("(Alpha)([0-9]+)", "$2-$1", true, false,
                                       true, false, true)).object();
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.Command").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 3}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.AlgorithmType").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 1}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.AlgorithmType2").toObject(),
             (QJsonObject{{"type", "short"}, {"value", 2}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1800}}));
    QCOMPARE(scopedRegexReplaceAll.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", "$2-$1"}}));
    const auto scopedRegexEmptyAll = QJsonDocument::fromJson(
        lm::literalReplaceAllArguments("(Alpha)([0-9]+)", "", true, false,
                                       true, false, true)).object();
    QCOMPARE(scopedRegexEmptyAll.value("SearchItem.SearchFlags").toObject(),
             (QJsonObject{{"type", "long"}, {"value", 0x1800}}));
    QCOMPARE(scopedRegexEmptyAll.value("SearchItem.ReplaceString").toObject(),
             (QJsonObject{{"type", "string"}, {"value", ""}}));
    QVERIFY(lm::literalReplaceArguments({}, "replacement", false, false)
                .isEmpty());
    QVERIFY(lm::literalReplaceArguments("query", QString(1025, 'x'),
                                        false, false)
                .isEmpty());
    QCOMPARE(lm::literalTextSelectionBounds("1418, 1418, 586, 280"),
             QRectF(1418, 1418, 586, 280));
    QCOMPARE(lm::literalTextSelectionBounds(
                 "1418, 1418, 586, 280; 1418, 1698, 200, 280"),
             QRectF(1418, 1418, 586, 560));
    QCOMPARE(lm::literalTextSelectionBounds(
                 "1417, 1971, 1, 274; 1418, 1694, 9972, 275; 1417, 1970, 9973, 0"),
             QRectF(1417, 1694, 9973, 551));
    for (const auto &badSelection : QList<QByteArray>{
             "", "EMPTY", "1417, 1970, 9973, 0", "1417, 1970, 0, 275",
             "-1, 1418, 100, 200", "2147483647, 1970, 1, 10",
             QByteArray(65537, 'x')})
      QVERIFY(lm::literalTextSelectionBounds(badSelection).isEmpty());
    const QByteArray payload = R"({"searchString":"alpha","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"1418, 1418, 586, 280;1418,1698,200,280"}]})";
    QCOMPARE(lm::literalSearchRectangle(payload,"alpha"),QRectF(1418,1418,586,560));
    QCOMPARE(lm::literalSearchRectangle(
                 R"({"searchString":"^$","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"1417, 1971, 1, 274; 1418, 1694, 9972, 275; 1417, 1970, 9973, 0"}]})",
                 "^$"),
             QRectF(1417, 1694, 9973, 551));
    QCOMPARE(lm::literalSearchRectangle(
                 R"({"searchString":"^$","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"90000,90000,50,0; 1417,1694,0,275; 1418,1694,9972,275"}]})",
                 "^$"),
             QRectF(1418, 1694, 9972, 275));
    QCOMPARE(lm::literalSearchRectangle(
                 R"({"searchString":"^$","highlightAll":"false","searchResultSelection":[{"part":"0","rectangles":"1418, 1418, 586, 280; 1418, 1698, 0, 280"}]})",
                 "^$"),
             QRectF(1418, 1418, 586, 280));
    for (const auto &bad : QList<QByteArray>{"{}",QByteArray(payload).replace("alpha","different"),
        QByteArray(payload).replace("\"false\"","\"true\""),QByteArray(payload).replace("\"0\"","\"1\""),
        QByteArray(payload).replace("586","-1"),QByteArray(payload).replace("586","9999999999999"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1417, 1970, 9973, 0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1417, 1970, 0, 275"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1417, 1970, 9973, 0; 1418, 1694, 0, 275; 0, 0, 0, 0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;-1,1970,50,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;1417,-1,50,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;1417,1970,-1,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;1417,1970,0,-1"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;2147483647,1970,1,0"),
        QByteArray(payload).replace("1418, 1418, 586, 280;1418,1698,200,280", "1418,1694,100,275;9999999999999,1970,0,0"),
        QByteArray(65537,'x')})
      QVERIFY(lm::literalSearchRectangle(bad,"alpha").isEmpty());
    const QByteArray allPayload = R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280"},{"part":"0","rectangles":"2064,1418,520,280;2064,1698,100,200"},{"part":"0","rectangles":"3680,1418,586,280"}]})";
    const auto all = lm::literalFindAllSelection(allPayload, "alpha");
    QVERIFY(all.valid); QCOMPARE(all.count, 3);
    QCOMPARE(all.bounds, QRectF(1418, 1418, 2848, 480));
    const auto mixedAll = lm::literalFindAllSelection(
        R"({"searchString":"^$","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1417, 1971, 1, 274; 1418, 1694, 9972, 275; 1417, 1970, 9973, 0"},{"part":"0","rectangles":"90000, 90000, 50, 0; 1417, 2800, 0, 275; 1418, 2800, 9972, 275"}]})",
        "^$");
    QVERIFY(mixedAll.valid); QCOMPARE(mixedAll.count, 2);
    QCOMPARE(mixedAll.bounds, QRectF(1417, 1694, 9973, 1381));
    for (const auto &bad : QList<QByteArray>{
             "{}", QByteArray(allPayload).replace("alpha", "different"),
             QByteArray(allPayload).replace("\"true\"", "\"false\""),
             QByteArray(allPayload).replace("\"0\"", "\"1\""),
             QByteArray(allPayload).replace("586", "-1"),
             QByteArray(allPayload).replace("586", "2147483647"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1417,1970,9973,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1417,1970,0,275"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280"},{"part":"0","rectangles":"1417,1970,9973,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;1417,1970,-1,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;1417,1970,0,-1"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;-1,1970,50,0"}]})"),
             QByteArray(R"({"searchString":"alpha","highlightAll":"true","searchResultSelection":[{"part":"0","rectangles":"1418,1418,586,280;2147483647,1970,1,0"}]})"),
             QByteArray(65537, 'x')}) {
      const auto parsed = lm::literalFindAllSelection(bad, "alpha");
      QVERIFY(!parsed.valid); QCOMPARE(parsed.count, 0);
      QVERIFY(parsed.bounds.isEmpty());
    }
  }
  void spellingDialogProtocolSchemasRejectCoercionAndImpossibleStates() {
    QVariantMap snapshot{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validSpellingDialogData()}, {"success", true},
        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::spellingDialogResultPayloadValid(snapshot));
    for (const auto &key : {"ticket", "generation", "data", "success",
                            "mutationObserved", "error"}) {
      auto missing = snapshot;
      missing.remove(key);
      QVERIFY(!lm::spellingDialogResultPayloadValid(missing));
    }
    auto invalid = snapshot;
    auto data = invalid.value("data").toMap();
    data.remove("identity");
    invalid["data"] = data;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    invalid = snapshot;
    data = invalid.value("data").toMap();
    data["identity"] = QByteArray(31, '\x2a');
    invalid["data"] = data;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    invalid = snapshot;
    data = invalid.value("data").toMap();
    data["suggestions"] = QStringList{QStringLiteral("propeller")};
    invalid["data"] = data;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    invalid = snapshot;
    invalid["mutationObserved"] = true;
    QVERIFY(!lm::spellingDialogResultPayloadValid(invalid));
    snapshot["data"] = QVariantMap();
    snapshot["success"] = false;
    snapshot["error"] = QStringLiteral("native dialog unavailable");
    QVERIFY(lm::spellingDialogResultPayloadValid(snapshot));
    snapshot["error"] = QString();
    QVERIFY(!lm::spellingDialogResultPayloadValid(snapshot));

    QVariantMap correction{
        {"intent", QVariant::fromValue<quint64>(91)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validSpellingDialogData()}, {"changed", true},
        {"unchanged", false}, {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::spellingSuggestionResultPayloadValid(correction));
    for (const auto &key : {"intent", "generation", "data", "changed",
                            "unchanged", "mutationStarted", "error"}) {
      auto missing = correction;
      missing.remove(key);
      QVERIFY(!lm::spellingSuggestionResultPayloadValid(missing));
    }
    invalid = correction;
    invalid["unchanged"] = true;
    QVERIFY(!lm::spellingSuggestionResultPayloadValid(invalid));
    invalid = correction;
    invalid["mutationStarted"] = false;
    QVERIFY(!lm::spellingSuggestionResultPayloadValid(invalid));
    correction["data"] = QVariantMap();
    correction["changed"] = false;
    correction["unchanged"] = true;
    correction["mutationStarted"] = false;
    correction["error"] = QStringLiteral("suggestion changed");
    QVERIFY(lm::spellingSuggestionResultPayloadValid(correction));
    correction["unchanged"] = false;
    correction["mutationStarted"] = true;
    correction["error"] = QStringLiteral("mutation state unknown");
    QVERIFY(lm::spellingSuggestionResultPayloadValid(correction));
    correction["error"] = QString();
    QVERIFY(!lm::spellingSuggestionResultPayloadValid(correction));
  }
  void documentPropertiesProtocolSchemaValidation() {
    QVariantMap result{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validDocumentPropertiesData()}, {"success", true},
        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::documentPropertiesResultPayloadValid(result));
    for (const auto &key : {"ticket", "generation", "data", "success",
                            "mutationObserved", "error"}) {
      auto missing = result;
      missing.remove(key);
      QVERIFY(!lm::documentPropertiesResultPayloadValid(missing));
    }
    auto invalid = result;
    auto data = invalid.value("data").toMap();
    data.remove("subject");
    invalid["data"] = data;
    QVERIFY(!lm::documentPropertiesResultPayloadValid(invalid));
    invalid = result;
    data = invalid.value("data").toMap();
    data["comments"] = QByteArray("not text");
    invalid["data"] = data;
    QVERIFY(!lm::documentPropertiesResultPayloadValid(invalid));
    invalid = result;
    invalid["mutationObserved"] = true;
    QVERIFY(!lm::documentPropertiesResultPayloadValid(invalid));
    result["data"] = QVariantMap();
    result["success"] = false;
    result["error"] = QStringLiteral("native dialog unavailable");
    QVERIFY(lm::documentPropertiesResultPayloadValid(result));
    result["error"] = QString();
    QVERIFY(!lm::documentPropertiesResultPayloadValid(result));

    QVariantMap update{
        {"intent", QVariant::fromValue<quint64>(91)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validDocumentPropertiesData()}, {"updated", true},
        {"unchanged", false}, {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::documentPropertiesUpdateResultPayloadValid(update));
    for (const auto &key : {"intent", "generation", "data", "updated",
                            "unchanged", "mutationStarted", "error"}) {
      auto missing = update;
      missing.remove(key);
      QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(missing));
    }
    invalid = update;
    invalid["unchanged"] = true;
    QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(invalid));
    invalid = update;
    invalid["mutationStarted"] = false;
    QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(invalid));
    update["data"] = QVariantMap();
    update["updated"] = false;
    update["unchanged"] = true;
    update["mutationStarted"] = false;
    update["error"] = QStringLiteral("unchanged");
    QVERIFY(lm::documentPropertiesUpdateResultPayloadValid(update));
    update["unchanged"] = false;
    update["mutationStarted"] = true;
    QVERIFY(lm::documentPropertiesUpdateResultPayloadValid(update));
    update["error"] = QString();
    QVERIFY(!lm::documentPropertiesUpdateResultPayloadValid(update));
  }
  void wordCountProtocolSchemaRejectsCoercionAndImpossibleStates() {
    QVariantMap payload{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"data", validWordCountData()}, {"success", true},
        {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(lm::wordCountResultPayloadValid(payload));
    for (const auto &key : {"ticket", "generation", "data", "success",
                            "mutationObserved", "error"}) {
      auto missing = payload;
      missing.remove(key);
      QVERIFY(!lm::wordCountResultPayloadValid(missing));
    }
    auto invalid = payload;
    auto data = invalid.value("data").toMap();
    data.remove("documentWords");
    invalid["data"] = data;
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    data = invalid.value("data").toMap();
    data["documentWords"] = 3;
    invalid["data"] = data;
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    invalid["ticket"] = QStringLiteral("42");
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    invalid["mutationObserved"] = true;
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));
    invalid = payload;
    invalid["error"] = QStringLiteral("failure");
    QVERIFY(!lm::wordCountResultPayloadValid(invalid));

    payload["data"] = QVariantMap();
    payload["success"] = false;
    payload["error"] = QStringLiteral("native dialog unavailable");
    QVERIFY(lm::wordCountResultPayloadValid(payload));
    payload["mutationObserved"] = true;
    QVERIFY(lm::wordCountResultPayloadValid(payload));
    payload["error"] = QString();
    QVERIFY(!lm::wordCountResultPayloadValid(payload));
  }
  void sortProtocolSchemasRejectCoercionAndImpossibleStates() {
    QVariantMap identity{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"mode", QStringLiteral("text")},
        {"sha256", QByteArray(32, 'a')},
        {"utf8Bytes", 29},
        {"error", QString()}};
    QVERIFY(lm::sortSelectionIdentityResultPayloadValid(identity));
    identity["mode"] = QStringLiteral("table");
    QVERIFY(lm::sortSelectionIdentityResultPayloadValid(identity));
    for (const auto &key : {"ticket", "generation", "mode", "sha256",
                            "utf8Bytes", "error"}) {
      auto missing = identity;
      missing.remove(key);
      QVERIFY(!lm::sortSelectionIdentityResultPayloadValid(missing));
    }
    for (const auto &mode : {QString(), QStringLiteral("rows"),
                             QStringLiteral("TEXT")}) {
      auto invalid = identity;
      invalid["mode"] = mode;
      QVERIFY(!lm::sortSelectionIdentityResultPayloadValid(invalid));
    }
    auto failedIdentity = identity;
    failedIdentity["sha256"] = QByteArray();
    failedIdentity["utf8Bytes"] = 0;
    failedIdentity["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::sortSelectionIdentityResultPayloadValid(failedIdentity));
    auto coercedIdentity = identity;
    coercedIdentity["ticket"] = QStringLiteral("42");
    QVERIFY(!lm::sortSelectionIdentityResultPayloadValid(coercedIdentity));

    QVariantMap result{
        {"intent", QVariant::fromValue<quint64>(51)},
        {"generation", QVariant::fromValue<quint64>(9)},
        {"mode", QStringLiteral("text")},
        {"descending", false},
        {"sorted", true},
        {"unchanged", false},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::sortSelectionResultPayloadValid(result));
    result["mode"] = QStringLiteral("table");
    result["descending"] = true;
    QVERIFY(lm::sortSelectionResultPayloadValid(result));
    auto safeNoOp = result;
    safeNoOp["sorted"] = false;
    safeNoOp["unchanged"] = true;
    safeNoOp["mutationStarted"] = false;
    safeNoOp["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::sortSelectionResultPayloadValid(safeNoOp));
    auto uncertain = result;
    uncertain["sorted"] = false;
    uncertain["error"] = QStringLiteral("history was inconclusive");
    QVERIFY(lm::sortSelectionResultPayloadValid(uncertain));
    for (const auto &key : {"intent", "generation", "mode", "descending",
                            "sorted", "unchanged", "mutationStarted",
                            "error"}) {
      auto missing = result;
      missing.remove(key);
      QVERIFY(!lm::sortSelectionResultPayloadValid(missing));
    }
    auto impossible = result;
    impossible["sorted"] = true;
    impossible["unchanged"] = true;
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
    impossible = safeNoOp;
    impossible["mutationStarted"] = true;
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
    impossible = result;
    impossible["mode"] = QStringLiteral("rows");
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
    impossible = result;
    impossible["descending"] = 1;
    QVERIFY(!lm::sortSelectionResultPayloadValid(impossible));
  }
  void tableToTextResultSchemaRejectsCoercion() {
    QVariantMap payload{
        {"intent", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"delimiter", QStringLiteral("\t")},
        {"converted", true},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::tableToTextResultPayloadValid(payload));
    for (const auto &key : {"intent", "generation", "delimiter", "converted",
                            "mutationStarted", "error"}) {
      auto missing = payload;
      missing.remove(key);
      QVERIFY(!lm::tableToTextResultPayloadValid(missing));
    }
    for (const auto &[key, value] :
         std::initializer_list<std::pair<QString, QVariant>>{
             {"intent", QStringLiteral("42")},
             {"generation", 7},
             {"delimiter", QByteArray("\\t")},
             {"converted", 1},
             {"mutationStarted", 1},
             {"error", QByteArray("failure")}}) {
      auto wrongType = payload;
      wrongType.insert(key, value);
      QVERIFY(!lm::tableToTextResultPayloadValid(wrongType));
    }
  }
  void textToTableProtocolSchemasRejectCoercionAndImpossibleStates() {
    QVariantMap identity{
        {"ticket", QVariant::fromValue<quint64>(42)},
        {"generation", QVariant::fromValue<quint64>(7)},
        {"sha256", QByteArray(32, 'a')},
        {"utf8Bytes", 29},
        {"error", QString()}};
    QVERIFY(lm::textSelectionIdentityResultPayloadValid(identity));
    for (const auto &key : {"ticket", "generation", "sha256", "utf8Bytes",
                            "error"}) {
      auto missing = identity;
      missing.remove(key);
      QVERIFY(!lm::textSelectionIdentityResultPayloadValid(missing));
    }
    auto failedIdentity = identity;
    failedIdentity["sha256"] = QByteArray();
    failedIdentity["utf8Bytes"] = 0;
    failedIdentity["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::textSelectionIdentityResultPayloadValid(failedIdentity));
    for (const auto &badHash : {QByteArray(31, 'a'), QByteArray(33, 'a')}) {
      auto malformed = identity;
      malformed["sha256"] = badHash;
      QVERIFY(!lm::textSelectionIdentityResultPayloadValid(malformed));
    }
    for (const int badSize : {0, 65537}) {
      auto malformed = identity;
      malformed["utf8Bytes"] = badSize;
      QVERIFY(!lm::textSelectionIdentityResultPayloadValid(malformed));
    }
    auto coercedIdentity = identity;
    coercedIdentity["ticket"] = QStringLiteral("42");
    QVERIFY(!lm::textSelectionIdentityResultPayloadValid(coercedIdentity));

    QVariantMap result{
        {"intent", QVariant::fromValue<quint64>(51)},
        {"generation", QVariant::fromValue<quint64>(9)},
        {"converted", true},
        {"unchanged", false},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(lm::textToTableResultPayloadValid(result));
    auto safeNoOp = result;
    safeNoOp["converted"] = false;
    safeNoOp["unchanged"] = true;
    safeNoOp["mutationStarted"] = false;
    safeNoOp["error"] = QStringLiteral("selection changed");
    QVERIFY(lm::textToTableResultPayloadValid(safeNoOp));
    auto ambiguous = result;
    ambiguous["converted"] = false;
    ambiguous["error"] = QStringLiteral("history was inconclusive");
    QVERIFY(lm::textToTableResultPayloadValid(ambiguous));
    for (const auto &key : {"intent", "generation", "converted", "unchanged",
                            "mutationStarted", "error"}) {
      auto missing = result;
      missing.remove(key);
      QVERIFY(!lm::textToTableResultPayloadValid(missing));
    }
    auto impossible = result;
    impossible["converted"] = true;
    impossible["unchanged"] = true;
    QVERIFY(!lm::textToTableResultPayloadValid(impossible));
    impossible = safeNoOp;
    impossible["mutationStarted"] = true;
    QVERIFY(!lm::textToTableResultPayloadValid(impossible));
    impossible = result;
    impossible["converted"] = false;
    impossible["mutationStarted"] = false;
    impossible["error"] = QStringLiteral("unowned failure");
    QVERIFY(!lm::textToTableResultPayloadValid(impossible));
  }
};
QTEST_GUILESS_MAIN(ProtocolSchemaTests)
#include "ProtocolSchemaTests.moc"
