#include "document/writer/bookmarks/BookmarkSessionState.h"
#include "document/writer/sections/SectionSessionState.h"
#include "document/writer/formatting/ParagraphIndentSessionState.h"
#include "document/writer/formatting/PageColumnsSessionState.h"
#include "document/writer/formatting/CharacterFormatSessionState.h"
#include "document/writer/formatting/TableSplitSessionState.h"
#include "document/writer/formatting/TableDistributeRowsSessionState.h"
#include "document/writer/formatting/ListStructureSessionState.h"
#include "document/writer/images/ImageAlignSessionState.h"
#include "document/writer/images/ImageArrangeSessionState.h"
#include "document/writer/images/ImageClipboardState.h"
#include "engine/BookmarkActions.h"
#include "engine/ImageActions.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/SectionActions.h"
#include "engine/TableActions.h"
#include "engine/writer/bookmarks/BookmarkWorkerState.h"
#include "engine/writer/formatting/ParagraphIndentState.h"
#include "engine/writer/formatting/PageColumnsState.h"
#include "engine/writer/formatting/TableLayoutState.h"
#include "engine/writer/formatting/TableSplitWorkerState.h"
#include "engine/writer/formatting/TableDistributeRowsActions.h"
#include "engine/writer/formatting/TableDistributeRowsWorkerState.h"
#include "engine/writer/formatting/ListStructureActions.h"
#include "engine/writer/formatting/ListStructureWorkerState.h"
#ifndef LOK_USE_UNSTABLE_API
#define LOK_USE_UNSTABLE_API
#endif
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include "engine/writer/formatting/CharacterFormatState.h"
#include "engine/writer/history/UndoRedoHistory.h"
#include "engine/writer/statistics/WordCountState.h"
#include "engine/writer/sections/SectionWorkerState.h"
#include "engine/writer/proofreading/SpellingWorkerState.h"
#include "engine/writer/proofreading/ThesaurusWorkerState.h"
#include "engine/writer/view/ViewLayoutState.h"
#include "engine/writer/view/SelectionModeState.h"
#include "document/writer/proofreading/ThesaurusSessionState.h"
#include "document/writer/proofreading/SpellingSessionState.h"
#include "document/writer/ruler/HorizontalRulerState.h"
#include "document/writer/view/ViewLayoutSessionState.h"
#include "document/writer/view/SelectionModeSessionState.h"
#include "document/writer/view/OnlineAutoFormatSessionState.h"
#include "engine/writer/view/OnlineAutoFormatState.h"
#include "engine/writer/images/ImageAlignState.h"
#include "engine/writer/images/ImageArrangeState.h"

#include <QDataStream>
#include <QIODevice>
#include <QJsonArray>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QtTest>
#include <array>
#include <limits>
#include <utility>

class WriterDomainStateTests : public QObject {
  Q_OBJECT
private slots:
  void tableLayoutWireRetainsEpochAndRejectsMalformedResult() {
    const lm::TableLayoutSnapshot table{
        "Example Table", lm::TableHorizontalAlignment::Center, 450, 12, 693};
    const QVariantMap prepared{
        {"epoch", QVariant::fromValue(quint64(14))},
        {"ticket", QVariant::fromValue(quint64(4))},
        {"generation", QVariant::fromValue(quint64(8))},
        {"data", table.payload()}, {"success", true}, {"mutationObserved", false},
        {"error", QString()}};
    QByteArray frame;
    QDataStream encode(&frame, QIODevice::WriteOnly);
    encode.setVersion(QDataStream::Qt_6_8);
    encode << prepared;
    QDataStream decode(frame);
    decode.setVersion(QDataStream::Qt_6_8);
    QVariantMap decoded;
    decode >> decoded;
    QCOMPARE(decode.status(), QDataStream::Ok);
    QVERIFY(lm::tableLayoutReplyValid(decoded, false));
    auto malformed = decoded;
    malformed.remove("epoch");
    QVERIFY(!lm::tableLayoutReplyValid(malformed, false));
    malformed = decoded;
    malformed.insert("epoch", 14);
    QVERIFY(!lm::tableLayoutReplyValid(malformed, false));
    auto changed = std::move(decoded);
    changed.remove("ticket");
    changed.remove("success");
    changed.remove("mutationObserved");
    changed.insert("intent", QVariant::fromValue(quint64(15)));
    changed.insert("updated", true);
    changed.insert("unchanged", false);
    changed.insert("mutationStarted", true);
    QVERIFY(lm::tableLayoutReplyValid(changed, true));
    changed.insert("unchanged", true);
    QVERIFY(!lm::tableLayoutReplyValid(changed, true));
  }
  void imageClipboardRequestIsSingleUse() {
    lm::ImageClipboardState state;
    const auto first = state.begin("image-one", 1);
    QCOMPARE(state.begin("image-one", 1), 0u);
    const auto second = state.begin("image-two", 2);
    QVERIFY(!state.consume(first, "image-one", 1));
    QVERIFY(state.consume(second, "image-two", 2));
    QVERIFY(!state.consume(second, "image-two", 2));

    const auto stale = state.begin("image-two", 2);
    QVERIFY(!state.consume(stale, "image-two", 3));
    QVERIFY(!state.consume(stale, "image-two", 2));

    const auto cancelled = state.begin("image-two", 3);
    state.clear();
    QVERIFY(!state.consume(cancelled, "image-two", 3));

    using Action = lm::ImageClipboardState::Action;
    const auto copy = state.begin("image-two", 4);
    const auto cut = state.begin("image-two", 4, Action::Cut);
    QVERIFY(cut && cut != copy);
    QCOMPARE(state.begin("image-two", 4, Action::Cut), 0u);
    QVERIFY(!state.consume(copy, "image-two", 4));
    const auto action = state.consume(cut, "image-two", 4);
    QVERIFY(action && *action == Action::Cut);
    QVERIFY(!state.consume(cut, "image-two", 4));
  }

  void wordCountPublishesOnlyCompleteUpdatesFromTheOwnedWindow() {
    lm::WordCountUpdates updates(17, {{"documentWords", QStringLiteral("2")},
                                      {"title", QStringLiteral("Word Count")}});
    const auto event = [](const char *id, const QString &text, int window = 17) {
      return QJsonObject{
          {"id", window}, {"jsontype", "dialog"}, {"action", "update"},
          {"control", QJsonObject{{"id", id}, {"type", "fixedtext"},
                                  {"text", text}}}};
    };
    const auto start = event("selectwords", "1");
    QVERIFY(!updates.update(start));
    QVERIFY(!updates.update(event("docwords", "80"))); // out of order
    QVERIFY(!updates.update(event("docComments", "9")));
    QVERIFY(!updates.update(start));
    QVERIFY(!updates.update(event("selectchars", QString(129, '1'))));
    QVERIFY(!updates.update(event("docComments", "8")));
    const auto refresh = [&] {
      const auto fields = std::array{
          std::pair{"selectwords", "1"},
          std::pair{"selectchars", "2"},
          std::pair{"selectcharsnospaces", "2"},
          std::pair{"selectcjkchars", "2"},
          std::pair{"docwords", "3"},
          std::pair{"docchars", "13"},
          std::pair{"doccharsnospaces", "11"},
          std::pair{"doccjkchars", "2"}};
      for (const auto &[id, value] : fields) {
        QVERIFY(!updates.update(event(id, "91", 73)));
        QVERIFY(!updates.update(event(id, value)));
      }
    };
    refresh();
    const auto result = updates.update(event("docComments", "0"));
    QVERIFY(result);
    QCOMPARE(result->value("documentWords").toString(), QString("3"));
    QCOMPARE(result->value("selectionCharacters").toString(), QString("2"));
    QCOMPARE(result->value("selectionCjk").toString(), QString("2"));
    QCOMPARE(result->value("title").toString(), QString("Word Count"));
    refresh();
    QVERIFY(!updates.update(event("docComments", "0")));
  }

