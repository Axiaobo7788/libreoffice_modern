#include "document/writer/links/HyperlinkSessionState.h"
#include "document/writer/references/CurrentFieldUpdateSessionState.h"
#include "document/writer/references/ReferenceSessionState.h"
#include "engine/HyperlinkActions.h"
#include "engine/KitCurrentFieldUpdate.h"
#include "engine/ReferenceActions.h"
#include "engine/writer/links/HyperlinkWorkerState.h"
#include "engine/writer/references/ReferenceWorkerState.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QtTest>

class WriterLinkDomainTests : public QObject {
  Q_OBJECT
private slots:
  void hyperlinkActionsValidation() {
    using namespace lm;
    QVERIFY(hyperlinkInputError(QStringLiteral("LM Link 中文"),
                                "https://example.com/lm?x=1#frag").isEmpty());
    for (const auto &url : {QString(), QStringLiteral("example.com"),
                            QStringLiteral("ftp://example.com/file"),
                            QStringLiteral("https:///missing-host"),
                            QStringLiteral("https://example.com/\n")})
      QVERIFY2(!hyperlinkInputError("text", url).isEmpty(), qPrintable(url));
    QVERIFY(!hyperlinkInputError(QString(), "https://example.com").isEmpty());
    QVERIFY(!hyperlinkInputError(QString(MaximumHyperlinkTextBytes + 1,
                                         QLatin1Char('a')),
                                 "https://example.com").isEmpty());
    QVERIFY(!hyperlinkInputError("text", "https://" +
                                 QString(MaximumHyperlinkUrlBytes, QLatin1Char('a')) +
                                 ".example").isEmpty());
    const auto arguments = QJsonDocument::fromJson(hyperlinkArguments(
        QStringLiteral("LM Link 中文"),
        QStringLiteral("https://example.com/lm?x=1#frag"))).object();
    QCOMPARE(arguments.size(), 2);
    QCOMPARE(arguments.value("Hyperlink.Text").toObject().value("type"),
             QJsonValue("string"));
    QCOMPARE(arguments.value("Hyperlink.Text").toObject().value("value"),
             QJsonValue(QStringLiteral("LM Link 中文")));
    QCOMPARE(arguments.value("Hyperlink.URL").toObject().value("type"),
             QJsonValue("string"));
    QCOMPARE(arguments.value("Hyperlink.URL").toObject().value("value"),
             QJsonValue("https://example.com/lm?x=1#frag"));
    QString targetError;
    QCOMPARE(externalHyperlinkTarget(
                 QByteArray("https://example.com/lm?x=1#frag"),
                 &targetError),
             QUrl("https://example.com/lm?x=1#frag"));
    QVERIFY(targetError.isEmpty());
    const QList<QByteArray> unsafeTargets{
        {},
        QByteArray("ftp://example.com/file"),
        QByteArray("file:///tmp/private"),
        QByteArray("javascript:alert(1)"),
        QByteArray("https://user:secret@example.com/"),
        QByteArray("https:///missing-host"),
        QByteArray("https://example.com/\n"),
        QByteArray("https://example.com/") + QByteArray::fromHex("c328"),
        QByteArray(MaximumHyperlinkUrlBytes + 1, 'x')};
    for (const auto &target : unsafeTargets) {
      targetError.clear();
      QVERIFY2(externalHyperlinkTarget(target, &targetError).isEmpty(),
               target.constData());
      QVERIFY(!targetError.isEmpty());
    }
  }
  void referenceActionsValidation() {
    using namespace lm;
    QVERIFY(referenceTargetError(QStringLiteral("LM_Target_中文")).isEmpty());
    for (const auto &target : {QString(), QStringLiteral("Bad/Target"),
                               QStringLiteral("Bad;Target")})
      QVERIFY(!referenceTargetError(target).isEmpty());
    const auto arguments = QJsonDocument::fromJson(
        pageReferenceArguments(QStringLiteral("LM_Target_中文"))).object();
    QCOMPARE(arguments.size(), 5);
    QCOMPARE(arguments.value("Type").toObject().value("type"),
             QJsonValue("unsigned short"));
    QCOMPARE(arguments.value("Type").toObject().value("value"),
             QJsonValue(BookmarkReferenceFieldType));
    QCOMPARE(arguments.value("SubType").toObject().value("value"),
             QJsonValue(BookmarkReferenceSubtype));
    QCOMPARE(arguments.value("Name").toObject().value("value"),
             QJsonValue(QStringLiteral("LM_Target_中文")));
    QCOMPARE(arguments.value("Content").toObject().value("value"),
             QJsonValue(""));
    QCOMPARE(arguments.value("Format").toObject().value("type"),
             QJsonValue("uint32"));
    QCOMPARE(arguments.value("Format").toObject().value("value"),
             QJsonValue(PageReferenceFormat));
  }
  void currentFieldUpdateContractValidation() {
    using namespace lm;
    QString error;

    const auto writable = parseKitCurrentFieldState(
        R"({"schema":1,"status":"available","viewId":7,"identity":"42","typeId":12,"readOnly":false})",
        7, &error);
    QVERIFY2(writable.has_value(), qPrintable(error));
    QCOMPARE(writable->viewId, 7);
    QCOMPARE(writable->identity, QStringLiteral("42"));
    QCOMPARE(writable->typeId, WriterReferenceFieldTypeId);
    QVERIFY(!writable->readOnly && writable->available);

    const auto readOnly = parseKitCurrentFieldState(
        R"({"schema":1,"status":"available","viewId":7,"identity":"42","typeId":12,"readOnly":true})",
        7, &error);
    QVERIFY2(readOnly.has_value(), qPrintable(error));
    QVERIFY(readOnly->readOnly && !readOnly->available);
    const auto unsupportedType = parseKitCurrentFieldState(
        R"({"schema":1,"status":"available","viewId":7,"identity":"42","typeId":13,"readOnly":false})",
        7, &error);
    QVERIFY2(unsupportedType.has_value(), qPrintable(error));
    QVERIFY(!unsupportedType->available);
    const auto none = parseKitCurrentFieldState(
        R"({"schema":1,"status":"none","viewId":7})", 7, &error);
    QVERIFY2(none.has_value(), qPrintable(error));
    QVERIFY(!none->available && none->identity.isEmpty());
    QVERIFY(parseKitCurrentFieldState(
        R"({"schema":1,"status":"unsupported"})", 7, &error));

    QVERIFY(!parseKitCurrentFieldState(
        R"({"schema":1,"status":"available","viewId":8,"identity":"42","typeId":12,"readOnly":false})",
        7, &error));
    QVERIFY(error.contains(QStringLiteral("view identity")));
    QVERIFY(!parseKitCurrentFieldState(
        R"({"schema":1,"status":"available","viewId":7,"identity":"042","typeId":12,"readOnly":false})",
        7, &error));
    QVERIFY(!parseKitCurrentFieldState(QByteArray(8193, 'x'), 7, &error));

    const auto receipt = [](const QString &status, bool expanded,
                            int undoAfter = 3, bool modifiedAfter = true,
                            const QString &identityAfter = QStringLiteral("42")) {
      QJsonObject object{
          {QStringLiteral("schema"), 1},
          {QStringLiteral("status"), status},
          {QStringLiteral("viewId"), 7},
          {QStringLiteral("identity"), QStringLiteral("42")},
          {QStringLiteral("identityAfter"), identityAfter},
          {QStringLiteral("typeId"), WriterReferenceFieldTypeId},
          {QStringLiteral("expandedChanged"), expanded},
          {QStringLiteral("history"),
           QJsonObject{{QStringLiteral("undoBefore"), 3},
                       {QStringLiteral("undoAfter"), undoAfter},
                       {QStringLiteral("redoBefore"), 1},
                       {QStringLiteral("redoAfter"), 1}}},
          {QStringLiteral("modified"),
           QJsonObject{{QStringLiteral("before"), true},
                       {QStringLiteral("after"), modifiedAfter}}}};
      return QJsonDocument(object).toJson(QJsonDocument::Compact);
    };
    const auto applied = parseKitCurrentFieldUpdateReceipt(
        receipt(QStringLiteral("applied"), true), 7, QStringLiteral("42"),
        &error);
    QVERIFY2(applied.has_value(), qPrintable(error));
    QCOMPARE(applied->status, KitCurrentFieldUpdateStatus::Applied);
    QVERIFY(applied->expandedChanged);
    const auto unchanged = parseKitCurrentFieldUpdateReceipt(
        receipt(QStringLiteral("unchanged"), false), 7,
        QStringLiteral("42"), &error);
    QVERIFY2(unchanged.has_value(), qPrintable(error));
    QCOMPARE(unchanged->status, KitCurrentFieldUpdateStatus::Unchanged);
    QVERIFY(!unchanged->expandedChanged);

    QJsonObject rejectedObject{
        {QStringLiteral("schema"), 1},
        {QStringLiteral("status"), QStringLiteral("stale")},
        {QStringLiteral("viewId"), 7},
        {QStringLiteral("history"),
         QJsonObject{{QStringLiteral("undoBefore"), 3},
                     {QStringLiteral("undoAfter"), 3},
                     {QStringLiteral("redoBefore"), 1},
                     {QStringLiteral("redoAfter"), 1}}},
        {QStringLiteral("modified"),
         QJsonObject{{QStringLiteral("before"), true},
                     {QStringLiteral("after"), true}}}};
    const auto rejected = parseKitCurrentFieldUpdateReceipt(
        QJsonDocument(rejectedObject).toJson(QJsonDocument::Compact), 7,
        QStringLiteral("42"), &error);
    QVERIFY2(rejected.has_value(), qPrintable(error));
    QCOMPARE(rejected->status, KitCurrentFieldUpdateStatus::Rejected);

    rejectedObject.insert(QStringLiteral("status"),
                          QStringLiteral("identity-changed"));
    const auto unsafe = parseKitCurrentFieldUpdateReceipt(
        QJsonDocument(rejectedObject).toJson(QJsonDocument::Compact), 7,
        QStringLiteral("42"), &error);
    QVERIFY2(unsafe.has_value(), qPrintable(error));
    QCOMPARE(unsafe->status, KitCurrentFieldUpdateStatus::Unsafe);

    QVERIFY(!parseKitCurrentFieldUpdateReceipt(
        receipt(QStringLiteral("applied"), true, 4), 7,
        QStringLiteral("42"), &error));
    QVERIFY(error.contains(QStringLiteral("history or modified")));
    QVERIFY(!parseKitCurrentFieldUpdateReceipt(
        receipt(QStringLiteral("applied"), true, 3, false), 7,
        QStringLiteral("42"), &error));
    QVERIFY(!parseKitCurrentFieldUpdateReceipt(
        receipt(QStringLiteral("applied"), true, 3, true,
                QStringLiteral("43")),
        7, QStringLiteral("42"), &error));
    QVERIFY(error.contains(QStringLiteral("identity receipt")));
    QVERIFY(!parseKitCurrentFieldUpdateReceipt(
        receipt(QStringLiteral("applied"), true), 8, QStringLiteral("42"),
        &error));
    QVERIFY(!parseKitCurrentFieldUpdateReceipt(
        receipt(QStringLiteral("applied"), true), 7, QStringLiteral("042"),
        &error));
  }
  void hyperlinkSessionStateLifecycle() {
    lm::HyperlinkSessionState state(this);
    state.enabled = true;
    state.beginInsertion(11, 3, QStringLiteral("Example"),
                         QStringLiteral("https://example.com"));
    state.insertionDeadline->start(10000);
    QVERIFY(state.matchesInsertion(11, 3, QStringLiteral("Example"),
                                   QStringLiteral("https://example.com")));
    QVERIFY(!state.matchesInsertion(11, 4, QStringLiteral("Example"),
                                    QStringLiteral("https://example.com")));
    state.finishInsertion(QStringLiteral("rejected"), true);
    QVERIFY(!state.insertionDeadline->isActive());
    QVERIFY(!state.insertionPending && state.insertionBlocked);
    QCOMPARE(state.insertionError, QStringLiteral("rejected"));

    const QUrl first(QStringLiteral("https://example.com/first"));
    const auto firstRequest = state.beginOpen(first);
    QVERIFY(state.matchesOpen(firstRequest, first));
    const auto secondRequest = state.beginOpen(
        QUrl(QStringLiteral("https://example.com/second")));
    QVERIFY(secondRequest > firstRequest);
    QVERIFY(!state.matchesOpen(firstRequest));
    state.failDisconnected(QStringLiteral("helper stopped"),
                           QStringLiteral("open cancelled"));
    QVERIFY(!state.enabled && state.insertionBlocked);
    QVERIFY(!state.matchesOpen(secondRequest));
    QCOMPARE(state.openError, QStringLiteral("open cancelled"));
    state.resetAll();
    QVERIFY(!state.insertionBlocked && state.insertionError.isEmpty());
  }

