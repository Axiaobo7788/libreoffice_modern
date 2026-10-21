#include "document/writer/links/HyperlinkSessionState.h"
#include "document/writer/references/ReferenceSessionState.h"
#include "engine/HyperlinkActions.h"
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

QTEST_MAIN(WriterLinkDomainTests)
#include "WriterLinkDomainTests.moc"