  void undoRedoHistoryContract() {
    using namespace lm;
    const QByteArray undo = R"({"actions":[
      {"index":"0","comment":"Typing: Gamma","viewId":"0","dateTime":"2026-10-29T12:00:00"},
      {"index":"1","comment":"Typing: Beta","viewId":"0","dateTime":"2026-10-29T11:59:00"},
      {"index":"2","comment":"Typing: Alpha","viewId":"0","dateTime":"2026-10-29T11:58:00"}
    ]})";
    // Redo JSON is emitted in storage order; the official index is the
    // action order exposed by the Writer popup.
    const QByteArray redo = R"({"actions":[
      {"index":"1","comment":"Redo second","viewId":"0","dateTime":""},
      {"index":"0","comment":"Redo first","viewId":"0","dateTime":""}
    ]})";
    const auto parsed = parseUndoRedoHistory(undo, redo, 3, 2);
    QVERIFY2(parsed.error.isEmpty(), qPrintable(parsed.error));
    QCOMPARE(parsed.undo, QStringList({QStringLiteral("Typing: Gamma"),
                                       QStringLiteral("Typing: Beta"),
                                       QStringLiteral("Typing: Alpha")}));
    QCOMPARE(parsed.redo, QStringList({QStringLiteral("Redo first"),
                                       QStringLiteral("Redo second")}));

    const auto empty = parseUndoRedoHistory(
        QByteArrayLiteral("{\"actions\":\"\"}"),
        QByteArrayLiteral("{\"actions\":\"\"}"), 0, 0);
    QVERIFY(empty.error.isEmpty());
    QVERIFY(empty.undo.isEmpty() && empty.redo.isEmpty());

    auto rejected = [&](const QByteArray &badUndo, int count) {
      const auto result = parseUndoRedoHistory(
          badUndo, QByteArrayLiteral("{\"actions\":\"\"}"), count, 0);
      QVERIFY(!result.error.isEmpty());
      QVERIFY(result.undo.isEmpty() && result.redo.isEmpty());
    };
    rejected(QByteArrayLiteral("not-json"), 0);
    rejected(QByteArrayLiteral(
                 "{\"actions\":[{\"index\":0,\"comment\":\"One\"},"
                 "{\"index\":0,\"comment\":\"Duplicate\"}]}"),
             2);
    rejected(QByteArrayLiteral(
                 "{\"actions\":[{\"index\":1,\"comment\":\"Gap\"}]}"),
             1);
    rejected(QByteArrayLiteral(
                 "{\"actions\":[{\"index\":0,\"comment\":\"Line\\nBreak\"}]}"),
             1);
    rejected(QByteArrayLiteral(
                 "{\"actions\":[{\"index\":0,\"comment\":\"One\"}]}"),
             2);
    rejected(QByteArray(MaximumUndoRedoHistoryBytes + 1, 'x'), 0);

    QCOMPARE(undoRedoStepArguments(QStringLiteral("edit.undo"), 2),
             QByteArrayLiteral(
                 "{\"Undo\":{\"type\":\"unsigned short\",\"value\":2}}"));
    QCOMPARE(undoRedoStepArguments(QStringLiteral("edit.redo"), 3),
             QByteArrayLiteral(
                 "{\"Redo\":{\"type\":\"unsigned short\",\"value\":3}}"));
    QVERIFY(undoRedoStepArguments(QStringLiteral("edit.repeat"), 1).isEmpty());
    QVERIFY(undoRedoStepArguments(QStringLiteral("edit.undo"), 0).isEmpty());
    QVERIFY(undoRedoStepArguments(QStringLiteral("edit.undo"), 65536).isEmpty());
  }

  void viewLayoutContract() {
    using namespace lm;

    QVERIFY(validViewLayoutMode(QStringLiteral("single")));
    QVERIFY(validViewLayoutMode(QStringLiteral("automatic")));
    QVERIFY(validViewLayoutMode(QStringLiteral("book")));
    QVERIFY(!validViewLayoutMode(QStringLiteral("multiple")));
    QVERIFY(viewLayoutArguments(QStringLiteral("multiple")).isEmpty());

    const auto arguments = [](const QString &mode) {
      return QJsonDocument::fromJson(viewLayoutArguments(mode)).object()
          .value(QStringLiteral("ViewLayout"))
          .toObject()
          .value(QStringLiteral("value"))
          .toObject();
    };
    const auto single = arguments(QStringLiteral("single"));
    QCOMPARE(single.value(QStringLiteral("Columns")).toObject()
                 .value(QStringLiteral("type")), QJsonValue("long"));
    QCOMPARE(single.value(QStringLiteral("Columns")).toObject()
                 .value(QStringLiteral("value")), QJsonValue(1));
    QCOMPARE(single.value(QStringLiteral("BookMode")).toObject()
                 .value(QStringLiteral("type")), QJsonValue("boolean"));
    QCOMPARE(single.value(QStringLiteral("BookMode")).toObject()
                 .value(QStringLiteral("value")), QJsonValue(false));
    const auto automatic = arguments(QStringLiteral("automatic"));
    QCOMPARE(automatic.value(QStringLiteral("Columns")).toObject()
                 .value(QStringLiteral("value")), QJsonValue(0));
    QCOMPARE(automatic.value(QStringLiteral("BookMode")).toObject()
                 .value(QStringLiteral("value")), QJsonValue(false));
    const auto book = arguments(QStringLiteral("book"));
    QCOMPARE(book.value(QStringLiteral("Columns")).toObject()
                 .value(QStringLiteral("value")), QJsonValue(2));
    QCOMPARE(book.value(QStringLiteral("BookMode")).toObject()
                 .value(QStringLiteral("value")), QJsonValue(true));

    const auto onePage = viewLayoutPageRectangles("120,0,100,200", 1);
    QCOMPARE(onePage.size(), 1);
    for (const auto &mode : {QStringLiteral("single"),
                             QStringLiteral("automatic"),
                             QStringLiteral("book")})
      QVERIFY(viewLayoutGeometryMatches(mode, onePage));

    const auto oneColumn = viewLayoutPageRectangles(
        "0,0,100,200;0,220,100,200;0,440,100,200", 3);
    QCOMPARE(oneColumn.size(), 3);
    QVERIFY(viewLayoutGeometryMatches(QStringLiteral("single"), oneColumn));
    QVERIFY(viewLayoutGeometryMatches(QStringLiteral("automatic"), oneColumn));
    QVERIFY(!viewLayoutGeometryMatches(QStringLiteral("book"), oneColumn));

    const auto facingPages = viewLayoutPageRectangles(
        "120,0,100,200;0,220,100,200;120,220,100,200;"
        "0,440,100,200;120,440,100,200", 5);
    QCOMPARE(facingPages.size(), 5);
    QVERIFY(viewLayoutGeometryMatches(QStringLiteral("book"), facingPages));
    QVERIFY(!viewLayoutGeometryMatches(QStringLiteral("single"), facingPages));
    QVERIFY(!viewLayoutGeometryMatches(QStringLiteral("automatic"), facingPages));

    QVERIFY(viewLayoutPageRectangles("0,0,100,200", 2).isEmpty());
    QVERIFY(viewLayoutPageRectangles("0,0,0,200", 1).isEmpty());
    QVERIFY(viewLayoutPageRectangles("0,0,100,200", 0).isEmpty());
    QVERIFY(viewLayoutPageRectangles(QByteArray(1024 * 1024 + 1, 'x'), 1)
                .isEmpty());
    QVERIFY(!viewLayoutGeometryMatches(QStringLiteral("book"), {}));

    ViewLayoutWorkerState worker(this);
    worker.begin(7, QStringLiteral("book"), 3, 2);
    worker.receiptObserved = true;
    worker.receiptModified = false;
    worker.deadline->start(10000);
    QCOMPARE(worker.ticket, quint64(7));
    QCOMPARE(worker.undoBefore, 3);
    QCOMPARE(worker.redoBefore, 2);
    worker.reset();
    QCOMPARE(worker.ticket, quint64(0));
    QVERIFY(worker.target.isEmpty());
    QVERIFY(!worker.receiptObserved && !worker.receiptModified);
    QCOMPARE(worker.undoBefore, -1);
    QCOMPARE(worker.redoBefore, -1);
    QVERIFY(!worker.deadline->isActive());

    ViewLayoutSessionState session(this);
    session.establishDefault();
    QVERIFY(session.known);
    QCOMPARE(session.mode, QStringLiteral("automatic"));
    const auto ticket = session.begin(QStringLiteral("book"));
    QVERIFY(session.matches(ticket, QStringLiteral("book")));
    QVERIFY(!session.matches(ticket + 1, QStringLiteral("book")));
    QVERIFY(!session.matches(ticket, QStringLiteral("single")));
    session.finish(QStringLiteral("book"), {}, false);
    QVERIFY(session.known && !session.blocked);
    QCOMPARE(session.mode, QStringLiteral("book"));
    session.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!session.known && session.blocked);
    QVERIFY(session.mode.isEmpty());
    QCOMPARE(session.error, QStringLiteral("helper disconnected"));
    session.resetAll();
    QVERIFY(!session.known && !session.blocked && session.error.isEmpty());
  }

  void selectionModeContract() {
    using namespace lm;

    for (int mode = 0; mode <= 3; ++mode) {
      QVERIFY(validSelectionMode(mode));
      const auto object = QJsonDocument::fromJson(
          selectionModeArguments(mode)).object();
      const auto value = object.value(QStringLiteral("SelectionMode"))
                             .toObject();
      QCOMPARE(value.value(QStringLiteral("type")),
               QJsonValue(QStringLiteral("unsigned short")));
      QCOMPARE(value.value(QStringLiteral("value")), QJsonValue(mode));
    }
    QVERIFY(!validSelectionMode(-1));
    QVERIFY(!validSelectionMode(4));
    QVERIFY(selectionModeArguments(-1).isEmpty());
    QVERIFY(selectionModeArguments(4).isEmpty());

    SelectionModeWorkerState worker(this);
    worker.observe(0);
    QVERIFY(worker.known);
    QCOMPARE(worker.mode, 0);
    worker.begin(9, 3, 4, 2);
    worker.observe(2);
    QVERIFY(!worker.targetObserved);
    worker.observe(3);
    QVERIFY(worker.targetObserved);
    worker.receiptObserved = true;
    worker.deadline->start(10000);
    worker.clearTransaction();
    QVERIFY(worker.known);
    QCOMPARE(worker.mode, 3);
    QCOMPARE(worker.ticket, quint64(0));
    QVERIFY(!worker.deadline->isActive());
    worker.observe(9);
    QVERIFY(!worker.known);
    worker.resetAll();
    QCOMPARE(worker.mode, -1);

    SelectionModeSessionState session(this);
    session.observe(0);
    QVERIFY(session.known);
    const auto ticket = session.begin(2);
    QVERIFY(session.matches(ticket, 2));
    QVERIFY(!session.matches(ticket + 1, 2));
    QVERIFY(!session.matches(ticket, 3));
    session.observe(2);
    session.finish(2, {}, false);
    QCOMPARE(session.mode, 2);
    QVERIFY(session.known && !session.blocked);
    session.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!session.known && session.blocked);
    QCOMPARE(session.error, QStringLiteral("helper disconnected"));
    session.resetAll();
    QVERIFY(!session.known && !session.blocked && session.error.isEmpty());
  }

  void onlineAutoFormatContract() {
    using namespace lm;

    for (const bool enabled : {true, false}) {
      const auto object = QJsonDocument::fromJson(
          onlineAutoFormatArguments(enabled)).object();
      const auto value = object.value(QStringLiteral("OnlineAutoFormat"))
                             .toObject();
      QCOMPARE(value.value(QStringLiteral("type")),
               QJsonValue(QStringLiteral("boolean")));
      QCOMPARE(value.value(QStringLiteral("value")), QJsonValue(enabled));
    }

    OnlineAutoFormatWorkerState worker(this);
    QVERIFY(!worker.known && !worker.enabled && worker.ticket == 0);
    worker.observe(true);
    QVERIFY(worker.known && worker.enabled);
    worker.begin(11, false, 3, 1);
    worker.observe(true);
    QVERIFY(!worker.targetObserved);
    worker.observe(false);
    QVERIFY(worker.targetObserved && !worker.enabled);
    worker.receiptObserved = true;
    worker.receiptModified = false;
    worker.deadline->start(10000);
    worker.clearTransaction();
    QVERIFY(worker.known && !worker.enabled);
    QCOMPARE(worker.ticket, quint64(0));
    QVERIFY(!worker.targetObserved && !worker.receiptObserved &&
            !worker.receiptModified);
    QVERIFY(!worker.deadline->isActive());
    worker.clearKnown();
    QVERIFY(!worker.known && !worker.enabled);
    worker.observe(true);
    worker.begin(12, false, 0, 0);
    worker.resetAll();
    QVERIFY(!worker.known && !worker.enabled && worker.ticket == 0);

    OnlineAutoFormatSessionState session(this);
    session.observe(true);
    QVERIFY(session.known && session.enabled);
    session.clearKnown();
    QVERIFY(!session.known && !session.enabled);
    session.observe(true);
    const auto ticket = session.begin(false);
    QVERIFY(session.matches(ticket, false));
    QVERIFY(!session.matches(ticket + 1, false));
    QVERIFY(!session.matches(ticket, true));
    session.observe(false);
    session.finish(false, {}, false);
    QVERIFY(session.known && !session.enabled && !session.blocked &&
            session.error.isEmpty());
    session.begin(true);
    session.finish(true, QStringLiteral("timed out"), true);
    QVERIFY(session.blocked && !session.enabled);
    QCOMPARE(session.error, QStringLiteral("timed out"));
    session.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!session.known && session.blocked);
    QCOMPARE(session.error, QStringLiteral("helper disconnected"));
    session.resetAll();
    QVERIFY(!session.known && !session.enabled && !session.blocked &&
            session.error.isEmpty());
  }

  void horizontalRulerStateContract() {
    using namespace lm;
    HorizontalRulerState state;
    QString error;
    const QByteArray payload = R"({
      "margin1": 0,
      "margin2": "17000",
      "leftOffset": 2000,
      "pageOffset": "0",
      "pageWidth": 21000,
      "unit": " cm",
      "tabs": [{"position": 1250, "style": 1}]
    })";
    QVERIFY(HorizontalRulerState::parse(payload, &state, &error));
    QVERIFY(error.isEmpty() && state.valid);
    QCOMPARE(state.margin1Mm100, 0);
    QCOMPARE(state.margin2Mm100, 17000);
    QCOMPARE(state.leftOffsetMm100, 2000);
    QCOMPARE(state.pageOffsetMm100, 0);
    QCOMPARE(state.pageWidthMm100, 21000);
    QCOMPARE(state.unit, QStringLiteral("cm"));
    QCOMPARE(state.tabs.size(), 1);
    QCOMPARE(state.tabs.constFirst().positionMm100, 1250);
    QCOMPARE(state.tabs.constFirst().style, 1);

    const QByteArray officialEmptyTabs = R"({
      "margin1": 2000,
      "margin2": 19000,
      "leftOffset": 0,
      "pageOffset": 0,
      "pageWidth": 21000,
      "unit": "cm",
      "tabs": {}
    })";
    QVERIFY(HorizontalRulerState::parse(officialEmptyTabs, &state, &error));
    QVERIFY(state.valid && state.tabs.isEmpty());

    const QByteArray officialPopulatedTabs =
        "{\"margin1\":0,\"margin2\":17590,\"leftOffset\":2000,"
        "\"pageOffset\":501,\"pageWidth\":21590,\"tabs\":{"
        "\"\":{\"position\":2000,\"style\":4},"
        "\"\":{\"position\":4001,\"style\":4},"
        "\"\":{\"position\":6001,\"style\":1}},\"unit\":\"\\\"\"}";
    QVERIFY(HorizontalRulerState::parse(officialPopulatedTabs, &state, &error));
    QCOMPARE(state.tabs.size(), 3);
    QCOMPARE(state.tabs.at(0).positionMm100, 2000);
    QCOMPARE(state.tabs.at(1).positionMm100, 4001);
    QCOMPARE(state.tabs.at(2).style, 1);

    const auto invalid = [&](const QByteArray &bytes) {
      HorizontalRulerState rejected;
      QString reason;
      QVERIFY(!HorizontalRulerState::parse(bytes, &rejected, &reason));
      QVERIFY(!reason.isEmpty() && !rejected.valid);
    };
    invalid("not json");
    invalid(R"({"margin1":0,"margin2":1,"leftOffset":0,"pageOffset":0,"pageWidth":0,"unit":"cm"})");
    invalid(R"({"margin1":20,"margin2":10,"leftOffset":0,"pageOffset":0,"pageWidth":21000,"unit":"cm"})");
    invalid(R"({"margin1":0,"margin2":10,"leftOffset":0,"pageOffset":0,"pageWidth":21000,"unit":"unknown"})");
    invalid(R"({"margin1":0,"margin2":10,"leftOffset":0,"pageOffset":0,"pageWidth":21000,"unit":"cm","tabs":[{"position":0,"style":-1}]})");
    invalid(R"({"margin1":0,"margin2":10,"leftOffset":0,"pageOffset":0,"pageWidth":21000,"unit":"cm","tabs":{"position":0}})");

    state.reset();
    QVERIFY(!state.valid);
    QCOMPARE(state.pageWidthMm100, 0);
    QVERIFY(state.tabs.isEmpty());
  }

  void thesaurusContractValidation() {
    using namespace lm;
    const QJsonArray entries{
        QJsonObject{{"row", 0}, {"text", "1. (adj) quick"}},
        QJsonObject{{"row", 1}, {"text", "   quick"}},
        QJsonObject{{"row", 2}, {"text", "   rapid"}},
        QJsonObject{{"row", 3}, {"text", "2. (noun) fast"}},
        QJsonObject{{"row", 4}, {"text", "   abstinence"}}};
    const QJsonObject dialog{
        {"dialogid", "ThesaurusDialog"}, {"jsontype", "dialog"},
        {"type", "dialog"}, {"id", 7}, {"title", "Thesaurus (English (USA))"},
        {"responses", QJsonArray{
             QJsonObject{{"id", "ok"}, {"response", 1}},
             QJsonObject{{"id", "cancel"}, {"response", 0}}}},
        {"children", QJsonArray{
             QJsonObject{{"id", "wordcb"}, {"type", "combobox"},
                         {"enabled", true}, {"text", "fast"}},
             QJsonObject{{"id", "langcb"}, {"type", "listbox"},
                         {"enabled", true},
                         {"entries", QJsonArray{"English (USA)"}}},
             QJsonObject{{"id", "alternatives"},
                         {"type", "treelistbox"}, {"enabled", true},
                         {"entries", entries}},
             QJsonObject{{"id", "ok"}, {"type", "pushbutton"},
                         {"enabled", true}, {"text", "~Replace"}},
             QJsonObject{{"id", "cancel"}, {"type", "pushbutton"},
                         {"enabled", true}, {"text", "~Cancel"}}}}};
    QString error;
    const auto data = thesaurusDialogData(dialog, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(thesaurusDialogDataValid(data));
    QCOMPARE(data.value("currentWord").toString(), QStringLiteral("fast"));
    QCOMPARE(data.value("language").toString(), QStringLiteral("English (USA)"));
    QCOMPARE(data.value("replaceLabel").toString(), QStringLiteral("Replace"));
    const auto candidates = data.value("candidates").toList();
    QCOMPARE(candidates.size(), 3);
    QCOMPARE(candidates.first().toMap().value("nativeRow").toInt(), 1);
    QCOMPARE(candidates.first().toMap().value("text").toString(),
             QStringLiteral("quick"));
    QCOMPARE(candidates.last().toMap().value("nativeRow").toInt(), 4);
    QCOMPARE(data.value("identity").toByteArray().size(),
             QCryptographicHash::hashLength(QCryptographicHash::Sha256));

    auto malformed = dialog;
    malformed.insert("responses", QJsonArray{
        QJsonObject{{"id", "cancel"}, {"response", 0}}});
    QVERIFY(thesaurusDialogData(malformed, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    malformed = dialog;
    auto children = malformed.value("children").toArray();
    auto alternatives = children.at(2).toObject();
    auto nonSequential = alternatives.value("entries").toArray();
    auto badRow = nonSequential.at(1).toObject();
    badRow.insert("row", 9);
    nonSequential[1] = badRow;
    alternatives.insert("entries", nonSequential);
    children[2] = alternatives;
    malformed.insert("children", children);
    QVERIFY(thesaurusDialogData(malformed, &error).isEmpty());

    const QVariantMap readPayload{
        {"ticket", QVariant::fromValue(quint64(1))},
        {"generation", QVariant::fromValue(quint64(2))},
        {"data", data}, {"success", true}, {"mutationObserved", false},
        {"error", QString()}};
    QVERIFY(thesaurusDialogResultPayloadValid(readPayload));
    auto malformedPayload = readPayload;
    malformedPayload.insert("mutationObserved", true);
    QVERIFY(!thesaurusDialogResultPayloadValid(malformedPayload));

    ThesaurusWorkerState worker(this);
    worker.ticket = 7;
    worker.intent = 9;
    worker.deadline->start(10000);
    worker.data = data;
    worker.reset();
    QVERIFY(!worker.deadline->isActive());
    QCOMPARE(worker.ticket, quint64(0));
    QVERIFY(worker.data.isEmpty());
    ThesaurusSessionState session(this);
    session.nextTicket = 4;
    session.ticket = 5;
    session.preparedData = data;
    session.blocked = true;
    session.reset();
    QCOMPARE(session.nextTicket, quint64(4));
    QCOMPARE(session.ticket, quint64(0));
    QVERIFY(session.preparedData.isEmpty() && !session.blocked);
  }

  void spellingTransactionStateContract() {
    using namespace lm;

    SpellingSessionState session(this);
    session.nextTicket = 4;
    session.ticket = 5;
    session.contextGeneration = 6;
    session.preparedTicket = 7;
    session.preparedContextGeneration = 6;
    session.preparedData = {{"identity", QByteArray(32, 'x')}};
    session.intent = 8;
    session.preparationTicket = 7;
    session.pendingContextGeneration = 6;
    session.wasDirty = session.wasConfirmedDirty = true;
    session.validatedHistoryBoundary = true;
    session.dirtyReason = QStringLiteral("typing");
    session.error = QStringLiteral("failure");
    session.blocked = true;
    session.deadline->start(10000);
    QVERIFY(session.pending());
    session.resetTransaction();
    QCOMPARE(session.nextTicket, quint64(4));
    QCOMPARE(session.preparedTicket, quint64(7));
    QVERIFY(!session.pending() && !session.deadline->isActive());
    QVERIFY(!session.wasDirty && !session.wasConfirmedDirty &&
            !session.validatedHistoryBoundary && session.dirtyReason.isEmpty());
    session.resetAll();
    QVERIFY(session.preparedData.isEmpty() && !session.preparedTicket &&
            !session.preparedContextGeneration);
    QVERIFY(session.error.isEmpty() && !session.blocked);

    SpellingWorkerState worker(this);
    worker.ticket = 9;
    worker.contextGeneration = 10;
    worker.windowId = 11;
    worker.data = {{"title", QStringLiteral("Spelling")}};
    worker.expectedIdentity = QByteArray(32, 'i');
    worker.expectedSuggestion = QStringLiteral("example");
    worker.expectedSuggestionIndex = 2;
    worker.title = QStringLiteral("Spelling");
    worker.language = QStringLiteral("English (USA)");
    worker.suggestions = {QStringLiteral("example")};
    worker.errorImage = QStringLiteral("data:image/png;base64,AA==");
    worker.changeLabel = QStringLiteral("Change");
    worker.closeLabel = QStringLiteral("Close");
    worker.responseSent = worker.dialogClosed = worker.finishQueued = true;
    worker.mutationStarted = true;
    worker.deadline->start(10000);
    QVERIFY(worker.pending() && worker.dialogReady());
    worker.beginDialogAttempt();
    QVERIFY(worker.pending() && !worker.dialogReady());
    QCOMPARE(worker.expectedSuggestion, QStringLiteral("example"));
    QVERIFY(worker.mutationStarted);
    worker.reset();
    QVERIFY(!worker.pending() && !worker.deadline->isActive());
    QVERIFY(worker.expectedIdentity.isEmpty() &&
            worker.expectedSuggestion.isEmpty());
    QCOMPARE(worker.expectedSuggestionIndex, -1);
    QVERIFY(!worker.mutationStarted && !worker.dialogReady());
  }
  void bookmarkActionsValidation() {
    using namespace lm;
    QVERIFY(bookmarkNameError(QStringLiteral("LM_Bookmark_中文")).isEmpty());
    QVERIFY(bookmarkIdentityError(
                QStringLiteral("Existing /,@; bookmark % 中文"))
                .isEmpty());
    for (const auto &name : {QString(), QStringLiteral("Bad/Name"),
                             QStringLiteral("Bad\\Name"), QStringLiteral("Bad@Name"),
                             QStringLiteral("Bad*Name"), QStringLiteral("Bad?Name"),
                             QStringLiteral("Bad\"Name"), QStringLiteral("Bad,Name"),
                             QStringLiteral("Bad#Name"), QStringLiteral("Bad;Name"),
                             QStringLiteral("Bad\nName")})
      QVERIFY2(!bookmarkNameError(name).isEmpty(), qPrintable(name));
    QVERIFY(!bookmarkNameError(QString(1025, QLatin1Char('a'))).isEmpty());
    for (const auto &identity : {QString(), QStringLiteral("Bad\nIdentity"),
                                 QStringLiteral("Bad\x7fIdentity")})
      QVERIFY2(!bookmarkIdentityError(identity).isEmpty(),
               qPrintable(identity));
    QVERIFY(!bookmarkIdentityError(QString(4097, QLatin1Char('a'))).isEmpty());
    const auto arguments = QJsonDocument::fromJson(
        bookmarkArguments(QStringLiteral("LM_Bookmark_中文"))).object();
    QCOMPARE(arguments.value("Bookmark").toObject().value("type"), QJsonValue("string"));
    QCOMPARE(arguments.value("Bookmark").toObject().value("value"),
             QJsonValue(QStringLiteral("LM_Bookmark_中文")));
    const auto deletionArguments = QJsonDocument::fromJson(
        deleteBookmarkArguments(
            QStringLiteral("Existing /,@; bookmark % 中文")))
                                       .object();
    QCOMPARE(deletionArguments.size(), 1);
    QCOMPARE(deletionArguments.value("Bookmark").toObject().value("type"),
             QJsonValue("string"));
    QCOMPARE(deletionArguments.value("Bookmark").toObject().value("value"),
             QJsonValue(QStringLiteral("Existing /,@; bookmark % 中文")));
    const auto navigationArguments = QJsonDocument::fromJson(
        goToBookmarkArguments(
            QStringLiteral("Existing /,@; bookmark % 中文")))
                                         .object();
    QCOMPARE(navigationArguments.size(), 1);
    QCOMPARE(navigationArguments.value("GotoMark").toObject().value("type"),
             QJsonValue("string"));
    QCOMPARE(navigationArguments.value("GotoMark").toObject().value("value"),
             QJsonValue(QStringLiteral("Existing /,@; bookmark % 中文")));
    QCOMPARE(bookmarkCatalogueCommand(QStringLiteral("space 中文")),
             QByteArray(".uno:Bookmarks?namePrefix=space%20%E4%B8%AD%E6%96%87"));
    QCOMPARE(currentBookmarkCommand(QStringLiteral("space % 中文")),
             QByteArray(".uno:Bookmark?namePrefix=space%20%25%20%E4%B8%AD%E6%96%87"));
    auto catalogue = parseBookmarkCatalogue(
        R"({"bookmarks":[{"name":"LM_Bookmark_中文"},{"name":"other"}]})");
    QVERIFY(catalogue.error.isEmpty());
    QCOMPARE(catalogue.names, QStringList({QStringLiteral("LM_Bookmark_中文"), "other"}));
    for (const auto &payload : {QByteArray(), QByteArray("{}"),
                                QByteArray(R"({"bookmarks":[{}]})"),
                                QByteArray(R"({"bookmarks":"wrong"})"),
                                QByteArray(R"({"bookmarks":[{"name":"same"},{"name":"same"}]})"),
                                QByteArray("{\"bookmarks\":[{\"name\":\"bad\\nidentity\"}]}")})
      QVERIFY(!parseBookmarkCatalogue(payload).error.isEmpty());
    QVERIFY(!parseBookmarkCatalogue(
                 QByteArray(MaximumBookmarkCatalogueBytes + 1, 'x'))
                 .error.isEmpty());

    const QString target = QStringLiteral("LM Exact 中文 %");
    const QStringList before{target, target + QStringLiteral(" extended"),
                             QStringLiteral("LM Other α")};
    auto after = before;
    QVERIFY(after.removeOne(target));
    auto outcome = classifyBookmarkDeletion(before, after, target,
                                             0, 0, 1, 0, false);
    QVERIFY(outcome.deleted);
    QVERIFY(!outcome.unchanged);
    outcome = classifyBookmarkDeletion(before, before, target,
                                        0, 0, 0, 0, true);
    QVERIFY(!outcome.deleted);
    QVERIFY(outcome.unchanged);
    // A deadline snapshot without the native receipt cannot clear the edit
    // intent because the queued command could still execute after timeout.
    outcome = classifyBookmarkDeletion(before, before, target,
                                        0, 0, 0, 0, false);
    QVERIFY(!outcome.deleted);
    QVERIFY(!outcome.unchanged);
    const QVariantMap resultPayload{
        {"intent", QVariant::fromValue(quint64(7))},
        {"name", target},
        {"generation", QVariant::fromValue(quint64(3))},
        {"deleted", true},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(bookmarkDeletionResultPayloadValid(resultPayload));
    auto malformedResult = resultPayload;
    malformedResult.remove("mutationStarted");
    QVERIFY(!bookmarkDeletionResultPayloadValid(malformedResult));

    auto current = parseCurrentBookmark(
        R"({"bookmark":{"name":"Existing /,@; bookmark % 中文"}})");
    QVERIFY(current.error.isEmpty());
    QCOMPARE(current.name,
             QStringLiteral("Existing /,@; bookmark % 中文"));
    current = parseCurrentBookmark(R"({"bookmark":{}})");
    QVERIFY(current.error.isEmpty());
    QVERIFY(current.name.isEmpty());
    for (const auto &payload : {
             QByteArray(), QByteArray("{}"),
             QByteArray(R"({"bookmark":"wrong"})"),
             QByteArray("{\"bookmark\":{\"name\":\"bad\\nidentity\"}}")})
      QVERIFY(!parseCurrentBookmark(payload).error.isEmpty());
    const auto oversizedIdentity = QJsonDocument(QJsonObject{
        {"bookmark", QJsonObject{{"name", QString(4097, QLatin1Char('a'))}}}})
                                       .toJson(QJsonDocument::Compact);
    QVERIFY(!parseCurrentBookmark(oversizedIdentity).error.isEmpty());
  }
  void sectionActionsValidation() {
    using namespace lm;
    const auto name = QStringLiteral("Example Section 中文");
    QVERIFY(sectionNameError(name).isEmpty());
    for (const auto &invalid : {QString(), QStringLiteral(" leading"),
                                QStringLiteral("trailing "),
                                QStringLiteral("line\nbreak")})
      QVERIFY2(!sectionNameError(invalid).isEmpty(), qPrintable(invalid));
    QVERIFY(!sectionNameError(
                 QString(MaximumSectionNameBytes + 1, QLatin1Char('a')))
                 .isEmpty());
    const auto arguments =
        QJsonDocument::fromJson(sectionArguments(name)).object();
    QCOMPARE(arguments.size(), 1);
    QCOMPARE(arguments.value("RegionName").toObject().value("type"),
             QJsonValue("string"));
    QCOMPARE(arguments.value("RegionName").toObject().value("value"),
             QJsonValue(name));
  }
  void bookmarkSessionStateLifecycle() {
    lm::BookmarkSessionState state(this);
    state.insertionPending = true;
    state.insertionIntent = 17;
    state.insertionName = QStringLiteral("Example Bookmark");
    state.insertionDeadline->start(10000);
    QVERIFY(state.matchesInsertion(17, QStringLiteral("Example Bookmark")));
    QVERIFY(!state.matchesInsertion(18, QStringLiteral("Example Bookmark")));
    state.finishInsertion(QStringLiteral("rejected"), true);
    QVERIFY(!state.insertionPending);
    QVERIFY(!state.insertionDeadline->isActive());
    QCOMPARE(state.insertionIntent, quint64(0));
    QVERIFY(state.insertionName.isEmpty());
    QCOMPARE(state.insertionError, QStringLiteral("rejected"));
    QVERIFY(state.insertionBlocked);

    state.deletionIntent = 21;
    state.deletionGeneration = 4;
    state.deletionName = QStringLiteral("Delete Me");
    state.navigationTicket = 31;
    state.navigationGeneration = 4;
    state.navigationName = QStringLiteral("Go Here");
    state.catalogue = {QStringLiteral("Delete Me"), QStringLiteral("Go Here")};
    state.catalogueGeneration = 4;
    QVERIFY(state.matchesDeletion(21, 4, QStringLiteral("Delete Me"), false));
    QVERIFY(!state.matchesDeletion(21, 5, QStringLiteral("Delete Me"), false));
    QVERIFY(state.matchesNavigation(31, 4, QStringLiteral("Go Here")));
    state.failDisconnected(QStringLiteral("helper stopped"));
    QCOMPARE(state.quarantinedDeletionIntent, quint64(21));
    QVERIFY(state.deletionBlocked && state.navigationBlocked);
    QVERIFY(state.catalogue.isEmpty());
    QCOMPARE(state.catalogueGeneration, quint64(0));
    QCOMPARE(state.deletionError, QStringLiteral("helper stopped"));
    QCOMPARE(state.navigationError, QStringLiteral("helper stopped"));
    state.resetAll();
    QCOMPARE(state.quarantinedDeletionIntent, quint64(0));
    QVERIFY(!state.deletionBlocked && !state.navigationBlocked);
  }

  void sectionSessionStateLifecycle() {
    lm::SectionSessionState state(this);
    state.insertionPending = true;
    state.insertionIntent = 41;
    state.insertionName = QStringLiteral("Example Section");
    state.insertionDeadline->start(10000);
    QVERIFY(state.matchesInsertion(41, QStringLiteral("Example Section")));
    state.finishInsertion({}, false);
    QVERIFY(!state.insertionDeadline->isActive());
    QVERIFY(!state.insertionPending && !state.insertionBlocked);

    state.renameIntent = 42;
    state.renameName = QStringLiteral("Renamed Section");
    state.renameDeadline->start(10000);
    state.removalIntent = 43;
    state.removalDeadline->start(10000);
    QVERIFY(state.matchesRename(42));
    QVERIFY(state.matchesRemoval(43));
    state.failDisconnected(QStringLiteral("helper stopped"));
    QVERIFY(!state.renameDeadline->isActive());
    QVERIFY(!state.removalDeadline->isActive());
    QVERIFY(state.insertionBlocked && state.renameBlocked &&
            state.removalBlocked);
    QCOMPARE(state.renameError, QStringLiteral("helper stopped"));
    QCOMPARE(state.removalError, QStringLiteral("helper stopped"));
    state.resetAll();
    QVERIFY(!state.insertionBlocked && !state.renameBlocked &&
            !state.removalBlocked);
  }

  void bookmarkWorkerOutcomeOwnership() {
    lm::BookmarkWorkerState state(this);
    state.pendingName = QStringLiteral("Inserted");
    state.intent = 11;
    state.undoBefore = 4;
    state.paragraphBefore = QByteArrayLiteral("paragraph");
    state.cursorBefore = 3;
    state.selectionBefore = 0;
    auto insertion = state.resolveInsertion(
        {QStringLiteral("Inserted")}, {}, 5,
        QByteArrayLiteral("changed"), 3, 0);
    QVERIFY(insertion.inserted && !insertion.unchanged);
    QVERIFY(insertion.error.isEmpty());
    QCOMPARE(state.intent, quint64(0));

    state.deletionIntent = 12;
    state.deletionName = QStringLiteral("Delete Me");
    state.deletionCatalogueBefore = {QStringLiteral("Delete Me"),
                                     QStringLiteral("Keep Me")};
    state.deletionUndoBefore = 5;
    state.deletionRedoBefore = 0;
    state.deletionReceiptObserved = true;
    auto deletion = state.resolveDeletion(
        {QStringLiteral("Keep Me")}, {}, 6, 0);
    QVERIFY(deletion.deleted && deletion.mutationStarted);
    QVERIFY(!deletion.unchanged && deletion.error.isEmpty());
    QCOMPARE(state.deletionIntent, quint64(0));
  }

  void sectionWorkerOutcomeOwnership() {
    lm::SectionWorkerState state(this);
    state.intent = 21;
    state.actualName = QStringLiteral("Example Section");
    state.receiptSuccess = true;
    state.undoBefore = 2;
    state.redoBefore = 0;
    state.paragraphBefore = QByteArrayLiteral("paragraph");
    state.cursorBefore = 2;
    state.selectionBefore = 0;
    auto insertion = state.resolveInsertion(
        3, 0, QByteArrayLiteral("changed"), 2, 0);
    QVERIFY(insertion.inserted && !insertion.unchanged);
    QVERIFY(insertion.error.isEmpty());

    state.renameIntent = 22;
    state.renameResponseSent = true;
    state.renameDialogClosed = true;
    state.renameUndoBefore = 3;
    state.renameRedoBefore = 0;
    auto rename = state.resolveRename(
        true, 4, 0, QByteArrayLiteral("changed"), 3, 0, {});
    QVERIFY(rename.renamed && !rename.unchanged);
    QVERIFY(rename.error.isEmpty());

    state.removalIntent = 23;
    state.removalRemoveSent = true;
    state.removalEmptyTreeObserved = true;
    state.removalOkSent = true;
    state.removalDialogClosed = true;
    state.removalNativeDisabledObserved = true;
    state.removalUndoBefore = 4;
    state.removalRedoBefore = 0;
    auto removal = state.resolveRemoval(
        true, 5, 0, QByteArrayLiteral("changed"), 4, 0, {});
    QVERIFY(removal.removed && removal.mutationStarted);
    QVERIFY(!removal.unchanged && removal.error.isEmpty());
  }

  void paragraphIndentContractAndStateOwnership() {
    using namespace lm;
    const auto field = [](const char *id, double value, double minimum,
                          double maximum) {
      return QJsonObject{{"id", id}, {"type", "formattedfield"},
                         {"enabled", true}, {"value", value},
                         {"min", minimum}, {"max", maximum}};
    };
    const QJsonArray lineSpacings{"Single", "1.15 Lines", "1.5 Lines",
                                  "Double", "Proportional", "At least",
                                  "Leading", "Fixed"};
    const QStringList tabNames{
        "labelTP_PARA_STD", "labelTP_PARA_ALIGN", "textflow",
        "labelTP_PARA_ASIAN", "labelTP_NUMPARA", "labelTP_TABULATOR",
        "labelTP_DROPCAPS", "labelTP_BORDER", "area", "transparence"};
    const QStringList tabLabels{
        "Indents & Spacing", "Alignment", "Text Flow", "Asian Typography",
        "Outline & List", "Tabs", "Drop Caps", "Borders", "Area",
        "Transparency"};
    QJsonArray tabs;
    for (int index = 0; index < tabNames.size(); ++index)
      tabs.append(QJsonObject{{"id", index + 1}, {"name", tabNames.at(index)},
                              {"text", tabLabels.at(index)}});
    const QJsonObject dialog{
        {"dialogid", "ParagraphPropertiesDialog"}, {"jsontype", "dialog"},
        {"type", "dialog"}, {"id", 73},
        {"responses", QJsonArray{
             QJsonObject{{"id", "ok"}, {"response", 1}},
             QJsonObject{{"id", "cancel"}, {"response", 0}}}},
        {"children", QJsonArray{
             field("spinED_LEFTINDENT", 0.5, -6.94, 22.0),
             field("spinED_RIGHTINDENT", 0.25, -6.94, 22.0),
             field("spinED_FLINEINDENT", -0.2, -6.94, 22.0),
             field("spinED_TOPDIST", 0.0, 0.0, 22.0),
             field("spinED_BOTTOMDIST", 0.0, 0.0, 22.0),
             QJsonObject{{"id", "comboLB_LINEDIST"}, {"type", "listbox"},
                         {"enabled", true}, {"entries", lineSpacings},
                         {"selectedEntries", QJsonArray{"0"}}},
             QJsonObject{{"id", "radioBTN_LEFTALIGN"},
                         {"type", "radiobutton"}, {"text", "~Left/Top"},
                         {"enabled", true}, {"checked", true}},
             QJsonObject{{"id", "radioBTN_RIGHTALIGN"},
                         {"type", "radiobutton"}, {"text", "Righ~t/Bottom"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "radioBTN_CENTERALIGN"},
                         {"type", "radiobutton"}, {"text", "~Center"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "radioBTN_JUSTIFYALIGN"},
                         {"type", "radiobutton"}, {"text", "~Justified"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "LabelHyphenation"},
                         {"type", "fixedtext"}, {"text", "Hyphenation"},
                         {"enabled", true}},
             QJsonObject{{"id", "checkAuto"}, {"type", "checkbox"},
                         {"text", "A~utomatically"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "label3"}, {"type", "fixedtext"},
                         {"text", "Breaks"}, {"enabled", true}},
             QJsonObject{{"id", "checkInsert"}, {"type", "checkbox"},
                         {"text", "~Insert"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "labelType"}, {"type", "fixedtext"},
                         {"text", "~Type:"}, {"enabled", false},
                         {"labelFor", "comboBreakType"}},
             QJsonObject{{"id", "comboBreakType"}, {"type", "listbox"},
                         {"enabled", false},
                         {"entries", QJsonArray{"Page", "Column"}},
                         {"selectedEntries", QJsonArray{"0"}}},
             QJsonObject{{"id", "labelPosition"}, {"type", "fixedtext"},
                         {"text", "Position:"}, {"enabled", false},
                         {"labelFor", "comboBreakPosition"}},
             QJsonObject{{"id", "comboBreakPosition"}, {"type", "listbox"},
                         {"enabled", false},
                         {"entries", QJsonArray{"Before", "After"}},
                         {"selectedEntries", QJsonArray{"0"}}},
             QJsonObject{{"id", "labelOptions"}, {"type", "fixedtext"},
                         {"text", "Split Options"}, {"enabled", true}},
             QJsonObject{{"id", "checkSplitPara"}, {"type", "checkbox"},
                         {"text", "~Allow to split paragraph"},
                         {"enabled", true}, {"checked", true}},
             QJsonObject{{"id", "checkKeepPara"}, {"type", "checkbox"},
                         {"text", "~Keep with next paragraph"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "checkOrphan"}, {"type", "checkbox"},
                         {"text", "No split at ~beginning of paragraph"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "checkWidow"}, {"type", "checkbox"},
                         {"text", "No split at ~end of paragraph"},
                         {"enabled", true}, {"checked", false}},
             QJsonObject{{"id", "tabcontrol"}, {"type", "tabcontrol"},
                         {"selected", 1}, {"tabs", tabs}}}}};
    QString error;
    const auto values = paragraphIndentDialogData(dialog, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(paragraphIndentDataValid(values));
    QCOMPARE(values.value("unit"), QVariant(QStringLiteral("in")));
    QCOMPARE(values.value("beforeText").toDouble(), 0.5);
    QCOMPARE(values.value("afterText").toDouble(), 0.25);
    QCOMPARE(values.value("firstLine").toDouble(), -0.2);
    QCOMPARE(values.value("aboveParagraph").toDouble(), 0.0);
    QCOMPARE(values.value("belowParagraph").toDouble(), 0.0);
    QCOMPARE(values.value("lineSpacing").toString(), QString("Single"));
    QCOMPARE(values.value("lineSpacingIndex").toInt(), 0);
    QCOMPARE(values.value("alignmentLabels").toStringList(),
             QStringList({"~Left/Top", "Righ~t/Bottom", "~Center",
                          "~Justified"}));
    QCOMPARE(values.value("alignmentIndex").toInt(), 0);
    QCOMPARE(values.value("hyphenationSectionLabel").toString(),
             QString("Hyphenation"));
    QCOMPARE(values.value("hyphenateAutomaticallyLabel").toString(),
             QString("A~utomatically"));
    QVERIFY(!values.value("hyphenateAutomatically").toBool());
    QCOMPARE(values.value("breakSectionLabel").toString(),
             QString("Breaks"));
    QCOMPARE(values.value("breakInsertLabel").toString(),
             QString("~Insert"));
    QVERIFY(!values.value("breakEnabled").toBool());
    QCOMPARE(values.value("breakTypeLabel").toString(), QString("~Type:"));
    QCOMPARE(values.value("breakTypes").toStringList(),
             QStringList({"Page", "Column"}));
    QCOMPARE(values.value("breakTypeIndex").toInt(), 0);
    QCOMPARE(values.value("breakPositionLabel").toString(),
             QString("Position:"));
    QCOMPARE(values.value("breakPositions").toStringList(),
             QStringList({"Before", "After"}));
    QCOMPARE(values.value("breakPositionIndex").toInt(), 0);
    QCOMPARE(values.value("textFlowSectionLabel").toString(),
             QString("Split Options"));
    QCOMPARE(values.value("textFlowLabels").toStringList(),
             QStringList({"~Allow to split paragraph",
                          "~Keep with next paragraph",
                          "No split at ~beginning of paragraph",
                          "No split at ~end of paragraph"}));
    QVERIFY(values.value("allowSplitParagraph").toBool());
    QVERIFY(!values.value("keepWithNextParagraph").toBool());
    QVERIFY(!values.value("orphanControl").toBool());
    QVERIFY(!values.value("widowControl").toBool());
    QCOMPARE(values.value("tabLabels").toStringList(), tabLabels);

    auto tabPage = QJsonObject{
        {"id", "ParagraphTabsPage"},
        {"children", QJsonArray{
            QJsonObject{{"id", "label1"}, {"type", "fixedtext"},
                        {"text", "Position"}},
            QJsonObject{{"id", "ED_TABPOS"}, {"type", "edit"},
                        {"enabled", true}},
            QJsonObject{{"id", "SP_TABPOS"}, {"type", "formattedfield"},
                        {"min", -22.05}, {"max", 22.05}, {"text", "2.00″"}},
            QJsonObject{
                {"id", "LB_TABPOS"}, {"type", "treelistbox"}, {"enabled", true},
                {"entries", QJsonArray{QJsonObject{
                     {"row", 0}, {"text", "2.00″"},
                     {"columns", QJsonArray{QJsonObject{{"text", "2.00″"}}}}}}}},
            QJsonObject{{"id", "radiobuttonST_LEFTTAB_ASIAN"},
                        {"type", "radiobutton"}, {"enabled", true},
                        {"checked", true}},
            QJsonObject{{"id", "radiobuttonBTN_FILLCHAR_NO"},
                        {"type", "radiobutton"}, {"enabled", true},
                        {"checked", true}}}}};
    auto tabDialog = dialog;
    auto children = dialog.value("children").toArray();
    children.append(tabPage);
    tabDialog.insert("children", children);
    const auto tabValues = paragraphIndentDialogData(tabDialog, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QCOMPARE(tabValues.value("tabStops").toMap().value("positions").toList(),
             QVariantList{200});
    const auto withTab = paragraphWithAddedTabStop(tabValues, 125);
    QCOMPARE(withTab.value("tabStops").toMap().value("positions").toList(),
             (QVariantList{125, 200}));
    QVERIFY(paragraphWithAddedTabStop(tabValues, 200).isEmpty());
    QVERIFY(paragraphWithAddedTabStop(tabValues, 2206).isEmpty());
    QVERIFY(paragraphWithAddedTabStop(values, 125).isEmpty());
    QVERIFY(paragraphIndentValuesEqual(withTab, tabValues));
    QVERIFY(!paragraphIndentValuesEqual(withTab, tabValues, true));
    const auto tabActions = paragraphIndentDialogActions(tabValues, withTab);
    QCOMPARE(tabActions.size(), 2);
    QCOMPARE(QJsonDocument::fromJson(tabActions.at(0)).object(),
             (QJsonObject{{"id", "tabcontrol"}, {"type", "tabcontrol"},
                          {"cmd", "selecttab"}, {"data", "5"}}));
    QCOMPARE(QJsonDocument::fromJson(tabActions.at(1)).object(),
             (QJsonObject{{"id", "ED_TABPOS"}, {"type", "edit"},
                          {"cmd", "change"}, {"data", "1.25″"}}));
    auto changedIndent = withTab;
    changedIndent.insert("beforeText", 0.75);
    QVERIFY(paragraphIndentDialogActions(tabValues, changedIndent).isEmpty());
    auto metricControls = tabPage.value("children").toArray();
    auto metricRange = metricControls.at(2).toObject();
    metricRange.insert("max", 56.0);
    metricRange.insert("text", "0.00 cm");
    metricControls.replace(2, metricRange);
    auto emptyList = metricControls.at(3).toObject();
    emptyList.insert("entries", QJsonArray{});
    metricControls.replace(3, emptyList);
    auto metricPage = tabPage;
    metricPage.insert("children", metricControls);
    children.replace(children.size() - 1, metricPage);
    tabDialog.insert("children", children);
    QCOMPARE(paragraphIndentDialogData(tabDialog, &error), values);
    QVERIFY(error.isEmpty());

    auto unsupportedControls = tabPage.value("children").toArray();
    auto fill = unsupportedControls.last().toObject();
    fill.insert("checked", false);
    unsupportedControls.replace(unsupportedControls.size() - 1, fill);
    tabPage.insert("children", unsupportedControls);
    children.replace(children.size() - 1, tabPage);
    tabDialog.insert("children", children);
    QCOMPARE(paragraphIndentDialogData(tabDialog, &error), values);
    QVERIFY(error.isEmpty());

    auto target = values;
    target.insert("beforeText", 0.75);
    target.insert("aboveParagraph", 0.08);
    target.insert("belowParagraph", 0.12);
    target.insert("lineSpacing", "Double");
    target.insert("lineSpacingIndex", 3);
    QVERIFY(!paragraphIndentValuesEqual(values, target));
    QVERIFY(paragraphIndentCataloguesEqual(values, target));
    const auto actions = paragraphIndentDialogActions(values, target);
    QCOMPARE(actions.size(), 4);
    const auto beforeAction = QJsonDocument::fromJson(actions.at(0)).object();
    QCOMPARE(beforeAction.value("id"), QJsonValue("spinED_LEFTINDENT"));
    QCOMPARE(beforeAction.value("type"), QJsonValue("spinfield"));
    QCOMPARE(beforeAction.value("cmd"), QJsonValue("change"));
    QCOMPARE(beforeAction.value("data"), QJsonValue(QString::fromUtf8("0.75″")));
    const auto lineAction = QJsonDocument::fromJson(actions.at(3)).object();
    QCOMPARE(lineAction.value("id"), QJsonValue("comboLB_LINEDIST"));
    QCOMPARE(lineAction.value("type"), QJsonValue("combobox"));
    QCOMPARE(lineAction.value("data"), QJsonValue("3;Double"));

    auto alignmentTarget = values;
    alignmentTarget.insert("alignmentIndex", 2);
    const auto alignmentActions =
        paragraphIndentDialogActions(values, alignmentTarget);
    QCOMPARE(alignmentActions.size(), 2);
    const auto tabAction =
        QJsonDocument::fromJson(alignmentActions.at(0)).object();
    QCOMPARE(tabAction.value("id"), QJsonValue("tabcontrol"));
    QCOMPARE(tabAction.value("type"), QJsonValue("tabcontrol"));
    QCOMPARE(tabAction.value("cmd"), QJsonValue("selecttab"));
    QCOMPARE(tabAction.value("data"), QJsonValue("1"));
    const auto alignmentAction =
        QJsonDocument::fromJson(alignmentActions.at(1)).object();
    QCOMPARE(alignmentAction.value("id"),
             QJsonValue("radioBTN_CENTERALIGN"));
    QCOMPARE(alignmentAction.value("type"), QJsonValue("radiobutton"));
    QCOMPARE(alignmentAction.value("cmd"), QJsonValue("change"));
    QCOMPARE(alignmentAction.value("data"), QJsonValue("true"));

    auto breakTarget = values;
    breakTarget.insert("breakEnabled", true);
    breakTarget.insert("breakTypeIndex", 1);
    breakTarget.insert("breakPositionIndex", 1);
    const auto breakActions =
        paragraphIndentDialogActions(values, breakTarget);
    QCOMPARE(breakActions.size(), 4);
    const QStringList breakIds{"tabcontrol", "checkInsert",
                               "comboBreakType", "comboBreakPosition"};
    const QStringList breakTypes{"tabcontrol", "checkbox",
                                 "combobox", "combobox"};
    const QStringList breakCommands{"selecttab", "change",
                                    "selected", "selected"};
    const QStringList breakValues{"2", "true", "1;Column", "1;After"};
    for (int index = 0; index < breakActions.size(); ++index) {
      const auto breakAction =
          QJsonDocument::fromJson(breakActions.at(index)).object();
      QCOMPARE(breakAction.value("id"), QJsonValue(breakIds.at(index)));
      QCOMPARE(breakAction.value("type"), QJsonValue(breakTypes.at(index)));
      QCOMPARE(breakAction.value("cmd"),
               QJsonValue(breakCommands.at(index)));
      QCOMPARE(breakAction.value("data"), QJsonValue(breakValues.at(index)));
    }
    auto breakDisabled = breakTarget;
    breakDisabled.insert("breakEnabled", false);
    const auto disableBreakActions =
        paragraphIndentDialogActions(breakTarget, breakDisabled);
    QCOMPARE(disableBreakActions.size(), 2);
    const auto disableBreak =
        QJsonDocument::fromJson(disableBreakActions.at(1)).object();
    QCOMPARE(disableBreak.value("id"), QJsonValue("checkInsert"));
    QCOMPARE(disableBreak.value("type"), QJsonValue("checkbox"));
    QCOMPARE(disableBreak.value("cmd"), QJsonValue("change"));
    QCOMPARE(disableBreak.value("data"), QJsonValue("false"));

    auto textFlowTarget = values;
    textFlowTarget.insert("hyphenateAutomatically", true);
    textFlowTarget.insert("allowSplitParagraph", false);
    textFlowTarget.insert("keepWithNextParagraph", true);
    textFlowTarget.insert("orphanControl", true);
    textFlowTarget.insert("widowControl", true);
    const auto textFlowActions =
        paragraphIndentDialogActions(values, textFlowTarget);
    QCOMPARE(textFlowActions.size(), 6);
    const auto textFlowTabAction =
        QJsonDocument::fromJson(textFlowActions.at(0)).object();
    QCOMPARE(textFlowTabAction.value("id"), QJsonValue("tabcontrol"));
    QCOMPARE(textFlowTabAction.value("type"), QJsonValue("tabcontrol"));
    QCOMPARE(textFlowTabAction.value("cmd"), QJsonValue("selecttab"));
    QCOMPARE(textFlowTabAction.value("data"), QJsonValue("2"));
    const QStringList textFlowIds{
        "checkAuto", "checkKeepPara", "checkOrphan", "checkWidow",
        "checkSplitPara"};
    const QStringList textFlowValues{
        "true", "true", "true", "true", "false"};
    for (int index = 0; index < textFlowIds.size(); ++index) {
      const auto textFlowAction =
          QJsonDocument::fromJson(textFlowActions.at(index + 1)).object();
      QCOMPARE(textFlowAction.value("id"),
               QJsonValue(textFlowIds.at(index)));
      QCOMPARE(textFlowAction.value("type"), QJsonValue("checkbox"));
      QCOMPARE(textFlowAction.value("cmd"), QJsonValue("change"));
      QCOMPARE(textFlowAction.value("data"),
               QJsonValue(textFlowValues.at(index)));
    }

    auto disabledDependents = dialog;
    // Native readback keeps the dependent checkboxes and their checked state,
    // but marks them disabled after paragraph splitting is turned off.
    const auto disableControl = [&](QJsonValue value,
                                    const auto &self) -> QJsonValue {
      if (value.isObject()) {
        auto object = value.toObject();
        if (object.value("id") == "checkOrphan" ||
            object.value("id") == "checkWidow")
          object.insert("enabled", false);
        for (auto it = object.begin(); it != object.end(); ++it)
          *it = self(*it, self);
        return object;
      }
      if (value.isArray()) {
        auto array = value.toArray();
        for (int index = 0; index < array.size(); ++index)
          array[index] = self(array.at(index), self);
        return array;
      }
      return value;
    };
    disabledDependents = disableControl(disabledDependents, disableControl)
                             .toObject();
    QVERIFY(!paragraphIndentDialogData(disabledDependents, &error).isEmpty());

    auto invalidDialog = dialog;
    invalidDialog.insert("dialogid", "ForeignDialog");
    QVERIFY(paragraphIndentDialogData(invalidDialog, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    auto outOfRange = target;
    outOfRange.insert("beforeText", 50.0);
    QVERIFY(!paragraphIndentDataValid(outOfRange));
    QVERIFY(paragraphIndentDialogActions(values, outOfRange).isEmpty());
    auto unsupportedAdvanced = values;
    unsupportedAdvanced.insert("lineSpacing", "Fixed");
    unsupportedAdvanced.insert("lineSpacingIndex", 7);
    QVERIFY(paragraphIndentDataValid(unsupportedAdvanced));
    QVERIFY(paragraphIndentDialogActions(values, unsupportedAdvanced).isEmpty());

    const QVariantMap preparedPayload{
        {"ticket", QVariant::fromValue(quint64(9))},
        {"generation", QVariant::fromValue(quint64(4))}, {"data", values},
        {"success", true}, {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(paragraphIndentsResultPayloadValid(preparedPayload));
    auto malformedPrepared = preparedPayload;
    malformedPrepared.insert("mutationObserved", 0);
    QVERIFY(!paragraphIndentsResultPayloadValid(malformedPrepared));
    const QVariantMap updatedPayload{
        {"intent", QVariant::fromValue(quint64(10))},
        {"generation", QVariant::fromValue(quint64(4))}, {"data", target},
        {"updated", true}, {"unchanged", false},
        {"mutationStarted", true}, {"error", QString()}};
    QVERIFY(paragraphIndentsUpdateResultPayloadValid(updatedPayload));
    auto contradictoryUpdate = updatedPayload;
    contradictoryUpdate.insert("unchanged", true);
    QVERIFY(!paragraphIndentsUpdateResultPayloadValid(contradictoryUpdate));

    ParagraphIndentSessionState sessionState(this);
    sessionState.nextTicket = 5;
    sessionState.ticket = 5;
    sessionState.contextGeneration = 4;
    sessionState.preparedTicket = 5;
    sessionState.preparedContextGeneration = 4;
    sessionState.preparedData = values;
    sessionState.intent = 11;
    sessionState.preparationTicket = 5;
    sessionState.targetData = target;
    sessionState.blocked = true;
    sessionState.deadline->start(10000);
    sessionState.reset();
    QCOMPARE(sessionState.nextTicket, quint64(5));
    QVERIFY(!sessionState.deadline->isActive());
    QVERIFY(!sessionState.ticket && !sessionState.intent);
    QVERIFY(sessionState.preparedData.isEmpty() &&
            sessionState.targetData.isEmpty());
    QVERIFY(!sessionState.blocked && sessionState.error.isEmpty());

    ParagraphIndentWorkerState workerState(this);
    workerState.ticket = 8;
    workerState.intent = 12;
    workerState.data = values;
    workerState.target = target;
    workerState.actions = actions;
    workerState.actionIndex = 2;
    workerState.phase = ParagraphIndentWorkerState::Phase::Mutate;
    workerState.mutationStarted = true;
    workerState.deadline->start(10000);
    workerState.reset();
    QVERIFY(!workerState.ticket && !workerState.intent);
    QVERIFY(workerState.data.isEmpty() && workerState.target.isEmpty());
    QVERIFY(workerState.actions.isEmpty() && !workerState.actionIndex &&
            workerState.phase == ParagraphIndentWorkerState::Phase::None);
    QVERIFY(!workerState.mutationStarted &&
            !workerState.deadline->isActive());
  }

  void pageColumnsContractAndStateOwnership() {
    using namespace lm;
    const QJsonObject dialog{
        {"dialogid", "ColumnDialog"},
        {"jsontype", "dialog"},
        {"type", "dialog"},
        {"id", 42},
        {"responses",
         QJsonArray{QJsonObject{{"id", "ok"}, {"response", 1}},
                    QJsonObject{{"id", "cancel"}, {"response", 0}}}},
        {"children",
         QJsonArray{
             QJsonObject{{"id", "colsnf"}, {"type", "formattedfield"},
                         {"enabled", true}, {"value", 1}, {"min", 1},
                         {"max", 51}},
             QJsonObject{{"id", "applytolb"}, {"type", "listbox"},
                         {"enabled", true},
                         {"entries", QJsonArray{"Default Page Style"}},
                         {"selectedEntries", QJsonArray{"0"}}},
             QJsonObject{{"id", "autowidth"}, {"type", "checkbox"},
                         {"enabled", true}, {"checked", true}}}}};

    QString error;
    const auto values = pageColumnsDialogData(dialog, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(pageColumnsDataValid(values));
    QCOMPARE(values.value("count").toInt(), 1);
    QCOMPARE(values.value("minimum").toInt(), 1);
    QCOMPARE(values.value("maximum").toInt(), 51);
    QCOMPARE(values.value("applyLabel").toString(),
             QString("Default Page Style"));
    QVERIFY(values.value("automaticWidth").toBool());

    auto target = values;
    target.insert("count", 2);
    QVERIFY(pageColumnsDataValid(target));
    QVERIFY(!pageColumnsValuesEqual(values, target));
    auto nativeRangeDrift = target;
    nativeRangeDrift.insert("maximum", 32);
    QVERIFY(pageColumnsValuesEqual(target, nativeRangeDrift));
    QCOMPARE(QJsonDocument::fromJson(pageColumnsDialogAction(2))
                 .object().value("id"),
             QJsonValue("colsnf"));
    QCOMPARE(QJsonDocument::fromJson(pageColumnsDialogAction(3))
                 .object().value("data"),
             QJsonValue("3"));
    QVERIFY(pageColumnsDialogAction(0).isEmpty());
    QVERIFY(pageColumnsDialogAction(4).isEmpty());

    auto selectedText = dialog;
    auto children = selectedText.value("children").toArray();
    auto apply = children.at(1).toObject();
    apply.insert("entries", QJsonArray{"Selection", "Current Page Style"});
    apply.insert("selectedEntries", QJsonArray{"0"});
    children.replace(1, apply);
    selectedText.insert("children", children);
    QVERIFY(pageColumnsDialogData(selectedText, &error).isEmpty());
    QVERIFY(!error.isEmpty());

    auto manualWidths = dialog;
    children = manualWidths.value("children").toArray();
    auto automatic = children.at(2).toObject();
    automatic.insert("checked", false);
    children.replace(2, automatic);
    manualWidths.insert("children", children);
    QVERIFY(pageColumnsDialogData(manualWidths, &error).isEmpty());

    auto foreign = dialog;
    foreign.insert("dialogid", "ForeignDialog");
    QVERIFY(pageColumnsDialogData(foreign, &error).isEmpty());
    auto malformed = values;
    malformed.insert("automaticWidth", false);
    QVERIFY(!pageColumnsDataValid(malformed));

    const QVariantMap preparedPayload{
        {"ticket", QVariant::fromValue(quint64(9))},
        {"generation", QVariant::fromValue(quint64(4))}, {"data", values},
        {"success", true}, {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(pageColumnsResultPayloadValid(preparedPayload));
    auto malformedPrepared = preparedPayload;
    malformedPrepared.insert("mutationObserved", 0);
    QVERIFY(!pageColumnsResultPayloadValid(malformedPrepared));
    const QVariantMap updatedPayload{
        {"intent", QVariant::fromValue(quint64(10))},
        {"generation", QVariant::fromValue(quint64(4))}, {"data", target},
        {"updated", true}, {"unchanged", false},
        {"mutationStarted", true}, {"error", QString()}};
    QVERIFY(pageColumnsUpdateResultPayloadValid(updatedPayload));
    auto contradictory = updatedPayload;
    contradictory.insert("unchanged", true);
    QVERIFY(!pageColumnsUpdateResultPayloadValid(contradictory));

    PageColumnsWorkerState worker(this);
    worker.ticket = 9;
    worker.intent = 10;
    worker.contextGeneration = 4;
    worker.windowId = 42;
    worker.data = values;
    worker.expected = values;
    worker.target = target;
    worker.mutationStarted = worker.responseSent = true;
    worker.dialogClosed = worker.finishQueued = true;
    worker.phase = PageColumnsWorkerState::Phase::Readback;
    worker.deadline->start(10000);
    worker.reset();
    QCOMPARE(worker.ticket, quint64(0));
    QCOMPARE(worker.intent, quint64(0));
    QCOMPARE(worker.phase, PageColumnsWorkerState::Phase::None);
    QVERIFY(worker.data.isEmpty() && worker.expected.isEmpty() &&
            worker.target.isEmpty() && !worker.deadline->isActive());

    PageColumnsSessionState session(this);
    session.nextTicket = session.ticket = 7;
    session.contextGeneration = 4;
    session.preparedTicket = 7;
    session.preparedContextGeneration = 4;
    session.preparedData = values;
    session.intent = 11;
    session.preparationTicket = 7;
    session.targetData = target;
    session.blocked = true;
    session.deadline->start(10000);
    session.reset();
    QCOMPARE(session.nextTicket, quint64(7));
    QCOMPARE(session.ticket, quint64(0));
    QCOMPARE(session.intent, quint64(0));
    QVERIFY(session.preparedData.isEmpty() && session.targetData.isEmpty() &&
            !session.blocked && !session.deadline->isActive());
  }

  void characterFormatContractAndStateOwnership() {
    using namespace lm;
    const auto edit = [](const QString &id, const QString &text) {
      return QJsonObject{{"id", id}, {"type", "edit"},
                         {"enabled", true}, {"text", text}};
    };
    const auto combo = [](const QString &id, const QString &text,
                          const QJsonArray &entries, int selected) {
      return QJsonObject{{"id", id}, {"type", "combobox"},
                         {"enabled", true}, {"text", text},
                         {"entries", entries},
                         {"selectedEntries",
                          QJsonArray{QString::number(selected)}}};
    };
    const auto list = [](const QString &id, const QJsonArray &entries,
                         int selected) {
      return QJsonObject{
          {"id", id},
          {"type", "listbox"},
          {"enabled", true},
          {"entries", entries},
          {"selectedEntries", QJsonArray{QString::number(selected)}}};
    };
    const auto tree = [](const QString &id, const QStringList &texts,
                         int selected, bool enabled) {
      QJsonArray entries;
      for (int row = 0; row < texts.size(); ++row) {
        QJsonObject entry{{"row", row}, {"text", texts.at(row)}};
        if (row == selected)
          entry.insert("selected", true);
        entries.append(entry);
      }
      return QJsonObject{{"id", id},
                         {"type", "treelistbox"},
                         {"enabled", enabled},
                         {"entries", entries}};
    };
    const auto check = [](const QString &id, const QString &label, bool checked,
                          bool enabled = true) {
      return QJsonObject{{"id", id},
                         {"type", "checkbox"},
                         {"enabled", enabled},
                         {"checked", checked},
                         {"aria", QJsonObject{{"label", label}}}};
    };
    const auto radio = [](const QString &id, const QString &label,
                          bool checked) {
      return QJsonObject{{"id", id},
                         {"type", "radiobutton"},
                         {"enabled", true},
                         {"checked", checked},
                         {"aria", QJsonObject{{"label", label}}}};
    };
    const auto formatted = [](const QString &id, const QString &text) {
      return QJsonObject{{"id", id},
                         {"type", "formattedfield"},
                         {"enabled", true},
                         {"text", text}};
    };
    const auto label = [](const QString &id, const QString &text) {
      return QJsonObject{
          {"id", id}, {"type", "fixedtext"}, {"enabled", true}, {"text", text}};
    };
    const QJsonObject dialog{
        {"id", 19},
        {"dialogid", "CharacterPropertiesDialog"},
        {"jsontype", "dialog"},
        {"type", "dialog"},
        {"responses",
         QJsonArray{QJsonObject{{"id", "ok"}, {"response", 1}},
                    QJsonObject{{"id", "cancel"}, {"response", 0}}}},
        {"children",
         QJsonArray{
             edit("edWestFontName", "Liberation Serif"),
             QJsonObject{
                 {"id", "trWestFontName"},
                 {"type", "treelistbox"},
                 {"enabled", true},
                 {"entries",
                  QJsonArray{
                      QJsonObject{{"row", 0}, {"text", "Liberation Mono"}},
                      QJsonObject{{"row", 1}, {"text", "Liberation Serif"}}}}},
             combo("cbWestStyle", "Regular", QJsonArray{"Regular", "Bold"}, 0),
             combo("cbWestSize", "12 pt", QJsonArray{"10 pt", "12 pt", "14 pt"},
                   1),
             QJsonObject{
                 {"id", "tabcontrol"},
                 {"selected", 1},
                 {"tabs",
                  QJsonArray{QJsonObject{
                                 {"id", 1}, {"name", "font"}, {"text", "Font"}},
                             QJsonObject{{"id", 2},
                                         {"name", "fonteffects"},
                                         {"text", "Font Effects"}},
                             QJsonObject{{"id", 3},
                                         {"name", "position"},
                                         {"text", "Position"}},
                             QJsonObject{{"id", 4},
                                         {"name", "asianlayout"},
                                         {"text", "Asian Layout"}},
                             QJsonObject{{"id", 5},
                                         {"name", "background"},
                                         {"text", "Highlighting"}},
                             QJsonObject{{"id", 6},
                                         {"name", "borders"},
                                         {"text", "Borders"}}}}},
             label("effectsft", "~Case:"),
             list("effectslb", QJsonArray{"(Without)", "UPPERCASE"}, 0),
             label("reliefft", "R~elief:"),
             list("relieflb", QJsonArray{"(Without)", "Embossed"}, 0),
             check("outlinecb", "Outline", false),
             check("shadowcb", "Shadow", false),
             check("hiddencb", "Hidden", false),
             label("label3", "O~verlining:"),
             list("overlinelb", QJsonArray{"(Without)", "Single"}, 0),
             label("label4", "Stri~kethrough:"),
             list("strikeoutlb", QJsonArray{"(Without)", "Single"}, 0),
             label("label5", "~Underlining:"),
             list("underlinelb", QJsonArray{"(Without)", "Single"}, 0),
             check("individualwordscb", "Individual words", false, false),
             label("label20", "Position"),
             radio("normal", "Normal", true),
             radio("superscript", "Superscript", false),
             radio("subscript", "Subscript", false),
             label("raiselower", "Raise/lower by:"),
             label("relativefontsize", "Relative font size:"),
             label("rotateandscale", "Rotation / Scaling"),
             radio("0deg", "0 degrees", true),
             radio("90deg", "90 degrees", false),
             radio("270deg", "270 degrees", false),
             label("label24", "Scale width:"),
             formatted("scalewidthsb", "100%"),
             check("fittoline", "Fit to line", false, false),
             label("label22", "Spacing"),
             label("label7", "Character spacing:"),
             formatted("kerningsb", "0.0 pt"),
             check("pairkerning", "Pair kerning", false),
             label("label23", "Hyphenation"),
             check("nohyphenation", "Exclude from hyphenation", false),
             label("label2", "Double-lined"),
             check("twolines", "Write in double lines", false),
             label("label28", "Enclosing Characters"),
             label("label29", "Initial character"),
             label("label30", "Final character"),
             tree("startbracket",
                  {"(None)", "(", "[", "<", "{", "Other Characters..."},
                  -1, false),
             tree("endbracket",
                  {"(None)", ")", "]", ">", "}", "Other Characters..."},
                  -1, false)}}};
    QString error;
    const auto values = characterFormatDialogData(dialog, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(characterFormatDataValid(values));
    QCOMPARE(values.value("fontName").toString(),
             QStringLiteral("Liberation Serif"));
    QCOMPARE(values.value("fontNameIndex").toInt(), 1);
    QCOMPARE(values.value("fontStyleIndex").toInt(), 0);
    QCOMPARE(values.value("fontSizeIndex").toInt(), 1);
    QCOMPARE(values.value("strikeoutIndex").toInt(), 0);
    QCOMPARE(values.value("tabLabels").toStringList().size(), 6);
    QCOMPARE(values.value("effectLabels").toStringList().at(6),
             QStringLiteral("Strikethrough:"));
    QCOMPARE(values.value("positionModeIndex").toInt(), 0);
    QCOMPARE(values.value("rotationIndex").toInt(), 0);
    QCOMPARE(values.value("positionLabels").toStringList().at(10),
             QStringLiteral("Exclude from hyphenation"));
    QVERIFY(!values.value("twoLines").toBool());
    QCOMPARE(values.value("startBracketIndex").toInt(), -1);
    QCOMPARE(values.value("endBracketIndex").toInt(), -1);
    QCOMPARE(values.value("asianLabels").toStringList().at(5),
             QStringLiteral("Other Characters..."));
    auto customSizeDialog = dialog;
    auto customSizeChildren = customSizeDialog.value("children").toArray();
    auto customSize = customSizeChildren.at(3).toObject();
    QCOMPARE(customSize.value("id"), QJsonValue("cbWestSize"));
    customSize.insert("text", "18.5 pt");
    customSize.insert("selectedEntries", QJsonArray{});
    customSizeChildren.replace(3, customSize);
    customSizeDialog.insert("children", customSizeChildren);
    const auto customValues = characterFormatDialogData(customSizeDialog, &error);
    QVERIFY2(error.isEmpty(), qPrintable(error));
    QVERIFY(characterFormatDataValid(customValues));
    QCOMPARE(customValues.value("fontSize").toString(), QString("18.5 pt"));
    QCOMPARE(customValues.value("fontSizeIndex").toInt(), -1);
    QVERIFY(characterFormatCataloguesEqual(values, customValues));
    QVERIFY(!characterFormatValuesEqual(values, customValues));
    const auto sizeActions = characterFormatDialogActions(values, customValues);
    QCOMPARE(sizeActions.size(), 2);
    const QJsonObject expectedFontPageAction{{"id", "tabcontrol"},
                                            {"type", "tabcontrol"},
                                            {"cmd", "selecttab"},
                                            {"data", "0"}};
    QCOMPARE(QJsonDocument::fromJson(sizeActions.first()).object(),
             expectedFontPageAction);
    const QJsonObject expectedSizeAction{{"id", "cbWestSize"},
                                        {"type", "combobox"},
                                        {"cmd", "change"},
                                        {"data", "18.5 pt"}};
    QCOMPARE(QJsonDocument::fromJson(sizeActions.last()).object(),
             expectedSizeAction);
    for (const auto &text : {QStringLiteral("1 pt"), QStringLiteral("1000 pt"),
                             QStringLiteral("18.5 invalid")}) {
      auto rejectedSize = customValues;
      rejectedSize.insert("fontSize", text);
      QVERIFY(!characterFormatDataValid(rejectedSize));
      QVERIFY(characterFormatDialogActions(values, rejectedSize).isEmpty());
    }
    auto inconsistentSize = customValues;
    inconsistentSize.insert("fontSizeIndex", 1);
    QVERIFY(!characterFormatDataValid(inconsistentSize));
    QVERIFY(characterFormatDialogActions(values, inconsistentSize).isEmpty());
    auto customStyleTarget = customValues;
    customStyleTarget.insert("fontStyle", "Bold");
    customStyleTarget.insert("fontStyleIndex", 1);
    const auto customActions =
        characterFormatDialogActions(customValues, customStyleTarget);
    QCOMPARE(customActions.size(), 1);
    QCOMPARE(QJsonDocument::fromJson(customActions.first()).object().value("id"),
             QJsonValue("cbWestStyle"));
    const auto combinedActions = characterFormatDialogActions(values, customStyleTarget);
    QCOMPARE(combinedActions.size(), 3);
    QCOMPARE(QJsonDocument::fromJson(combinedActions.first()).object(),
             expectedFontPageAction);
    QCOMPARE(QJsonDocument::fromJson(combinedActions[1]).object(),
             QJsonDocument::fromJson(customActions.first()).object());
    QCOMPARE(QJsonDocument::fromJson(combinedActions.last()).object(),
             expectedSizeAction);

    customSize.insert("selectedEntries", QJsonArray{"1"});
    customSizeChildren.replace(3, customSize);
    customSizeDialog.insert("children", customSizeChildren);
    QVERIFY(characterFormatDialogData(customSizeDialog, &error).isEmpty());
    customSize.insert("selectedEntries", QJsonArray{});
    customSize.insert("text", "18.5 invalid");
    customSizeChildren.replace(3, customSize);
    customSizeDialog.insert("children", customSizeChildren);
    QVERIFY(characterFormatDialogData(customSizeDialog, &error).isEmpty());

    auto effectsPageDialog = dialog;
    auto effectsPageChildren = effectsPageDialog.value("children").toArray();
    auto tabsOnEffects = effectsPageChildren.at(4).toObject();
    tabsOnEffects.insert("selected", 2);
    effectsPageChildren.replace(4, tabsOnEffects);
    effectsPageDialog.insert("children", effectsPageChildren);
    QVERIFY(characterFormatDataValid(
        characterFormatDialogData(effectsPageDialog, &error)));
    tabsOnEffects.insert("selected", 7);
    effectsPageChildren.replace(4, tabsOnEffects);
    effectsPageDialog.insert("children", effectsPageChildren);
    QVERIFY(characterFormatDialogData(effectsPageDialog, &error).isEmpty());

    auto target = values;
    target.insert("fontName", "Liberation Mono");
    target.insert("fontNameIndex", 0);
    target.insert("fontStyle", "Bold");
    target.insert("fontStyleIndex", 1);
    target.insert("fontSize", "14 pt");
    target.insert("fontSizeIndex", 2);
    QVERIFY(characterFormatDataValid(target));
    QVERIFY(characterFormatCataloguesEqual(values, target));
    QVERIFY(!characterFormatValuesEqual(values, target));
    const auto actions = characterFormatDialogActions(values, target);
    QCOMPARE(actions.size(), 3);
    QCOMPARE(QJsonDocument::fromJson(actions.at(0)).object().value("id"),
             QJsonValue("trWestFontName"));
    QCOMPARE(QJsonDocument::fromJson(actions.at(1)).object().value("data"),
             QJsonValue("1;Bold"));
    QCOMPARE(QJsonDocument::fromJson(actions.at(2)).object().value("data"),
             QJsonValue("2;14 pt"));

    auto effectsTarget = values;
    effectsTarget.insert("caseEffect", "UPPERCASE");
    effectsTarget.insert("caseEffectIndex", 1);
    effectsTarget.insert("strikeout", "Single");
    effectsTarget.insert("strikeoutIndex", 1);
    effectsTarget.insert("outline", true);
    QVERIFY(characterFormatDataValid(effectsTarget));
    const auto effectActions =
        characterFormatDialogActions(values, effectsTarget);
    QCOMPARE(effectActions.size(), 4);
    QCOMPARE(QJsonDocument::fromJson(effectActions.at(0)).object().value("id"),
             QJsonValue("tabcontrol"));
    QCOMPARE(QJsonDocument::fromJson(effectActions.at(1)).object().value("id"),
             QJsonValue("effectslb"));
    QCOMPARE(QJsonDocument::fromJson(effectActions.at(2)).object().value("id"),
             QJsonValue("strikeoutlb"));
    QCOMPARE(
        QJsonDocument::fromJson(effectActions.at(3)).object().value("data"),
        QJsonValue("true"));

    auto positionTarget = values;
    positionTarget.insert("positionModeIndex", 1);
    positionTarget.insert("rotationIndex", 2);
    positionTarget.insert("pairKerning", true);
    positionTarget.insert("noHyphenation", true);
    QVERIFY(characterFormatDataValid(positionTarget));
    const auto positionActions =
        characterFormatDialogActions(values, positionTarget);
    QCOMPARE(positionActions.size(), 5);
    QCOMPARE(QJsonDocument::fromJson(positionActions.at(0)).object().value("data"),
             QJsonValue("2"));
    QCOMPARE(QJsonDocument::fromJson(positionActions.at(1)).object().value("id"),
             QJsonValue("superscript"));
    QCOMPARE(QJsonDocument::fromJson(positionActions.at(2)).object().value("id"),
             QJsonValue("270deg"));
    QCOMPARE(QJsonDocument::fromJson(positionActions.at(3)).object().value("id"),
             QJsonValue("pairkerning"));
    QCOMPARE(QJsonDocument::fromJson(positionActions.at(4)).object().value("id"),
             QJsonValue("nohyphenation"));

    auto asianTarget = values;
    asianTarget.insert("twoLines", true);
    asianTarget.insert("startBracketIndex", 1);
    asianTarget.insert("endBracketIndex", 1);
    QVERIFY(characterFormatDataValid(asianTarget));
    const auto asianActions =
        characterFormatDialogActions(values, asianTarget);
    QCOMPARE(asianActions.size(), 4);
    QCOMPARE(QJsonDocument::fromJson(asianActions.at(0)).object().value("data"),
             QJsonValue("3"));
    QCOMPARE(QJsonDocument::fromJson(asianActions.at(1)).object().value("id"),
             QJsonValue("twolines"));
    QCOMPARE(QJsonDocument::fromJson(asianActions.at(2)).object().value("id"),
             QJsonValue("startbracket"));
    QCOMPARE(QJsonDocument::fromJson(asianActions.at(2)).object().value("data"),
             QJsonValue("1"));
    QCOMPARE(QJsonDocument::fromJson(asianActions.at(3)).object().value("id"),
             QJsonValue("endbracket"));
    auto asianDisabled = asianTarget;
    asianDisabled.insert("twoLines", false);
    asianDisabled.insert("startBracketIndex", -1);
    asianDisabled.insert("endBracketIndex", -1);
    QVERIFY(characterFormatDataValid(asianDisabled));
    const auto asianDisableActions =
        characterFormatDialogActions(asianTarget, asianDisabled);
    QCOMPARE(asianDisableActions.size(), 2);
    QCOMPARE(QJsonDocument::fromJson(asianDisableActions.at(0))
                 .object()
                 .value("data"),
             QJsonValue("3"));
    QCOMPARE(QJsonDocument::fromJson(asianDisableActions.at(1))
                 .object()
                 .value("data"),
             QJsonValue("false"));
    auto impossibleAsianTarget = values;
    impossibleAsianTarget.insert("startBracketIndex", 1);
    QVERIFY(!characterFormatDataValid(impossibleAsianTarget));

    auto foreign = dialog;
    foreign.insert("dialogid", "ForeignDialog");
    QVERIFY(characterFormatDialogData(foreign, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    auto invalid = target;
    invalid.insert("fontNameIndex", 9);
    QVERIFY(!characterFormatDataValid(invalid));
    QVERIFY(characterFormatDialogActions(values, invalid).isEmpty());

    const QVariantMap preparedPayload{
        {"ticket", QVariant::fromValue(quint64(9))},
        {"generation", QVariant::fromValue(quint64(4))}, {"data", values},
        {"success", true}, {"mutationObserved", false}, {"error", QString()}};
    QVERIFY(characterFormatResultPayloadValid(preparedPayload));
    auto malformedPrepared = preparedPayload;
    malformedPrepared.insert("mutationObserved", 0);
    QVERIFY(!characterFormatResultPayloadValid(malformedPrepared));
    const QVariantMap updatedPayload{
        {"intent", QVariant::fromValue(quint64(10))},
        {"generation", QVariant::fromValue(quint64(4))}, {"data", target},
        {"updated", true}, {"unchanged", false},
        {"mutationStarted", true}, {"error", QString()}};
    QVERIFY(characterFormatUpdateResultPayloadValid(updatedPayload));
    auto contradictoryUpdate = updatedPayload;
    contradictoryUpdate.insert("unchanged", true);
    QVERIFY(!characterFormatUpdateResultPayloadValid(contradictoryUpdate));

    CharacterFormatSessionState sessionState(this);
    sessionState.nextTicket = sessionState.ticket = 5;
    sessionState.contextGeneration = 4;
    sessionState.preparedTicket = 5;
    sessionState.preparedData = values;
    sessionState.intent = 11;
    sessionState.targetData = target;
    sessionState.blocked = true;
    sessionState.deadline->start(10000);
    sessionState.reset();
    QCOMPARE(sessionState.nextTicket, quint64(5));
    QVERIFY(!sessionState.deadline->isActive());
    QVERIFY(!sessionState.ticket && !sessionState.intent);
    QVERIFY(sessionState.preparedData.isEmpty() &&
            sessionState.targetData.isEmpty());
    QVERIFY(!sessionState.blocked && sessionState.error.isEmpty());

    CharacterFormatWorkerState workerState(this);
    workerState.ticket = 8;
    workerState.intent = 12;
    workerState.data = values;
    workerState.target = target;
    workerState.phase = CharacterFormatWorkerState::Phase::Readback;
    workerState.mutationStarted = true;
    workerState.deadline->start(10000);
    workerState.reset();
    QVERIFY(!workerState.ticket && !workerState.intent);
    QVERIFY(workerState.data.isEmpty() && workerState.target.isEmpty());
    QVERIFY(workerState.phase == CharacterFormatWorkerState::Phase::None);
    QVERIFY(!workerState.mutationStarted &&
            !workerState.deadline->isActive());
  }

  void tableSplitStateContract() {
    using namespace lm;
    for (int invalid : {-1, 0, 5, 99}) {
      QVERIFY(!isValidSplitTableMode(invalid));
      QVERIFY(splitTableArguments(invalid).isEmpty());
    }
    for (int mode : {1, 2, 3, 4}) {
      QVERIFY(isValidSplitTableMode(mode));
      const auto parsed = QJsonDocument::fromJson(splitTableArguments(mode)).object();
      const auto typeObj = parsed.value("Type").toObject();
      QCOMPARE(typeObj.value("type").toString(), QStringLiteral("unsigned short"));
      QCOMPARE(typeObj.value("value").toInt(), mode);
    }
    QVERIFY(isSplitTableCommand(QStringLiteral(".uno:SplitTable")));
    QVERIFY(!isSplitTableCommand(QStringLiteral(".uno:SplitCell")));
    QVERIFY(isTableMutationStateCommand(QStringLiteral(".uno:SplitTable")));

    const QVariantMap validReply{
        {"intent", QVariant::fromValue(quint64(11))},
        {"generation", QVariant::fromValue(quint64(7))},
        {"mode", 2},
        {"applied", true},
        {"mutationStarted", true},
        {"error", QString()}};
    QVERIFY(splitTableResultPayloadValid(validReply));
    auto badReply = validReply;
    badReply.insert("mode", 0);
    QVERIFY(!splitTableResultPayloadValid(badReply));
    badReply = validReply;
    badReply.insert("intent", 11);
    QVERIFY(!splitTableResultPayloadValid(badReply));
    badReply = validReply;
    badReply.insert("error", QString(4097, QLatin1Char('x')));
    QVERIFY(!splitTableResultPayloadValid(badReply));

    TableSplitSessionState sessionState(this);
    sessionState.reserve(7, 2, false, false, false, QString());
    QVERIFY(sessionState.pending());
    sessionState.intent = 42;
    QVERIFY(sessionState.matches(42, 7));
    QVERIFY(!sessionState.matches(43, 7));
    QVERIFY(!sessionState.matches(42, 8));
    sessionState.quarantine(42, QStringLiteral("timed out"));
    QVERIFY(!sessionState.pending());
    QVERIFY(sessionState.blocked);
    QVERIFY(sessionState.isQuarantined(42));
    QVERIFY(!sessionState.isQuarantined(41));
    sessionState.resetAll();
    QVERIFY(!sessionState.blocked && !sessionState.isQuarantined(42));
    QVERIFY(sessionState.error.isEmpty());

    TableSplitWorkerState worker(this);
    worker.intent = 10;
    worker.contextGeneration = 5;
    worker.mode = 2;
    worker.undoBefore = 3;
    worker.redoBefore = 1;
    worker.cursorBefore = 4;
    worker.selectionBefore = 0;
    worker.paragraphBefore = QByteArray("{\"content\":\"R2C1\"}");
    worker.receiptObserved = true;
    worker.receiptWasModified = true; // Writer 25.8.3.2 emits wasModified=true, success=false.
    const auto applied = worker.resolve(
        true, 4, 0, QByteArray("{\"content\":\"R2C1\"}"), 4, 0, 1, 6, QString());
    QVERIFY(applied.applied && !applied.unchanged && applied.mutationStarted);
    QVERIFY(applied.error.isEmpty() && !worker.pending());

    worker.intent = 14;
    worker.contextGeneration = 6;
    worker.mode = 1;
    worker.undoBefore = 0;
    worker.redoBefore = 1;
    worker.cursorBefore = 2;
    worker.selectionBefore = 0;
    worker.paragraphBefore = QByteArray("{\"content\":\"R2C1\"}");
    worker.receiptObserved = true;
    worker.receiptWasModified = true;
    const auto appliedAsyncGen = worker.resolve(
        true, 1, 0, QByteArray("{\"content\":\"R2C1\"}"), 2, 0, 1, 6, QString());
    QVERIFY(appliedAsyncGen.applied && !appliedAsyncGen.unchanged &&
            appliedAsyncGen.mutationStarted);
    QVERIFY(appliedAsyncGen.error.isEmpty() && !worker.pending());

    worker.intent = 11;
    worker.contextGeneration = 6;
    worker.mode = 1;
    worker.undoBefore = 4;
    worker.redoBefore = 0;
    worker.cursorBefore = 2;
    worker.selectionBefore = 0;
    worker.paragraphBefore = QByteArray("{\"content\":\"R2C1\"}");
    worker.receiptObserved = true;
    worker.receiptWasModified = false;
    const auto unchanged = worker.resolve(
        true, 4, 0, QByteArray("{\"content\":\"R2C1\"}"), 2, 0, 1, 6, QString());
    QVERIFY(!unchanged.applied && unchanged.unchanged && !unchanged.mutationStarted);
    QVERIFY(!unchanged.error.isEmpty());

    worker.intent = 12;
    worker.contextGeneration = 6;
    worker.mode = 3;
    worker.undoBefore = 4;
    worker.redoBefore = 0;
    worker.cursorBefore = 2;
    worker.selectionBefore = 0;
    worker.paragraphBefore = QByteArray("{\"content\":\"R2C1\"}");
    worker.receiptObserved = true;
    worker.receiptWasModified = true;
    const auto diverged = worker.resolve(
        true, 4, 0, QByteArray("{\"content\":\"R2C1\"}"), 2, 0, 1, 6, QString());
    QVERIFY(!diverged.applied && !diverged.unchanged && diverged.mutationStarted);

    worker.intent = 13;
    worker.contextGeneration = 6;
    worker.mode = 4;
    worker.undoBefore = 4;
    worker.redoBefore = 0;
    const auto missingDoc = worker.resolve(false, -1, -1, {}, -1, -1, 0, 6, QString());
    QVERIFY(!missingDoc.applied && !missingDoc.unchanged && missingDoc.mutationStarted);
  }

  void imageArrangeContract() {
    using namespace lm;
    for (const auto &uno : {QStringLiteral(".uno:BringToFront"),
                            QStringLiteral(".uno:ObjectForwardOne"),
                            QStringLiteral(".uno:ObjectBackOne"),
                            QStringLiteral(".uno:SendToBack")}) {
      QVERIFY(isImageArrangeCommand(uno));
    }
    for (const auto &other : {QStringLiteral(".uno:SetObjectToForeground"),
                              QStringLiteral(".uno:SetObjectToBackground"),
                              QStringLiteral(".uno:WrapOff"),
                              QStringLiteral(".uno:SetAnchorToPara"),
                              QString()}) {
      QVERIFY(!isImageArrangeCommand(other));
    }

    ImageArrangeWorkerState worker(this);
    QVERIFY(!worker.pending());
    QVERIFY(worker.enabledCommands.isEmpty());
    worker.observeState(QStringLiteral(".uno:BringToFront"), QStringLiteral("enabled"));
    worker.observeState(QStringLiteral(".uno:SetObjectToForeground"), QStringLiteral("enabled"));
    QVERIFY(worker.enabledCommands.contains(QStringLiteral(".uno:BringToFront")));
    QVERIFY(!worker.enabledCommands.contains(QStringLiteral(".uno:SetObjectToForeground")));
    worker.observeState(QStringLiteral(".uno:BringToFront"), QStringLiteral("disabled"));
    QVERIFY(!worker.enabledCommands.contains(QStringLiteral(".uno:BringToFront")));
    worker.observeState(QStringLiteral(".uno:SendToBack"), QStringLiteral("enabled"));
    worker.begin(11, 7, 3, QStringLiteral("42"), QStringLiteral(".uno:SendToBack"), 2, 1);
    worker.receiptObserved = true;
    worker.deadline->start(10000);
    QVERIFY(worker.pending());
    QCOMPARE(worker.intent, quint64(11));
    QCOMPARE(worker.epoch, quint64(7));
    QCOMPARE(worker.generation, quint64(3));
    QCOMPARE(worker.id, QStringLiteral("42"));
    QCOMPARE(worker.uno, QStringLiteral(".uno:SendToBack"));
    QCOMPARE(worker.undoBefore, 2);
    QCOMPARE(worker.redoBefore, 1);
    worker.clearTransaction();
    QVERIFY(!worker.pending() && !worker.deadline->isActive());
    QVERIFY(!worker.receiptObserved);
    QVERIFY(worker.enabledCommands.contains(QStringLiteral(".uno:SendToBack")));
    worker.resetAll();
    QVERIFY(worker.enabledCommands.isEmpty());

    ImageArrangeSessionState session(this);
    QVERIFY(!session.pending() && !session.blocked);
    session.observeState(QStringLiteral(".uno:ObjectForwardOne"), QStringLiteral("enabled"));
    session.observeState(QStringLiteral(".uno:SetObjectToBackground"), QStringLiteral("enabled"));
    QVERIFY(session.enabledCommands.contains(QStringLiteral(".uno:ObjectForwardOne")));
    QVERIFY(!session.enabledCommands.contains(QStringLiteral(".uno:SetObjectToBackground")));

    session.reserve(9, QStringLiteral("88"), QStringLiteral(".uno:ObjectForwardOne"),
                    true, false, true, QStringLiteral("Prior edit"));
    QVERIFY(session.pending());
    session.intent = 55;
    QVERIFY(session.wasDirty && !session.wasConfirmedDirty && session.hadValidatedHistory);
    QCOMPARE(session.previousDirtyReason, QStringLiteral("Prior edit"));
    QVERIFY(session.matches(55, 9, QStringLiteral("88"), QStringLiteral(".uno:ObjectForwardOne")));
    QVERIFY(!session.matches(56, 9, QStringLiteral("88"), QStringLiteral(".uno:ObjectForwardOne")));
    QVERIFY(!session.matches(55, 10, QStringLiteral("88"), QStringLiteral(".uno:ObjectForwardOne")));
    QVERIFY(!session.matches(55, 9, QStringLiteral("89"), QStringLiteral(".uno:ObjectForwardOne")));
    QVERIFY(!session.matches(55, 9, QStringLiteral("88"), QStringLiteral(".uno:ObjectBackOne")));

    session.noMutationObserved = true;
    session.clearPending();
    QVERIFY(!session.pending() && !session.wasDirty && !session.hadValidatedHistory);
    QVERIFY(!session.noMutationObserved && session.previousDirtyReason.isEmpty());

    session.begin(66, 12, QStringLiteral("99"), QStringLiteral(".uno:BringToFront"),
                  false, false, false, QString());
    session.deadline->start(10000);
    QVERIFY(session.matches(66, 12, QStringLiteral("99"), QStringLiteral(".uno:BringToFront")));
    session.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!session.pending() && !session.deadline->isActive());
    QVERIFY(session.blocked && session.isQuarantined(66));
    QVERIFY(session.enabledCommands.isEmpty());
    QCOMPARE(session.error, QStringLiteral("helper disconnected"));

    session.resetAll();
    QVERIFY(!session.blocked && !session.isQuarantined(66));
    QVERIFY(session.error.isEmpty() && session.enabledCommands.isEmpty());
  }
  void imageAlignContract() {
    using namespace lm;
    for (const auto &uno : {QStringLiteral(".uno:ObjectAlignLeft"),
                            QStringLiteral(".uno:AlignCenter"),
                            QStringLiteral(".uno:ObjectAlignRight")}) {
      QVERIFY(isImageHorizontalAlignCommand(uno));
      QVERIFY(!isImageVerticalAlignCommand(uno));
      QVERIFY(isImageAlignCommand(uno));
    }
    for (const auto &uno : {QStringLiteral(".uno:AlignUp"),
                            QStringLiteral(".uno:AlignMiddle"),
                            QStringLiteral(".uno:AlignDown")}) {
      QVERIFY(!isImageHorizontalAlignCommand(uno));
      QVERIFY(isImageVerticalAlignCommand(uno));
      QVERIFY(isImageAlignCommand(uno));
    }
    for (const auto &other : {QStringLiteral(".uno:ObjectAlign"),
                              QStringLiteral(".uno:BringToFront"),
                              QStringLiteral(".uno:LeftPara"),
                              QStringLiteral(".uno:WrapOff"),
                              QString()}) {
      QVERIFY(!isImageHorizontalAlignCommand(other));
      QVERIFY(!isImageVerticalAlignCommand(other));
      QVERIFY(!isImageAlignCommand(other));
    }

    const QByteArray floatingPayload =
        R"(1418, 2828, 1700, 1700, 0, {"id":"8","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"kind":"1","point":{"x":"1418","y":"2828"}}],"2":[{"kind":"2","point":{"x":"2268","y":"2828"}}],"3":[{"kind":"3","point":{"x":"3118","y":"2828"}}],"4":[{"kind":"4","point":{"x":"1418","y":"3678"}}],"5":[{"kind":"5","point":{"x":"3118","y":"3678"}}],"6":[{"kind":"6","point":{"x":"1418","y":"4528"}}],"7":[{"kind":"7","point":{"x":"2268","y":"4528"}}],"8":[{"kind":"8","point":{"x":"3118","y":"4528"}}]},"anchor":{"16":[{"id":"8","kind":"16","point":{"x":"1418","y":"1694"}}]}}}})";
    const auto floatingSel = writerGraphicSelection(floatingPayload);
    QVERIFY(floatingSel.valid && !floatingSel.asChar);
    QCOMPARE(floatingSel.id, QStringLiteral("8"));

    const QByteArray asCharPayload =
        R"(2130, 1712, 1700, 1700, 0, {"id":"9","type":601,"isWriterGraphic":true,"handles":{"kinds":{"rectangle":{"1":[{"kind":"1","point":{"x":"2130","y":"1712"}}],"2":[{"kind":"2","point":{"x":"2980","y":"1712"}}],"3":[{"kind":"3","point":{"x":"3830","y":"1712"}}],"4":[{"kind":"4","point":{"x":"2130","y":"2562"}}],"5":[{"kind":"5","point":{"x":"3830","y":"2562"}}],"6":[{"kind":"6","point":{"x":"2130","y":"3412"}}],"7":[{"kind":"7","point":{"x":"2980","y":"3412"}}],"8":[{"kind":"8","point":{"x":"3830","y":"3412"}}]},"anchor":""}}})";
    const auto asCharSel = writerGraphicSelection(asCharPayload);
    QVERIFY(asCharSel.valid && asCharSel.asChar);
    QCOMPARE(asCharSel.id, QStringLiteral("9"));

    ImageAlignWorkerState worker(this);
    QVERIFY(!worker.pending() && worker.checkedCommands.isEmpty());
    // Horizontal checked tracking via IsActivePayload ("true"/"false");
    // vertical commands and non-"true" values must never become checked.
    worker.observeState(QStringLiteral(".uno:ObjectAlignLeft"), QStringLiteral("true"));
    worker.observeState(QStringLiteral(".uno:AlignUp"), QStringLiteral("true"));
    worker.observeState(QStringLiteral(".uno:BringToFront"), QStringLiteral("true"));
    QVERIFY(worker.isChecked(QStringLiteral(".uno:ObjectAlignLeft")));
    QVERIFY(!worker.isChecked(QStringLiteral(".uno:AlignUp")));
    QVERIFY(!worker.isChecked(QStringLiteral(".uno:BringToFront")));
    worker.observeState(QStringLiteral(".uno:ObjectAlignLeft"), QStringLiteral("false"));
    QVERIFY(!worker.isChecked(QStringLiteral(".uno:ObjectAlignLeft")));
    worker.observeState(QStringLiteral(".uno:AlignCenter"), QStringLiteral("true"));
    worker.observeState(QStringLiteral(".uno:AlignCenter"), QStringLiteral("disabled"));
    QVERIFY(!worker.isChecked(QStringLiteral(".uno:AlignCenter")));
    worker.observeState(QStringLiteral(".uno:ObjectAlignRight"), QStringLiteral("true"));
    worker.begin(15, 8, 4, QStringLiteral("8"), QStringLiteral(".uno:ObjectAlignRight"), 2, 1);
    worker.receiptObserved = true;
    worker.deadline->start(10000);
    QVERIFY(worker.pending());
    QCOMPARE(worker.intent, quint64(15));
    QCOMPARE(worker.epoch, quint64(8));
    QCOMPARE(worker.generation, quint64(4));
    QCOMPARE(worker.id, QStringLiteral("8"));
    QCOMPARE(worker.uno, QStringLiteral(".uno:ObjectAlignRight"));
    QCOMPARE(worker.undoBefore, 2);
    QCOMPARE(worker.redoBefore, 1);
    worker.clearTransaction();
    QVERIFY(!worker.pending() && !worker.deadline->isActive());
    QVERIFY(!worker.receiptObserved);
    QVERIFY(worker.isChecked(QStringLiteral(".uno:ObjectAlignRight")));
    worker.clearChecked();
    QVERIFY(worker.checkedCommands.isEmpty());
    worker.observeState(QStringLiteral(".uno:ObjectAlignLeft"), QStringLiteral("true"));
    worker.resetAll();
    QVERIFY(worker.checkedCommands.isEmpty());

    ImageAlignSessionState session(this);
    QVERIFY(!session.pending() && !session.blocked && session.checkedCommands.isEmpty());
    session.observeState(QStringLiteral(".uno:AlignCenter"), QStringLiteral("true"));
    session.observeState(QStringLiteral(".uno:AlignMiddle"), QStringLiteral("true"));
    QVERIFY(session.isChecked(QStringLiteral(".uno:AlignCenter")));
    QVERIFY(!session.isChecked(QStringLiteral(".uno:AlignMiddle")));
    session.observeState(QStringLiteral(".uno:AlignCenter"), QStringLiteral("enabled"));
    QVERIFY(!session.isChecked(QStringLiteral(".uno:AlignCenter")));

    session.reserve(9, QStringLiteral("88"), QStringLiteral(".uno:AlignDown"),
                    true, false, true, QStringLiteral("Prior edit"));
    QVERIFY(session.pending());
    session.intent = 55;
    QVERIFY(session.wasDirty && !session.wasConfirmedDirty && session.hadValidatedHistory);
    QCOMPARE(session.previousDirtyReason, QStringLiteral("Prior edit"));
    QVERIFY(session.matches(55, 9, QStringLiteral("88"), QStringLiteral(".uno:AlignDown")));
    QVERIFY(!session.matches(56, 9, QStringLiteral("88"), QStringLiteral(".uno:AlignDown")));
    QVERIFY(!session.matches(55, 10, QStringLiteral("88"), QStringLiteral(".uno:AlignDown")));
    QVERIFY(!session.matches(55, 9, QStringLiteral("89"), QStringLiteral(".uno:AlignDown")));
    QVERIFY(!session.matches(55, 9, QStringLiteral("88"), QStringLiteral(".uno:AlignUp")));

    session.noMutationObserved = true;
    session.clearPending();
    QVERIFY(!session.pending() && !session.wasDirty && !session.hadValidatedHistory);
    QVERIFY(!session.noMutationObserved && session.previousDirtyReason.isEmpty());

    session.observeState(QStringLiteral(".uno:ObjectAlignLeft"), QStringLiteral("true"));
    session.begin(66, 12, QStringLiteral("99"), QStringLiteral(".uno:ObjectAlignLeft"),
                  false, false, false, QString());
    session.deadline->start(10000);
    QVERIFY(session.matches(66, 12, QStringLiteral("99"), QStringLiteral(".uno:ObjectAlignLeft")));
    session.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!session.pending() && !session.deadline->isActive());
    QVERIFY(session.blocked && session.isQuarantined(66));
    QVERIFY(session.checkedCommands.isEmpty());
    QCOMPARE(session.error, QStringLiteral("helper disconnected"));

    session.resetAll();
    QVERIFY(!session.blocked && !session.isQuarantined(66));
    QVERIFY(session.error.isEmpty() && session.checkedCommands.isEmpty());
  }
  void listStructureContract() {
    using namespace lm;
    const QStringList lockedUnos{
        QStringLiteral(".uno:IncrementLevel"),
        QStringLiteral(".uno:DecrementLevel"),
        QStringLiteral(".uno:IncrementSubLevels"),
        QStringLiteral(".uno:DecrementSubLevels"),
        QStringLiteral(".uno:InsertNeutralParagraph"),
    };
    for (const auto &uno : lockedUnos)
      QVERIFY(isListStructureCommand(uno));
    QVERIFY(isListPromoteStructureCommand(QStringLiteral(".uno:IncrementLevel")));
    QVERIFY(isListPromoteStructureCommand(QStringLiteral(".uno:IncrementSubLevels")));
    QVERIFY(!isListPromoteStructureCommand(QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(isListDemoteStructureCommand(QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(isListDemoteStructureCommand(QStringLiteral(".uno:DecrementSubLevels")));
    QVERIFY(!isListDemoteStructureCommand(QStringLiteral(".uno:InsertNeutralParagraph")));
    for (const auto &other : {QStringLiteral(".uno:MoveUp"),
                              QStringLiteral(".uno:MoveDown"),
                              QStringLiteral(".uno:MoveUpSubItems"),
                              QStringLiteral(".uno:MoveDownSubItems"),
                              QStringLiteral(".uno:RemoveBullets"),
                              QStringLiteral(".uno:NumberingStart"),
                              QStringLiteral(".uno:ContinueNumbering"),
                              QStringLiteral(".uno:OutlineBullet"),
                              QStringLiteral(".uno:SetOutline"),
                              QStringLiteral(".uno:JumpDownThisLevel"),
                              QString()}) {
      QVERIFY(!isListStructureCommand(other));
    }

    ListStructureWorkerState worker(this);
    QVERIFY(!worker.pending() && !worker.inList());
    for (const auto &uno : lockedUnos)
      QVERIFY(!worker.commandAvailable(uno));

    // Plain paragraph (DefaultBullet=false, DefaultNumbering=false) rejects all 5.
    worker.observeState(QStringLiteral(".uno:EditDoc"), QStringLiteral("true"));
    worker.observeState(QStringLiteral(".uno:DefaultBullet"), QStringLiteral("false"));
    worker.observeState(QStringLiteral(".uno:DefaultNumbering"), QStringLiteral("false"));
    worker.observeState(QStringLiteral(".uno:IncrementIndent"), QStringLiteral("enabled"));
    worker.observeState(QStringLiteral(".uno:DecrementIndent"), QStringLiteral("enabled"));
    QVERIFY(!worker.inList());
    for (const auto &uno : lockedUnos)
      QVERIFY(!worker.commandAvailable(uno));

    // Level 0 bullet item: promote commands disabled, demote + unnumbered enabled.
    worker.observeState(QStringLiteral(".uno:DefaultBullet"), QStringLiteral("true"));
    worker.observeState(QStringLiteral(".uno:DecrementIndent"), QStringLiteral("disabled"));
    QVERIFY(worker.inList());
    QVERIFY(!worker.commandAvailable(QStringLiteral(".uno:IncrementLevel")));
    QVERIFY(!worker.commandAvailable(QStringLiteral(".uno:IncrementSubLevels")));
    QVERIFY(worker.commandAvailable(QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(worker.commandAvailable(QStringLiteral(".uno:DecrementSubLevels")));
    QVERIFY(worker.commandAvailable(QStringLiteral(".uno:InsertNeutralParagraph")));

    // Level 9 numbered item: demote commands disabled, promote + unnumbered enabled.
    worker.observeState(QStringLiteral(".uno:DefaultBullet"), QStringLiteral("false"));
    worker.observeState(QStringLiteral(".uno:DefaultNumbering"), QStringLiteral("true"));
    worker.observeState(QStringLiteral(".uno:IncrementIndent"), QStringLiteral("disabled"));
    worker.observeState(QStringLiteral(".uno:DecrementIndent"), QStringLiteral("enabled"));
    QVERIFY(worker.commandAvailable(QStringLiteral(".uno:IncrementLevel")));
    QVERIFY(worker.commandAvailable(QStringLiteral(".uno:IncrementSubLevels")));
    QVERIFY(!worker.commandAvailable(QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(!worker.commandAvailable(QStringLiteral(".uno:DecrementSubLevels")));
    QVERIFY(worker.commandAvailable(QStringLiteral(".uno:InsertNeutralParagraph")));

    // ReadOnly EditDoc disables all 5.
    worker.observeState(QStringLiteral(".uno:EditDoc"), QStringLiteral("false"));
    for (const auto &uno : lockedUnos)
      QVERIFY(!worker.commandAvailable(uno));
    worker.observeState(QStringLiteral(".uno:EditDoc"), QStringLiteral("true"));
    worker.observeState(QStringLiteral(".uno:IncrementIndent"), QStringLiteral("enabled"));

    // Applied resolution preserves observed callback state while clearing transaction.
    worker.begin(11, 5, 3, QStringLiteral(".uno:IncrementLevel"), 2, 1, 4, 0,
                 QByteArrayLiteral("item"));
    worker.receiptObserved = true;
    worker.receiptWasModified = true;
    worker.deadline->start(10000);
    const auto applied = worker.resolve(
        true, 3, 0, QByteArrayLiteral("item"), 4, 0, {});
    QVERIFY(applied.applied && !applied.unchanged && applied.mutationStarted);
    QVERIFY(applied.error.isEmpty());
    QVERIFY(!worker.pending() && !worker.deadline->isActive());
    QVERIFY(worker.commandAvailable(QStringLiteral(".uno:IncrementLevel")));

    // Core boundary no-op (e.g. DEEP_L8 DecrementSubLevels) resolves unchanged.
    worker.begin(12, 5, 4, QStringLiteral(".uno:DecrementSubLevels"), 3, 0, 2, 0,
                 QByteArrayLiteral("DEEP_L8"));
    worker.receiptObserved = true;
    worker.receiptWasModified = false;
    const auto unchanged = worker.resolve(
        true, 3, 0, QByteArrayLiteral("DEEP_L8"), 2, 0, {});
    QVERIFY(!unchanged.applied && unchanged.unchanged && !unchanged.mutationStarted);
    QVERIFY(!unchanged.error.isEmpty());

    // Spurious wasModified=true without undo+1 must not resolve unchanged.
    worker.begin(13, 5, 4, QStringLiteral(".uno:DecrementSubLevels"), 3, 0, 2, 0,
                 QByteArrayLiteral("DEEP_L8"));
    worker.receiptObserved = true;
    worker.receiptWasModified = true;
    const auto partial = worker.resolve(
        true, 3, 0, QByteArrayLiteral("DEEP_L8"), 2, 0, {});
    QVERIFY(!partial.applied && !partial.unchanged && partial.mutationStarted);

    // Timeout never resolves unchanged.
    worker.begin(14, 5, 4, QStringLiteral(".uno:IncrementLevel"), 3, 0, 2, 0,
                 QByteArrayLiteral("item"));
    worker.receiptObserved = true;
    worker.receiptWasModified = false;
    const auto timedOut = worker.resolve(
        true, 3, 0, QByteArrayLiteral("item"), 2, 0,
        QStringLiteral("List structure action timed out; reopen before retrying. Unsaved state remains protected"));
    QVERIFY(!timedOut.applied && !timedOut.unchanged && timedOut.mutationStarted);

    // Missing document context never resolves applied or unchanged.
    worker.begin(15, 5, 4, QStringLiteral(".uno:IncrementLevel"), 3, 0, 2, 0,
                 QByteArrayLiteral("item"));
    worker.receiptObserved = true;
    const auto missingDoc = worker.resolve(
        false, -1, -1, {}, -1, -1, {});
    QVERIFY(!missingDoc.applied && !missingDoc.unchanged && missingDoc.mutationStarted);

    worker.resetAll();
    QVERIFY(!worker.inList() && !worker.editDocObserved);

    ListStructureSessionState session(this);
    QVERIFY(!session.pending() && !session.blocked && !session.inList());
    QVERIFY(session.observeState(QStringLiteral(".uno:EditDoc"), QStringLiteral("true")));
    QVERIFY(!session.observeState(QStringLiteral(".uno:EditDoc"), QStringLiteral("true")));
    QVERIFY(session.observeState(QStringLiteral(".uno:DefaultBullet"), QStringLiteral("true")));
    QVERIFY(session.observeState(QStringLiteral(".uno:DefaultNumbering"), QStringLiteral("false")));
    QVERIFY(session.observeState(QStringLiteral(".uno:IncrementIndent"), QStringLiteral("enabled")));
    QVERIFY(session.observeState(QStringLiteral(".uno:DecrementIndent"), QStringLiteral("enabled")));
    QVERIFY(session.commandAvailable(QStringLiteral(".uno:IncrementLevel")));
    QVERIFY(session.observeState(QStringLiteral(".uno:EditDoc"), QStringLiteral("disabled")));
    QVERIFY(!session.commandAvailable(QStringLiteral(".uno:IncrementLevel")));

    session.reserve(9, QStringLiteral(".uno:DecrementLevel"), true, false, true,
                    QStringLiteral("Prior edit"));
    QVERIFY(session.pending());
    session.intent = 55;
    QVERIFY(session.wasDirty && !session.wasConfirmedDirty && session.hadValidatedHistory);
    QCOMPARE(session.previousDirtyReason, QStringLiteral("Prior edit"));
    QVERIFY(session.matches(55, 9, QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(!session.matches(56, 9, QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(!session.matches(55, 10, QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(!session.matches(55, 9, QStringLiteral(".uno:IncrementLevel")));

    session.noMutationObserved = true;
    session.clearPending();
    QVERIFY(!session.pending() && !session.wasDirty && !session.hadValidatedHistory);
    QVERIFY(!session.noMutationObserved && session.previousDirtyReason.isEmpty());

    session.begin(66, 12, QStringLiteral(".uno:InsertNeutralParagraph"), false,
                  false, false, QString());
    session.deadline->start(10000);
    QVERIFY(session.matches(66, 12, QStringLiteral(".uno:InsertNeutralParagraph")));
    session.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!session.pending() && !session.deadline->isActive());
    QVERIFY(session.blocked && session.isQuarantined(66));
    QVERIFY(!session.inList() && !session.editDocObserved);
    QCOMPARE(session.error, QStringLiteral("helper disconnected"));

    session.resetAll();
    QVERIFY(!session.blocked && !session.isQuarantined(66));
    QVERIFY(session.error.isEmpty());
  }

  void tableDistributeRowsContract() {
    using lm::TableDistributeRowsSessionState;
    using lm::TableDistributeRowsWorkerState;

    // 1. Action allowlist & PARKED column/merge predicates.
    QVERIFY(lm::isTableDistributeRowsCommand(QStringLiteral(".uno:DistributeRows")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QStringLiteral(".uno:distributerows")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QStringLiteral(".uno:DistributeColumns")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QStringLiteral(".uno:MergeTable")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QStringLiteral(".uno:SplitTable")));
    QVERIFY(!lm::isTableDistributeRowsCommand(QString()));
    QVERIFY(lm::isTableDistributeColumnsCommand(QStringLiteral(".uno:DistributeColumns")));
    QVERIFY(!lm::isTableDistributeColumnsCommand(QStringLiteral(".uno:DistributeRows")));
    QVERIFY(lm::isTableMergeCommand(QStringLiteral(".uno:MergeTable")));
    QVERIFY(!lm::isTableMergeCommand(QStringLiteral(".uno:DistributeRows")));

    // 2. Strict IPC reply payload validator.
    const QVariantMap validApplied{
        {"intent", QVariant::fromValue(quint64(11))},
        {"generation", QVariant::fromValue(quint64(7))},
        {"applied", true},
        {"unchanged", false},
        {"mutationStarted", true},
        {"error", QString()},
    };
    const QVariantMap validUnchanged{
        {"intent", QVariant::fromValue(quint64(12))},
        {"generation", QVariant::fromValue(quint64(7))},
        {"applied", false},
        {"unchanged", true},
        {"mutationStarted", false},
        {"error", QStringLiteral("LibreOffice left the table row heights unchanged")},
    };
    const QVariantMap validQuarantine{
        {"intent", QVariant::fromValue(quint64(13))},
        {"generation", QVariant::fromValue(quint64(7))},
        {"applied", false},
        {"unchanged", false},
        {"mutationStarted", true},
        {"error", QStringLiteral("Distribute Rows Evenly timed out")},
    };
    QVERIFY(lm::tableDistributeRowsResultPayloadValid(validApplied));
    QVERIFY(lm::tableDistributeRowsResultPayloadValid(validUnchanged));
    QVERIFY(lm::tableDistributeRowsResultPayloadValid(validQuarantine));
    {
      auto bad = validApplied;
      bad["intent"] = 11; // int instead of quint64
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validApplied;
      bad["intent"] = QVariant::fromValue(quint64(0));
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validApplied;
      bad["generation"] = QVariant::fromValue(quint64(0));
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validApplied;
      bad["unchanged"] = true;
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validApplied;
      bad["mutationStarted"] = false;
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validApplied;
      bad["error"] = QStringLiteral("unexpected");
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validUnchanged;
      bad["error"] = QString();
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validUnchanged;
      bad["mutationStarted"] = true;
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validQuarantine;
      bad["error"] = QString(4097, QLatin1Char('x'));
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }
    {
      auto bad = validQuarantine;
      bad["mutationStarted"] = false;
      QVERIFY(!lm::tableDistributeRowsResultPayloadValid(bad));
    }

    // 3. Zero-false-positive multi-row selection eligibility tracker (16 cases).
    TableDistributeRowsWorkerState worker(this);
    const QList<QSize> table3x2{QSize(2, 3)};
    const QList<QSize> table1x3{QSize(3, 1)};
    const QList<QSize> nested2{QSize(2, 3), QSize(2, 2)};

    // (a) Collapsed caret in A1 -> false, anchorRow=0 recorded.
    worker.observeTableContextUpdate(table3x2, 0, 0, false, LOK_SELTYPE_NONE);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_NONE, table3x2, 0));
    QVERIFY(worker.anchorValid && worker.anchorRow == 0);

    // (b) Within-cell / multi-paragraph selection inside A1 -> false.
    worker.observeSelectionState(LOK_SELTYPE_TEXT, table3x2, 0, 0);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));

    // (c) Same-row multi-column drag/Shift+Right (A1 -> B1) -> false.
    worker.observeTableContextUpdate(table3x2, 0, 1, true, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));

    // (d) Shift+Down crossing into Row 1 (anchorRow=0 != row=1) -> true!
    worker.observeTableContextUpdate(table3x2, 1, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 1));
    QCOMPARE(worker.selectionSource,
             TableDistributeRowsWorkerState::SelectionSource::MultiRowFocusSpan);

    // (e) Shift+Up returning to anchorRow=0 -> false!
    worker.observeTableContextUpdate(table3x2, 0, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));

    // (f) Table > Select > Cell (.uno:EntireCell) -> false.
    worker.observeTypedTableSelection(QStringLiteral(".uno:EntireCell"),
                                      table3x2, 0, 0, true);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));

    // (g) Table > Select > Row (.uno:EntireRow) -> false.
    worker.observeTypedTableSelection(QStringLiteral(".uno:EntireRow"),
                                      table3x2, 0, 1, true);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));

    // (h) 1-row table + SelectTable -> false.
    worker.observeTypedTableSelection(QStringLiteral(".uno:SelectTable"),
                                      table1x3, 0, 2, true);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table1x3, 0));

    // (i) Drag starting outside table into Row 0 then Row 1 -> false.
    worker.clearSelectionTracking();
    worker.observeTableContextUpdate(table3x2, 0, 0, false, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.anchorValid);
    worker.observeTableContextUpdate(table3x2, 1, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 1));

    // (j) SelectTable on 3x2 -> true, preserved across same-cell refresh!
    worker.observeTypedTableSelection(QStringLiteral(".uno:SelectTable"),
                                      table3x2, 2, 1, true);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));
    worker.observeTableContextUpdate(table3x2, 2, 1, true, LOK_SELTYPE_TEXT);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));

    // (k) EntireColumn on 3x2 -> true, preserved across same-cell refresh!
    worker.observeTypedTableSelection(QStringLiteral(".uno:EntireColumn"),
                                      table3x2, 0, 0, true);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));
    worker.observeTableContextUpdate(table3x2, 0, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));

    // (l) Pointer press clears TypedTableSelection while anchoring new drag.
    worker.onPointerPress(table3x2, 0, 0);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 0));
    worker.observeTableContextUpdate(table3x2, 2, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));

    // (m) Collapse (LOK_SELTYPE_NONE) clears multi-row eligibility.
    worker.observeSelectionState(LOK_SELTYPE_NONE, table3x2, 2, 0);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_NONE, table3x2, 2));
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));

    // (n) Nested table clears tracking and stays false.
    worker.observeTypedTableSelection(QStringLiteral(".uno:SelectTable"),
                                      table3x2, 2, 1, true);
    worker.observeTableContextUpdate(nested2, 0, 0, false, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, nested2, 0));
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));

    // (o) MultiRowFocusSpan cross-dimension guard: dimension mismatch must fail
    //     closed in multiRowSelectionActive(), observeSelectionState(), and
    //     observeTableContextUpdate(), clearing stale anchor across 1-step and
    //     2-step updates.
    const QList<QSize> table4x5{QSize(5, 4)};
    const QList<QSize> table3x3{QSize(3, 3)};
    worker.observeTableContextUpdate(table3x2, 0, 0, false, LOK_SELTYPE_NONE);
    worker.observeTableContextUpdate(table3x2, 1, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 1));
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table4x5, 1));
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x3, 1));
    worker.observeSelectionState(LOK_SELTYPE_TEXT, table4x5, 1, 0);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table4x5, 1));
    QVERIFY(!worker.anchorValid && worker.anchorRow == -1);
    QCOMPARE(worker.selectionSource,
             TableDistributeRowsWorkerState::SelectionSource::None);
    worker.observeSelectionState(LOK_SELTYPE_TEXT, table4x5, 2, 0);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table4x5, 2));
    QCOMPARE(worker.selectionSource,
             TableDistributeRowsWorkerState::SelectionSource::None);

    worker.observeTableContextUpdate(table3x2, 0, 0, false, LOK_SELTYPE_NONE);
    worker.observeTableContextUpdate(table4x5, 1, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table4x5, 1));
    QVERIFY(!worker.anchorValid && worker.anchorRow == -1);
    QCOMPARE(worker.selectionSource,
             TableDistributeRowsWorkerState::SelectionSource::None);
    worker.observeTableContextUpdate(table4x5, 2, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table4x5, 2));
    QCOMPARE(worker.selectionSource,
             TableDistributeRowsWorkerState::SelectionSource::None);

    // (p) Double-click / non-left pointer press tracking semantics:
    //     clearSelectionTracking() wipes stale Row 0 anchor (and active
    //     TypedTableSelection) so subsequent same-table focus in Row 2 with
    //     single-word LOK_SELTYPE_TEXT does NOT false-enable MultiRowFocusSpan.
    worker.observeTableContextUpdate(table3x2, 0, 0, false, LOK_SELTYPE_NONE);
    QVERIFY(worker.anchorValid && worker.anchorRow == 0);
    worker.clearSelectionTracking();
    QVERIFY(!worker.anchorValid && worker.anchorRow == -1);
    worker.observeTableContextUpdate(table3x2, 2, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));
    QCOMPARE(worker.selectionSource,
             TableDistributeRowsWorkerState::SelectionSource::None);

    worker.observeTypedTableSelection(QStringLiteral(".uno:SelectTable"),
                                      table3x2, 2, 1, true);
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));
    worker.clearSelectionTracking();
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));
    worker.observeTableContextUpdate(table3x2, 2, 0, true, LOK_SELTYPE_TEXT);
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));

    // 4. FastCall = TRUE success=true no-op trap (clean doc): NEVER applied!
    const QByteArray para = QByteArrayLiteral("{\"content\":\"R1C1 line 1\"}");
    worker.observeTypedTableSelection(QStringLiteral(".uno:SelectTable"),
                                      table3x2, 2, 1, true);
    worker.begin(11, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.deadline->start(10000);
    worker.receiptObserved = true;
    worker.receiptSuccess = true;
    worker.receiptWasModified = false;
    const auto fastCallNoOp = worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {});
    QVERIFY(!fastCallNoOp.applied && fastCallNoOp.unchanged &&
            !fastCallNoOp.mutationStarted && !fastCallNoOp.error.isEmpty());
    QVERIFY(!worker.pending() && !worker.deadline->isActive());
    // Selection tracking persists across clearTransaction().
    QVERIFY(worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));

    // 5. Challenge 1: Already-dirty doc clean no-op (wasModified=true, Undo +0)
    //    must resolve unchanged WITHOUT quarantine (both success=false DR-P6
    //    and success=true FastCall, even if same-cell tableGeneration bumped!).
    for (const bool successFlag : {false, true}) {
      worker.begin(12, 5, 7, 4, 1, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
      worker.receiptObserved = true;
      worker.receiptSuccess = successFlag;
      worker.receiptWasModified = true;
      const auto dirtyNoOp = worker.resolve(
          true, 4, 1, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 8, {});
      QVERIFY(!dirtyNoOp.applied && dirtyNoOp.unchanged &&
              !dirtyNoOp.mutationStarted && !dirtyNoOp.error.isEmpty());
      QVERIFY(!worker.pending());
    }

    // 6. Genuine mutations: clean doc (wasModified=false) & dirty doc
    //    (wasModified=true), allowing async tableGeneration bump.
    worker.begin(13, 5, 7, 0, 2, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    worker.receiptSuccess = true;
    worker.receiptWasModified = false;
    const auto appliedClean = worker.resolve(
        true, 1, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {});
    QVERIFY(appliedClean.applied && !appliedClean.unchanged &&
            appliedClean.mutationStarted && appliedClean.error.isEmpty() &&
            !worker.pending());

    worker.begin(14, 5, 7, 4, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    worker.receiptSuccess = true;
    worker.receiptWasModified = true;
    const auto appliedDirty = worker.resolve(
        true, 5, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 8, {});
    QVERIFY(appliedDirty.applied && !appliedDirty.unchanged &&
            appliedDirty.mutationStarted && appliedDirty.error.isEmpty() &&
            !worker.pending());

    // 7. Fail-closed quarantine subcases.
    const auto expectQuarantine = [&](const lm::TableDistributeRowsDecision &d) {
      QVERIFY(!d.applied && !d.unchanged && d.mutationStarted &&
              !d.error.isEmpty() && !worker.pending());
    };
    // (a) Timeout even if UndoCount unchanged.
    worker.begin(15, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7,
        QStringLiteral(
            "Distribute Rows Evenly timed out; reopen before retrying. Unsaved state remains protected")));
    // (b) Missing receipt with undo+1 or undo+0.
    worker.begin(16, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    expectQuarantine(worker.resolve(
        true, 4, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    worker.begin(17, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    // (c) Unexpected undo/redo delta (+2, -1, redo!=0).
    worker.begin(18, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 5, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    worker.begin(19, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 2, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    worker.begin(20, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 4, 1, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    // (d) Undo+0 but diverged paragraph / cursor / selection / tableStack / gen / cell / dims.
    worker.begin(21, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, QByteArrayLiteral("changed"), 0, LOK_SELTYPE_TEXT, 1, 2, 1,
        3, 2, 7, {}));
    worker.begin(22, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 1, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    worker.begin(23, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_NONE, 1, 2, 1, 3, 2, 7, {}));
    worker.begin(24, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 0, 2, 1, 3, 2, 7, {}));
    worker.begin(25, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 0, {}));
    worker.begin(26, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 1, 1, 1, 3, 2, 7, {}));
    worker.begin(27, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 0, 3, 2, 7, {}));
    worker.begin(28, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, 3, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 4, 2, 7, {}));
    // (e) Missing document context.
    worker.begin(29, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        false, -1, -1, {}, -1, -1, 0, -1, -1, 0, 0, 0, {}));
    // (f) Invalid initial history.
    worker.begin(30, 5, 7, -1, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    expectQuarantine(worker.resolve(
        true, -1, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    // (g) Explicit Core receiptSuccess=false with undoAfter == undoBefore + 1
    //     must quarantine rather than misclassify as applied.
    worker.begin(31, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    worker.receiptSuccess = false;
    worker.receiptWasModified = true;
    expectQuarantine(worker.resolve(
        true, 4, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));
    // (h) INT_MAX undoBefore boundary: zero signed integer overflow UB and
    //     fail-closed quarantine for both wrapped INT_MIN and saturated INT_MAX.
    constexpr int kMaxUndo = std::numeric_limits<int>::max();
    worker.begin(32, 5, 7, kMaxUndo, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    worker.receiptSuccess = true;
    expectQuarantine(worker.resolve(
        true, std::numeric_limits<int>::min(), 0, para, 0, LOK_SELTYPE_TEXT, 1,
        2, 1, 3, 2, 7, {}));
    worker.begin(33, 5, 7, kMaxUndo, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.receiptObserved = true;
    worker.receiptSuccess = true;
    expectQuarantine(worker.resolve(
        true, kMaxUndo, 0, para, 0, LOK_SELTYPE_TEXT, 1, 2, 1, 3, 2, 7, {}));

    // 8. Worker resetAll() cleanup.
    worker.begin(34, 5, 7, 3, 0, 0, LOK_SELTYPE_TEXT, 2, 1, 3, 2, para);
    worker.deadline->start(10000);
    worker.receiptObserved = true;
    worker.resetAll();
    QVERIFY(!worker.pending() && !worker.deadline->isActive() &&
            !worker.receiptObserved && worker.undoBefore == -1 &&
            worker.redoBefore == -1 && worker.paragraphBefore.isEmpty());
    QVERIFY(!worker.multiRowSelectionActive(LOK_SELTYPE_TEXT, table3x2, 2));

    // 9. TableDistributeRowsSessionState lifecycle, Challenge 1 clean no-op,
    //    quarantine, disconnect, and resetAll().
    TableDistributeRowsSessionState session(this);
    QVERIFY(!session.pending() && !session.blocked && !session.multiRowSelected);
    session.multiRowSelected = true;
    session.deadline->start(16000);
    QVERIFY(session.deadline->isActive());
    session.reserve(7, true, true, true, QStringLiteral("Prior edit"));
    QVERIFY(!session.deadline->isActive());
    QVERIFY(session.pending() && session.wasDirty && session.wasConfirmedDirty &&
            session.hadValidatedHistory);
    QCOMPARE(session.dirtyReason, QStringLiteral("Prior edit"));
    session.intent = 42;
    QVERIFY(session.matches(42, 7));
    QVERIFY(!session.matches(0, 7));
    QVERIFY(!session.matches(43, 7));
    QVERIFY(!session.matches(42, 8));
    session.noMutationObserved = true;
    session.clearPending();
    QVERIFY(!session.pending() && !session.blocked &&
            !session.isQuarantined(42) && session.multiRowSelected &&
            !session.noMutationObserved && session.dirtyReason.isEmpty());

    session.reserve(12, false, false, false, {});
    session.intent = 66;
    session.deadline->start(10000);
    session.quarantine(66, QStringLiteral("timed out"));
    QVERIFY(!session.pending() && !session.deadline->isActive() &&
            session.blocked && session.isQuarantined(66) &&
            !session.isQuarantined(65));
    QCOMPARE(session.error, QStringLiteral("timed out"));

    session.reserve(13, false, false, false, {});
    session.intent = 77;
    session.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!session.pending() && session.blocked && session.isQuarantined(77) &&
            !session.multiRowSelected);
    QCOMPARE(session.error, QStringLiteral("helper disconnected"));

    session.resetAll();
    QVERIFY(!session.pending() && !session.blocked &&
            !session.isQuarantined(77) && !session.multiRowSelected &&
            session.error.isEmpty());
  }

};

QTEST_GUILESS_MAIN(WriterDomainStateTests)
#include "WriterDomainStateTests.moc"