  void referenceSessionStateLifecycle() {
    lm::ReferenceSessionState state(this);
    state.enabled = true;
    state.begin(21, 7, QStringLiteral("Target"));
    state.deadline->start(10000);
    QVERIFY(state.matches(21, 7, QStringLiteral("Target")));
    QVERIFY(!state.matches(22, 7, QStringLiteral("Target")));
    state.finish(QStringLiteral("rejected"), true);
    QVERIFY(!state.deadline->isActive());
    QVERIFY(!state.pending && state.blocked);
    QCOMPARE(state.error, QStringLiteral("rejected"));
    state.failDisconnected(QStringLiteral("helper stopped"));
    QVERIFY(!state.enabled && state.blocked);
    state.resetAll();
    QVERIFY(!state.blocked && state.error.isEmpty());
  }

  void currentFieldUpdateSessionStateLifecycle() {
    lm::CurrentFieldUpdateSessionState state(this);
    state.observe(true, 31);
    QVERIFY(state.observedAvailable);
    QCOMPARE(state.observedGeneration, quint64(31));

    const auto first = state.begin(31);
    QVERIFY(first != 0 && state.matches(first, 31));
    QVERIFY(!state.matches(first, 32));
    state.deadline->start(10000);
    state.finish(QString(), false);
    QVERIFY(!state.deadline->isActive());
    QVERIFY(!state.ticket && !state.generation && !state.blocked &&
            state.error.isEmpty());

    const auto second = state.begin(32);
    QVERIFY(second > first && state.matches(second, 32));
    state.failDisconnected(QStringLiteral("helper disconnected"));
    QVERIFY(!state.ticket && !state.generation && state.blocked &&
            !state.observedAvailable);
    QCOMPARE(state.error, QStringLiteral("helper disconnected"));

    state.resetAll();
    QVERIFY(!state.blocked && state.error.isEmpty() &&
            !state.observedAvailable && !state.observedGeneration);
  }

