#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class FormattingTests : public QObject {
  Q_OBJECT
  QTemporaryDir work;
  std::unique_ptr<lm::DocumentSession> session;
  QMap<QString, QString> states;
  QString owned;
  void barrier() {
    QSignalSpy selected(session.get(), &lm::DocumentSession::selectionReady);
    session->requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
  }
  void key(int code) {
    session->key(LOK_KEYEVENT_KEYINPUT, 0, code);
    barrier();
  }
  void open(const QString &name = "formatting validation.odt") {
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    session = std::make_unique<lm::DocumentSession>(config);
    states.clear();
    connect(session.get(), &lm::DocumentSession::commandState, this,
            [this](const QString &uno, const QString &value) {
              states[uno] = value;
              if (uno == ".uno:FontHeight" || uno == ".uno:CharFontName")
                qInfo() << "native formatting state" << uno << value;
            });
    owned = work.path() + "/controlled 中文 font.odt";
    QFile::remove(owned); // Only this test's owned temporary copy.
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                           .dir().filePath(name), owned));
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(), 20000);
    QVERIFY2(session->ready(), qPrintable(session->error()));
    barrier();
  }
private slots:
  void initTestCase() { QVERIFY(work.isValid()); }
  void nativeSelectionAndTypedArguments() {
    open();
    QTRY_COMPARE_WITH_TIMEOUT(states.value(".uno:FontHeight"), QString("12"), 10000);
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Serif"));
    QVERIFY(!session->dirty());
    key(1029 | 0x2000); // Native document end, last uniform paragraph.
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18"));
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Sans"));
    QVERIFY(!session->dirty());
    session->command(".uno:SelectAll");
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("0"));
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString());
    qInfo() << "mixed text context" << session->textContextValid();
    // Official svx.sdi/svxitems.sdi member identities and types.
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})");
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18.5"));
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("0"));
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18.5"));
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    barrier();
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Mono"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString());
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Mono"));
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool());
    QVERIFY(!session->dirty());
    states.clear();
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("18.5"));
    QTRY_COMPARE(states.value(".uno:CharFontName"), QString("Liberation Mono"));
    QVERIFY(!session->dirty());
  }
  void readOnlyRejectsFormatting() {
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    // Core's LOK serializer emits the same defaults for disabled and mixed
    // state. Read-only applicability must come from the document contract.
    QTRY_VERIFY(states.contains(".uno:FontHeight"));
    QTRY_VERIFY(states.contains(".uno:CharFontName"));
    const auto beforeHeight = states.value(".uno:FontHeight");
    const auto beforeFamily = states.value(".uno:CharFontName");
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})");
    session->command(".uno:CharFontName", R"({"CharFontName.FamilyName":{"type":"string","value":"Liberation Mono"}})");
    barrier();
    QCOMPARE(states.value(".uno:FontHeight"), beforeHeight);
    QCOMPARE(states.value(".uno:CharFontName"), beforeFamily);
    QVERIFY(!session->dirty());
  }
  void saveThenFormatAgain() {
    open();
    session->command(".uno:SelectAll"); barrier();
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":18.5}})"); barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy saved(session.get(), &lm::DocumentSession::saved);
    session->save();
    QTRY_VERIFY_WITH_TIMEOUT(saved.size() == 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->command(".uno:FontHeight", R"({"FontHeight.Height":{"type":"float","value":12}})"); barrier();
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("12"));
    QTRY_VERIFY_WITH_TIMEOUT(session->dirty() && !session->dirtyStateUnknown(), 10000);
    const auto secondPath = work.path() + "/saved again 中文.odt";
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
    QTRY_COMPARE(states.value(".uno:FontHeight"), QString("14"));
  }
  void cleanup() { session.reset(); }
};
QTEST_MAIN(FormattingTests)
#include "FormattingTests.moc"