  void hyperlinkWorkerOutcomeOwnership() {
    lm::HyperlinkWorkerState state;
    state.begin(QStringLiteral("Example"),
                QStringLiteral("https://example.com"), 4, 31, 2,
                QByteArrayLiteral("paragraph"), 3, 0);
    QVERIFY(state.matches(31));
    const auto applied = state.resolve(
        3, QByteArrayLiteral("changed"), 3, 0);
    QVERIFY(applied.inserted && !applied.unchanged && applied.error.isEmpty());
    QCOMPARE(state.intent, quint64(0));

    state.begin(QStringLiteral("Example"),
                QStringLiteral("https://example.com"), 5, 32, 3,
                QByteArrayLiteral("paragraph"), 3, 0);
    const auto rejected = state.resolve(
        3, QByteArrayLiteral("paragraph"), 3, 0);
    QVERIFY(!rejected.inserted && rejected.unchanged);
    QVERIFY(rejected.error.contains(QStringLiteral("without changing")));
  }

  void referenceWorkerOutcomeOwnership() {
    lm::ReferenceWorkerState state;
    state.begin(QStringLiteral("Target"), 6, 41, 5,
                QByteArrayLiteral("paragraph"), 4, 0);
    QVERIFY(state.matches(41));
    const auto applied = state.resolve(
        6, QByteArrayLiteral("changed"), 4, 0);
    QVERIFY(applied.inserted && !applied.unchanged && applied.error.isEmpty());
    QCOMPARE(state.intent, quint64(0));

    state.begin(QStringLiteral("Target"), 7, 42, 6,
                QByteArrayLiteral("paragraph"), 4, 0);
    const auto ambiguous = state.resolve(
        6, QByteArrayLiteral("different"), 4, 0);
    QVERIFY(!ambiguous.inserted && !ambiguous.unchanged);
    QVERIFY(ambiguous.error.contains(QStringLiteral("did not confirm")));
  }
};

QTEST_APPLESS_MAIN(WriterLinkDomainTests)
#include "WriterLinkDomainTests.moc"
