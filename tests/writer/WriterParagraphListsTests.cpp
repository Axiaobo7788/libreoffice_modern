#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include "document/writer/formatting/ListStructureSessionState.h"
#include "engine/LibreOfficeEngine.h"
#include "engine/writer/formatting/PageColumnsState.h"
#include "tests/support/FaultInjection.h"
#include "tests/support/FixturePaths.h"
#include "tests/support/SessionTestAccess.h"
#include "tests/support/WorkerSessionHarness.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class WriterParagraphListsTests : public QObject {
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
                          : QDir(base).filePath(QStringLiteral("writer-paragraph-lists"));
  }
private slots:
  void initTestCase() { QVERIFY(harness.isValid()); }
  void cleanup() { resetSession(); owned.clear(); }
  void nativeListContract() {
    open();
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("false"));
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("false"));
    QVERIFY(!session->dirty());
    session->command(".uno:SelectAll"); barrier();
    session->command(".uno:DefaultBullet"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("true"));
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("false"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("false"));
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("true"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto evidence = formattingEvidenceDir();
    for (const auto &kind : {QString("bullet"), QString("number"), QString("off")}) {
      if (kind == "number") {
        // Official optional On:boolean sets numbering explicitly; absence
        // toggles the native selection (Writer txtnum.cxx / svx.sdi).
        session->command(".uno:DefaultNumbering", R"({"On":{"type":"boolean","value":true}})"); barrier();
      } else if (kind == "off") {
        session->command(".uno:DefaultNumbering"); barrier();
      }
      QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), kind == "bullet" ? QString("true") : QString("false"));
      QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), kind == "number" ? QString("true") : QString("false"));
      const auto count = saved.size();
      session->save(); QTRY_VERIFY_WITH_TIMEOUT(saved.size() == count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-list-" + kind + ".odt"));
      }
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code);
        QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), kind == "bullet" ? QString("true") : QString("false"));
        QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), kind == "number" ? QString("true") : QString("false"));
      }
      QVERIFY(!session->dirty());
      session->command(".uno:SelectAll"); barrier();
    }
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    session->command(".uno:DefaultBullet"); barrier();
    QVERIFY(!session->dirty());
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("false"));
  }
  void nativeLineSpacingContract() {
    open();
    qInfo() << "initial line-spacing callbacks" << harness.commandStates().value(".uno:SpacePara1")
            << harness.commandStates().value(".uno:SpacePara15") << harness.commandStates().value(".uno:SpacePara2");
    session->command(".uno:SelectAll"); barrier();
    session->command(".uno:SpacePara15"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:SpacePara15"), QString("true"));
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    session->command(".uno:Undo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:SpacePara1"), QString("true"));
    session->command(".uno:Redo"); barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:SpacePara15"), QString("true"));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto evidence = formattingEvidenceDir();
    for (const auto &suffix : {QString("15"), QString("2"), QString("115"), QString("1")}) {
      if (suffix != "15") { session->command(".uno:SpacePara" + suffix); barrier(); }
      for (const auto &known : {QString("1"), QString("15"), QString("2")})
        QTRY_COMPARE(harness.commandStates().value(".uno:SpacePara" + known), suffix == known ? QString("true") : QString("false"));
      const auto count = saved.size();
      session->save(); QTRY_VERIFY_WITH_TIMEOUT(saved.size() == count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-spacing-" + suffix + ".odt"));
      }
      session->open(QUrl::fromLocalFile(owned));
      QVERIFY(harness.commandStates().isEmpty());
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code);
        for (const auto &known : {QString("1"), QString("15"), QString("2")})
          QTRY_COMPARE(harness.commandStates().value(".uno:SpacePara" + known), suffix == known ? QString("true") : QString("false"));
      }
      QVERIFY(!session->dirty());
      session->command(".uno:SelectAll"); barrier();
    }
    qInfo() << "SpacePara115 callback observed" << harness.commandStates().contains(".uno:SpacePara115");
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    session->command(".uno:SpacePara2"); barrier();
    QVERIFY(!session->dirty());
  }
  void lineSpacingRegistryWorkflow() {
    open();
    const QStringList ids{"writer.lineSpacing1", "writer.lineSpacing15", "writer.lineSpacing2"};
    for (const auto &id : ids) {
      auto *command = commands->get(id);
      QVERIFY(command && command->checkable && !command->requiresValue);
      if (!command->stateObserved) {
        QVERIFY(!command->enabled && !commands->trigger(id));
      }
    }
    // Explicit user navigation, not a hidden production bootstrap operation.
    key(1029 | 0x2000); key(1028 | 0x2000);
    for (const auto &id : ids) QTRY_VERIFY(commands->get(id)->enabled);
    QTRY_VERIFY(commands->get(ids[0])->checked);
    QVERIFY(commands->trigger(ids[1])); barrier();
    QTRY_VERIFY(commands->get(ids[1])->checked);
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(ids[2])); barrier();
    QTRY_VERIFY(commands->get(ids[2])->checked);
    session->command(".uno:SelectAll"); barrier();
    for (const auto &id : ids) QTRY_VERIFY(!commands->get(id)->checked);
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    QVERIFY(commands->trigger(ids[0])); barrier();
    QCOMPARE(dispatched.size(), 1);
    QTRY_VERIFY(commands->get(ids[0])->checked && !commands->get(ids[1])->checked && !commands->get(ids[2])->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    key(1028 | 0x2000); QTRY_VERIFY(commands->get(ids[1])->checked);
    key(1029 | 0x2000); QTRY_VERIFY(commands->get(ids[2])->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
      key(code); QTRY_VERIFY(commands->get(ids[0])->checked);
    }
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    QVERIFY(commands->trigger("file.save"));
    QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
      key(code); QTRY_VERIFY(commands->get(ids[0])->checked);
    }
    QVERIFY(!session->dirty());
    // Injected malformed state is a deterministic failure-boundary check;
    // earlier values and save/reopen assertions came from actual Core.
    emit session->commandState(".uno:SpacePara15", "invalid");
    QVERIFY(!commands->get(ids[1])->stateObserved && !commands->get(ids[1])->enabled);
    QVERIFY(!commands->trigger(ids[1]));
    session->close(true);
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->dirty());
  }
  void paragraphAlignmentWorkflow() {
    open("alignment validation.odt");
    const QStringList unos{".uno:LeftPara", ".uno:CenterPara", ".uno:RightPara", ".uno:JustifyPara"};
    const QStringList ids{"writer.alignLeft", "writer.alignCenter", "writer.alignRight", "writer.alignJustify"};
    const auto check = [&](int active) {
      for (int i = 0; i < unos.size(); ++i) {
        QTRY_COMPARE(harness.commandStates().value(unos[i]), i == active ? QString("true") : QString("false"));
        QTRY_VERIFY(commands->get(ids[i])->stateObserved && commands->get(ids[i])->enabled);
        QCOMPARE(commands->get(ids[i])->checked, i == active);
      }
    };
    check(0); QVERIFY(!session->dirty());
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(ids[1])); barrier(); check(1);
    key(1028 | 0x2000); check(0);
    session->command(".uno:SelectAll"); barrier(); check(-1);
    QVERIFY(commands->trigger(ids[3])); barrier(); check(3);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier(); check(-1);
    key(1028 | 0x2000); check(0); key(1029 | 0x2000); check(1);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier(); check(3);
    session->command(".uno:SelectAll"); barrier();
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto evidence = formattingEvidenceDir();
    for (const int index : {3, 1, 2, 0}) {
      session->command(".uno:SelectAll"); barrier();
      QVERIFY(commands->trigger(ids[index])); barrier(); check(index);
      const auto count = saved.size(); session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + QString("/native-alignment-%1.odt").arg(index)));
      }
      session->open(QUrl::fromLocalFile(owned));
      for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier(); check(index);
      for (const int code : {1028 | 0x2000, 1029 | 0x2000}) { key(code); check(index); }
      QVERIFY(!session->dirty());
    }
    // Malformed native state and stale callbacks cannot invent availability.
    emit session->commandState(unos[3], "invalid");
    QVERIFY(!commands->get(ids[3])->enabled && !commands->get(ids[3])->stateObserved && !commands->get(ids[3])->checked);
    QVERIFY(!commands->trigger(ids[3]));
    session->close(true);
    for (const auto &id : ids) QVERIFY(!commands->get(id)->enabled && !commands->get(id)->stateObserved && !commands->get(id)->checked);
    open("readonly formatting.odt"); QVERIFY(session->readOnly());
    for (int i = 0; i < unos.size(); ++i) {
      emit session->commandState(unos[i], "true"); // fault injection, not real readonly state
      QVERIFY(!commands->get(ids[i])->enabled && !commands->trigger(ids[i]));
    }
    QVERIFY(!session->dirty());
  }
  void paragraphDirectionWorkflow() {
    open("alignment validation.odt");
    const QStringList unos{".uno:ParaLeftToRight",
                           ".uno:ParaRightToLeft"};
    const QStringList ids{"writer.directionLtr", "writer.directionRtl"};
    const auto check = [&](int active) {
      for (int i = 0; i < ids.size(); ++i) {
        QTRY_COMPARE(harness.commandStates().value(unos[i]),
                     i == active ? QString("true") : QString("false"));
        auto *action = commands->get(ids[i]);
        QVERIFY(action && action->stateObserved && action->enabled &&
                action->checkable && !action->requiresValue);
        QCOMPARE(action->checked, i == active);
      }
    };
    check(0);
    QVERIFY(!session->dirty());

    // The official SfxBoolItem commands are argument-free. Refuse an
    // invented payload before it can reserve dirty state or reach Core.
    session->command(unos[1], R"({"Direction":{"type":"string","value":"rtl"}})");
    QVERIFY(session->error().contains("does not accept"));
    QVERIFY(!session->dirty());

    QVERIFY(commands->trigger(ids[1]));
    barrier();
    check(1);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("writer.alignRight")->checked);

    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    check(0);
    QTRY_VERIFY(commands->get("writer.alignLeft")->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    check(1);
    QTRY_VERIFY(commands->get("writer.alignRight")->checked);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto evidence = formattingEvidenceDir();
    QMap<QString, QString> snapshots;
    const auto savePhase = [&](const QString &phase) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      const auto snapshot = harness.workPath() + "/native-direction-" + phase + ".odt";
      QFile::remove(snapshot);
      QVERIFY(QFile::copy(owned, snapshot));
      snapshots.insert(phase, snapshot);
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        const auto target = evidence + "/native-direction-" + phase + ".odt";
        QFile::remove(target);
        QVERIFY(QFile::copy(owned, target));
      }
    };
    savePhase("rtl");
    QVERIFY(commands->trigger(ids[0]));
    barrier();
    check(0);
    QTRY_VERIFY(commands->get("writer.alignLeft")->checked);
    savePhase("ltr");
    session->open(QUrl::fromLocalFile(owned));
    for (const auto &id : ids) {
      QVERIFY(!commands->get(id)->enabled &&
              !commands->get(id)->stateObserved);
    }
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    check(0);
    QVERIFY(!session->dirty());
    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_direction.py"),
         snapshots.value("rtl"), snapshots.value("ltr")});
    QVERIFY(oracle.waitForFinished(10000));
    QCOMPARE(oracle.exitStatus(), QProcess::NormalExit);
    QCOMPARE(oracle.exitCode(), 0);

    // Make only the first paragraph RTL. Public LOK does not publish a new
    // direction state for the following mixed selection, so the UI must
    // invalidate both endpoint states instead of presenting a false check.
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(ids[1]));
    barrier();
    check(1);
    key(1028 | 0x2000);
    check(0);
    session->command(".uno:SelectAll");
    barrier();
    QTRY_VERIFY(session->textSelectionValid());
    for (const auto &id : ids) {
      auto *action = commands->get(id);
      QVERIFY(action->stateObserved && action->indeterminate &&
              !action->enabled && !action->checked &&
              !commands->trigger(id));
    }
    QSignalSpy mixedTriggered(commands, &lm::CommandRegistry::triggered);
    QKeyEvent mixedRtlShortcut(QEvent::KeyPress, Qt::Key_D,
                               Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(commands->dispatchKey(&mixedRtlShortcut));
    QCOMPARE(mixedTriggered.size(), 0);

    session->close(true);
    for (const auto &id : ids) {
      QVERIFY(!commands->get(id)->enabled &&
              !commands->get(id)->stateObserved &&
              !commands->get(id)->checked);
    }
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    for (int i = 0; i < ids.size(); ++i) {
      emit session->commandState(unos[i], "true");
      QVERIFY(!commands->get(ids[i])->enabled &&
              !commands->trigger(ids[i]));
    }
    QKeyEvent rtlShortcut(QEvent::KeyPress, Qt::Key_D,
                          Qt::ControlModifier | Qt::ShiftModifier);
    QVERIFY(commands->dispatchKey(&rtlShortcut));
    QVERIFY(!session->dirty());
  }
  void listIndentRegistryWorkflow() {
    open();
    auto *increase = commands->get("writer.indentIncrease");
    auto *decrease = commands->get("writer.indentDecrease");
    QVERIFY(increase && decrease && !increase->checkable && !decrease->checkable);
    key(1029 | 0x2000); key(1028 | 0x2000);
    QTRY_VERIFY(increase->stateObserved && decrease->stateObserved);
    QVERIFY(!increase->enabled && !decrease->enabled);
    QSignalSpy blocked(commands, &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(increase->id) && !commands->trigger(decrease->id));
    QCOMPARE(blocked.size(), 0); QVERIFY(!session->dirty());
    const auto evidence = formattingEvidenceDir();
    // The same official identities change list level, not paragraph margin.
    for (const auto &kind : {QString("bullet"), QString("number")}) {
      open(); increase = commands->get("writer.indentIncrease"); decrease = commands->get("writer.indentDecrease");
      QVERIFY(commands->trigger("edit.selectAll")); barrier();
      auto *list = commands->get(kind == "bullet" ? "writer.bullets" : "writer.numbering");
      QTRY_VERIFY(list->enabled); QVERIFY(commands->trigger(list->id)); barrier();
      QTRY_VERIFY(list->checked && increase->enabled && !decrease->enabled);
      QVERIFY(!commands->trigger(decrease->id));
      QVERIFY(commands->trigger(increase->id)); barrier(); QTRY_VERIFY(decrease->enabled);
      QTRY_VERIFY(commands->get("edit.undo")->enabled); QVERIFY(commands->trigger("edit.undo")); barrier(); QTRY_VERIFY(!decrease->enabled);
      QTRY_VERIFY(commands->get("edit.redo")->enabled); QVERIFY(commands->trigger("edit.redo")); barrier(); QTRY_VERIFY(decrease->enabled);
      QSignalSpy listSaved(session, &lm::DocumentSession::saved);
      QVERIFY(commands->trigger("file.save")); QTRY_VERIFY_WITH_TIMEOUT(!listSaved.isEmpty(), 10000);
      QVERIFY(listSaved.last()[0].toBool() && !session->dirty()); if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + "/native-indent-" + kind + "-level2.odt"));
      }
      session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code); QTRY_VERIFY(list->checked && increase->enabled && decrease->enabled);
      }
      QVERIFY(!session->dirty());
      if (kind == "number") {
        QVERIFY(commands->trigger("edit.selectAll")); barrier();
        for (int level = 2; level <= 9; ++level) {
          QTRY_VERIFY(increase->enabled); QVERIFY(commands->trigger(increase->id)); barrier();
        }
        QTRY_VERIFY(!increase->enabled && decrease->enabled);
        QVERIFY(!commands->trigger(increase->id));
        const auto maxSaved = listSaved.size();
        QVERIFY(commands->trigger("file.save")); QTRY_COMPARE_WITH_TIMEOUT(listSaved.size(), maxSaved + 1, 10000);
        QVERIFY(listSaved.last()[0].toBool() && !session->dirty());
        if (!evidence.isEmpty()) QVERIFY(QFile::copy(owned, evidence + "/native-indent-number-max.odt"));
        session->open(QUrl::fromLocalFile(owned)); QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
        for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
          key(code); QTRY_VERIFY(list->checked && !increase->enabled && decrease->enabled);
        }
        QVERIFY(!session->dirty());
        QVERIFY(commands->trigger(decrease->id)); barrier(); QTRY_VERIFY(increase->enabled);
      }
    }
    emit session->commandState(".uno:IncrementIndent", "invalid");
    QVERIFY(!increase->stateObserved && !increase->enabled);
    session->close(true);
    QVERIFY(!increase->stateObserved && !decrease->stateObserved && !increase->enabled && !decrease->enabled);
    open("readonly list.odt"); QVERIFY(session->readOnly());
    // Disabled readonly slots have an empty native Any; IsActivePayload
    // serializes its default false even though the document contains a list.
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("false"));
    QVERIFY(!commands->get("writer.bullets")->checked);
    for (const auto &id : {"writer.indentIncrease", "writer.indentDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->dirty());
    // Fault injection, not a claim about real readonly checked state. An old
    // writable callback must not bypass this actual document's readonly guard.
    emit session->commandState(".uno:DefaultBullet", "true");
    emit session->commandState(".uno:IncrementIndent", "enabled");
    emit session->commandState(".uno:DecrementIndent", "enabled");
    QVERIFY(commands->get("writer.bullets")->checked);
    for (const auto &id : {"writer.indentIncrease", "writer.indentDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(session->readOnly() && !session->dirty());
  }
  void paragraphSpacingRegistryWorkflow() {
    open();
    auto *increase = commands->get("writer.paragraphSpacingIncrease");
    auto *decrease = commands->get("writer.paragraphSpacingDecrease");
    QVERIFY(increase && decrease && !increase->checkable && !decrease->checkable);
    key(1029 | 0x2000); key(1028 | 0x2000);
    QTRY_VERIFY(increase->enabled && decrease->stateObserved && !decrease->enabled);
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    QVERIFY(!commands->trigger(decrease->id));
    QCOMPARE(dispatched.size(), 0);
    QVERIFY(!session->dirty());
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QSignalSpy results(session, &lm::DocumentSession::commandResult);
    QVERIFY(commands->trigger(increase->id)); barrier();
    QTRY_VERIFY(decrease->enabled && session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(!results.isEmpty());
    for (const auto &row : results) {
      const auto result = QJsonDocument::fromJson(row[0].toByteArray()).object();
      if (result.value("commandName") == increase->uno)
        qInfo() << "spacing dispatch result (not a no-change proof)" << result;
    }
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo")); barrier();
    QTRY_VERIFY(!decrease->enabled);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    QTRY_VERIFY(decrease->enabled && session->dirty() && !session->dirtyStateUnknown());
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto evidence = formattingEvidenceDir();
    for (int step : {1, 2, 1, 0}) {
      if (saved.size() == 1) { QVERIFY(commands->trigger(increase->id)); barrier(); }
      else if (saved.size() > 1) { QVERIFY(commands->trigger(decrease->id)); barrier(); }
      QTRY_VERIFY(increase->enabled && decrease->enabled == (step > 0));
      const auto count = saved.size();
      QVERIFY(commands->trigger("file.save"));
      QTRY_VERIFY_WITH_TIMEOUT(saved.size() == count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      if (!evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned, evidence + QString("/native-paragraph-step-%1-value-%2.odt").arg(count).arg(step)));
      }
      session->open(QUrl::fromLocalFile(owned));
      QVERIFY(!increase->enabled && !decrease->enabled && !increase->stateObserved && !decrease->stateObserved);
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
      for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
        key(code); QTRY_VERIFY(increase->enabled && decrease->enabled == (step > 0));
      }
      QVERIFY(!session->dirty());
      QVERIFY(commands->trigger("edit.selectAll")); barrier();
    }
    // Mixed paragraph margins are disabled by the official GetCurAttr state.
    key(1028 | 0x2000);
    QVERIFY(commands->trigger(increase->id)); barrier();
    QTRY_VERIFY(decrease->enabled);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QTRY_VERIFY(!increase->enabled && !decrease->enabled);
    QVERIFY(!commands->trigger(increase->id) && !commands->trigger(decrease->id));
    open("spacing limit.odt");
    key(1029 | 0x2000); key(1028 | 0x2000);
    // open() replaces the test-owned registry; reacquire its command objects.
    increase = commands->get("writer.paragraphSpacingIncrease");
    decrease = commands->get("writer.paragraphSpacingDecrease");
    QTRY_VERIFY(increase->stateObserved && !increase->enabled && decrease->enabled);
    QVERIFY(!commands->trigger(increase->id) && !session->dirty());
    QVERIFY(commands->trigger(decrease->id)); barrier();
    QTRY_VERIFY(increase->enabled && session->dirty() && !session->dirtyStateUnknown());
    open("readonly formatting.odt");
    QVERIFY(session->readOnly());
    for (const auto &id : {"writer.paragraphSpacingIncrease", "writer.paragraphSpacingDecrease"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->dirty());
  }
  void listRegistryWorkflow() {
    open();
    auto *bullet = commands->get("writer.bullets");
    auto *number = commands->get("writer.numbering");
    QVERIFY(bullet && number && bullet->checkable && number->checkable);
    QTRY_VERIFY(bullet->enabled && number->enabled);
    QVERIFY(bullet->stateObserved && number->stateObserved);
    QVERIFY(!bullet->checked && !number->checked && !session->dirty());
    QSignalSpy dispatched(commands, &lm::CommandRegistry::triggered);
    key(1029 | 0x2000);
    QVERIFY(commands->trigger(bullet->id)); barrier();
    QTRY_VERIFY(bullet->checked);
    QCOMPARE(dispatched.size(), 1);
    key(1028 | 0x2000);
    QTRY_VERIFY(!bullet->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    // Official SelectionHasBullet is false for a nonempty unbulleted
    // paragraph in a mixed selection; it is not an invented mixed flag.
    QTRY_VERIFY(!bullet->checked);
    QVERIFY(commands->trigger(bullet->id)); barrier();
    QTRY_VERIFY(bullet->checked && !number->checked);
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(commands->trigger("edit.undo")); barrier();
    key(1028 | 0x2000); QTRY_VERIFY(!bullet->checked);
    key(1029 | 0x2000); QTRY_VERIFY(bullet->checked);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo")); barrier();
    key(1028 | 0x2000); QTRY_VERIFY(bullet->checked);
    key(1029 | 0x2000); QTRY_VERIFY(bullet->checked);
    QVERIFY(commands->trigger("edit.selectAll")); barrier();
    QVERIFY(commands->trigger(number->id)); barrier();
    QTRY_VERIFY(number->checked && !bullet->checked);
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save(); QTRY_VERIFY_WITH_TIMEOUT(!saved.isEmpty(), 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    session->open(QUrl::fromLocalFile(owned));
    QVERIFY(!bullet->enabled && !number->enabled && !bullet->stateObserved && !number->stateObserved);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    for (int code : {1028 | 0x2000, 1029 | 0x2000}) {
      key(code); QTRY_VERIFY(number->checked && !bullet->checked);
    }
    QVERIFY(!session->dirty());
    session->close();
    QVERIFY(!bullet->enabled && !number->enabled && !bullet->checked && !number->checked);
    session->open(QUrl::fromLocalFile(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir().filePath("readonly formatting.odt")));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000); barrier();
    QVERIFY(session->readOnly() && !bullet->enabled && !number->enabled);
    const int count = dispatched.size();
    QVERIFY(!commands->trigger(bullet->id) && !commands->trigger(number->id));
    QCOMPARE(dispatched.size(), count);
    QVERIFY(!session->dirty());
  }
  void formattingMarksWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("view.formattingMarks");
    QVERIFY(action && action->uno == ".uno:ControlCodes" &&
            action->shortcut == "Ctrl+F10" && action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session->formattingMarksKnown() &&
                                 session->formattingMarksAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);
    QCOMPARE(action->checked, session->formattingMarksVisible());
    const auto bytes = [](const QString &path) {
      QFile file(path);
      return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const auto sourceBytes = bytes(owned);
    QVERIFY(!sourceBytes.isEmpty());
    const auto epoch = session->documentEpoch();
    QVERIFY(!session->setFormattingMarksVisible(
        !session->formattingMarksVisible(), epoch - 1));
    QVERIFY(!session->dirty());

    // Raw JSON cannot bypass the typed boolean/history contract.
    session->command(
        ".uno:ControlCodes",
        R"({"ControlCodes":{"type":"boolean","value":true}})");
    QVERIFY(session->error().contains("typed formatting-marks"));
    QVERIFY(!session->dirty());

    const auto tileRequest = lm::TileRequest{
        "formatting-marks", QRect(0, 0, session->documentSize().width(),
                                   qMin(session->documentSize().width(),
                                        session->documentSize().height())),
        QSize(768, 768)};
    session->setVisibleTiles({tileRequest});
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(tileRequest.key).isNull(), 10000);
    const auto tileHash = [](const QImage &image) {
      return QCryptographicHash::hash(
          QByteArrayView(reinterpret_cast<const char *>(image.constBits()),
                         image.sizeInBytes()),
          QCryptographicHash::Sha256);
    };
    const auto initialHash = tileHash(session->tile(tileRequest.key));
    const bool initial = session->formattingMarksVisible();
    const auto initialRevision = session->revision();
    QSignalSpy finished(session,
                        &lm::DocumentSession::formattingMarksFinished);
    QSignalSpy invalidated(session,
                           &lm::DocumentSession::tileInvalidationObserved);
    QVERIFY(commands->trigger("view.formattingMarks"));
    QVERIFY(session->formattingMarksPending() &&
            session->reviewOperationPending());
    QVERIFY(!action->enabled && !commands->trigger("view.formattingMarks"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 12000);
    QVERIFY2(finished.last()[3].toString().isEmpty(),
             qPrintable(finished.last()[3].toString()));
    QCOMPARE(finished.last()[2].toBool(), !initial);
    QTRY_VERIFY(!session->formattingMarksPending());
    QTRY_COMPARE(session->formattingMarksVisible(), !initial);
    QTRY_COMPARE(action->checked, !initial);
    QVERIFY(action->enabled && session->formattingMarksAvailable());
    QVERIFY(session->revision() > initialRevision && !invalidated.isEmpty());
    QVERIFY(!invalidated.last()[1].toBool());
    QTRY_VERIFY_WITH_TIMEOUT(!session->tile(tileRequest.key).isNull(), 10000);
    QVERIFY(tileHash(session->tile(tileRequest.key)) != initialHash);
    QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled &&
            !commands->get("edit.redo")->enabled);

    QSignalSpy triggered(commands, &lm::CommandRegistry::triggered);
    QKeyEvent shortcut(QEvent::KeyPress, Qt::Key_F10, Qt::ControlModifier);
    QVERIFY(commands->dispatchKey(&shortcut));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QTRY_COMPARE(session->formattingMarksVisible(), initial);
    QCOMPARE(triggered.size(), 1);
    QCOMPARE(triggered.last()[0].toString(), QString("view.formattingMarks"));
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(owned), sourceBytes);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    const auto cleanSavedBytes = bytes(owned);
    QVERIFY(!cleanSavedBytes.isEmpty());
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formattingMarksKnown() && action->enabled);
    QVERIFY(!session->dirty());
    QCOMPARE(bytes(owned), cleanSavedBytes);

    const auto readonly = harness.workPath() + "/formatting marks readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    const auto readonlyBytes = bytes(readonly);
    QVERIFY(!readonlyBytes.isEmpty());
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QTRY_VERIFY(session->formattingMarksKnown());
    QVERIFY(!session->formattingMarksAvailable() && !action->enabled);
    QVERIFY(!commands->trigger("view.formattingMarks"));
    QVERIFY(!session->setFormattingMarksVisible(
        !session->formattingMarksVisible(), session->documentEpoch()));
    QVERIFY(!session->dirty());
    session->close(true);
    QCOMPARE(bytes(readonly), readonlyBytes);

  }
  void listActionWorkflow() {
    const auto verify = [&](const QString &mode) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_action.py"),
                    owned, mode});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto saveAndVerify = [&](const QString &mode) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verify(mode);
      if (const auto evidence = formattingEvidenceDir();
          !evidence.isEmpty()) {
        QVERIFY(QDir().mkpath(evidence));
        QVERIFY(QFile::copy(owned,
                            evidence + "/list-action-" + mode + ".odt"));
      }
    };
    const auto listAtEnd = [&] {
      key(1029 | 0x2000);
      QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("false"));
      QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("true"));
      QTRY_VERIFY(session->listActionAvailable());
    };

    open("number list validation.odt");
    listAtEnd();
    auto *remove = commands->get("writer.removeList");
    auto *restart = commands->get("writer.restartNumbering");
    auto *continuation = commands->get("writer.continueNumbering");
    QVERIFY(remove && restart && continuation && remove->checkable &&
            !restart->checkable && !continuation->checkable);
    QTRY_VERIFY(remove->enabled && restart->enabled && continuation->enabled);
    QVERIFY(!remove->checked && remove->stateObserved &&
            restart->stateObserved && continuation->stateObserved);
    session->command(restart->uno);
    QVERIFY(session->error().contains("typed list-action API"));
    QVERIFY(!session->dirty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->applyListAction(restart->uno, epoch - 1, generation));
    QVERIFY(!session->applyListAction(restart->uno, epoch, generation - 1));
    QSignalSpy restarted(session, &lm::DocumentSession::listActionFinished);
    QVERIFY(commands->trigger(restart->id));
    QVERIFY(session->listActionPending());
    QVERIFY(!session->applyListAction(restart->uno, epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(restarted.size(), 1, 10000);
    QVERIFY2(restarted.last()[3].toBool(),
             qPrintable(restarted.last()[4].toString()));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty() && !session->dirtyStateUnknown());
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
    saveAndVerify("restart");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    listAtEnd();
    verify("restart");
    QVERIFY(!session->dirty());

    open("number list validation.odt");
    listAtEnd();
    remove = commands->get("writer.removeList");
    QSignalSpy removed(session, &lm::DocumentSession::listActionFinished);
    QVERIFY(commands->trigger(remove->id));
    QTRY_COMPARE_WITH_TIMEOUT(removed.size(), 1, 10000);
    QVERIFY2(removed.last()[3].toBool(),
             qPrintable(removed.last()[4].toString()));
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("false"));
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("true"));
    QTRY_VERIFY(!session->dirty());
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("false"));
    QTRY_VERIFY(session->dirty());
    saveAndVerify("remove");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("false"));
    QVERIFY(!session->dirty());
    verify("remove");

    open("separate number lists.odt");
    listAtEnd();
    continuation = commands->get("writer.continueNumbering");
    QSignalSpy continued(session, &lm::DocumentSession::listActionFinished);
    QVERIFY(commands->trigger(continuation->id));
    QTRY_COMPARE_WITH_TIMEOUT(continued.size(), 1, 10000);
    QVERIFY2(continued.last()[3].toBool(),
             qPrintable(continued.last()[4].toString()));
    barrier();
    QTRY_VERIFY(session->dirty() && commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->dirty());
    saveAndVerify("continue");
    session->open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    listAtEnd();
    verify("continue");
    QVERIFY(!session->dirty());

    // Core exposes no callback for whether a prior distinct list exists and
    // even records history when Continue is posted in a single list.  Do not
    // invent that unavailable state.  The worker must still cleanly reject a
    // definite non-list context without dirtying or adding history.
    open("formatting validation.odt");
    key(1029 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultBullet"), QString("false"));
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("false"));
    continuation = commands->get("writer.continueNumbering");
    QVERIFY(!continuation->enabled && !commands->trigger(continuation->id));
    QSignalSpy outsideList(session,
                           &lm::DocumentSession::listActionFinished);
    QVERIFY(session->applyListAction(continuation->uno,
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(outsideList.size(), 1, 10000);
    QVERIFY(!outsideList.last()[3].toBool());
    QVERIFY(outsideList.last()[4].toString().contains("unavailable"));
    QTRY_VERIFY(!session->listActionPending() && !session->dirty() &&
                !session->dirtyStateUnknown());
    QVERIFY(!commands->get("edit.undo")->enabled);

    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly number list.odt");
    QFile readonlyFile(readonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    key(1029 | 0x2000);
    for (const auto &id : {"writer.removeList", "writer.restartNumbering",
                           "writer.continueNumbering"})
      QVERIFY(!commands->get(id)->enabled && !commands->trigger(id));
    QVERIFY(!session->applyListAction(".uno:NumberingStart",
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    session->command(".uno:NumberingStart");
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void listActionNativeGuard() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/list-action-native-profile";
    lm::LibreOfficeEngine native(config,
        std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy results(&native, &lm::LibreOfficeEngine::listActionResult);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir().filePath("readonly number list.odt");
    native.open(readonly, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_VERIFY(!context.isEmpty());
    const auto row = context.last();
    const auto paragraph = QJsonDocument::fromJson(row[1].toByteArray())
                               .object().value("content").toString();
    const int cursor = row[2].toInt();
    native.command(".uno:NumberingStart", {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    native.applyListAction(".uno:NumberingStart", paragraph, cursor, cursor,
                           1, 77, 992);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 10000);
    QCOMPARE(unchanged.size(), 2);
    QVERIFY(!results.last()[4].toBool() &&
            !results.last()[5].toString().isEmpty());
    const auto after = harness.workPath() + "/list native readonly after.odt";
    native.save(after, 700);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[2].toBool());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_action.py"),
                  after, "baseline"});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void paragraphIndentDialogWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.paragraphDialog");
    QVERIFY(action && action->uno == ".uno:ParagraphDialog" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->paragraphIndentsAvailable() && action->enabled);
    key(1028 | 0x2000); // Ctrl+Home, then enter the first paragraph.
    key(1027);
    key(1026 | 0x1000); // Shift+Left: selected paragraph state is not inferred.
    QTRY_VERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    QVERIFY(!session->requestParagraphIndents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());
    key(1027); // Right: restore a collapsed caret in the current paragraph.
    QTRY_VERIFY(session->paragraphIndentsAvailable() && action->enabled);
    QSignalSpy requested(commands,
                         &lm::CommandRegistry::paragraphDialogRequested);
    QVERIFY(commands->trigger("writer.paragraphDialog"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(session,
                        &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy updated(session,
                       &lm::DocumentSession::paragraphIndentsUpdated);
    QVariantMap preparedData;
    quint64 preparationTicket = 0;
    const auto prepare = [&]() {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      preparedData = prepared.last()[3].toMap();
      preparationTicket = prepared.last()[2].toULongLong();
      QVERIFY(preparationTicket && preparedData.value("unit") == "in");
    };
    prepare();
    const auto initial = preparedData;
    const double initialBefore = initial.value("beforeText").toDouble();
    const double initialAbove = initial.value("aboveParagraph").toDouble();
    const double initialBelow = initial.value("belowParagraph").toDouble();
    const int initialLineSpacing = initial.value("lineSpacingIndex").toInt();
    const int initialAlignment = initial.value("alignmentIndex").toInt();
    const bool initialHyphenate =
        initial.value("hyphenateAutomatically").toBool();
    const bool initialBreakEnabled = initial.value("breakEnabled").toBool();
    const int initialBreakType = initial.value("breakTypeIndex").toInt();
    const int initialBreakPosition =
        initial.value("breakPositionIndex").toInt();
    const bool initialAllowSplit =
        initial.value("allowSplitParagraph").toBool();
    const bool initialKeepNext =
        initial.value("keepWithNextParagraph").toBool();
    const bool initialOrphan = initial.value("orphanControl").toBool();
    const bool initialWidow = initial.value("widowControl").toBool();
    const double targetBefore = initialBefore + 0.5 <=
            initial.value("beforeMax").toDouble()
        ? initialBefore + 0.5 : initialBefore - 0.5;
    const double targetAbove = initialAbove + 0.08 <=
            initial.value("aboveMax").toDouble()
        ? initialAbove + 0.08 : qMax(initial.value("aboveMin").toDouble(),
                                    initialAbove - 0.08);
    const double targetBelow = initialBelow + 0.12 <=
            initial.value("belowMax").toDouble()
        ? initialBelow + 0.12 : qMax(initial.value("belowMin").toDouble(),
                                    initialBelow - 0.12);
    const int targetLineSpacing = initialLineSpacing == 3 ? 0 : 3;
    const int targetAlignment = initialAlignment == 2 ? 0 : 2;
    const bool targetHyphenate = !initialHyphenate;
    QVERIFY(!initialBreakEnabled);
    const bool targetBreakEnabled = true;
    const int targetBreakType = initialBreakType == 0 ? 1 : 0;
    const int targetBreakPosition = initialBreakPosition == 0 ? 1 : 0;
    const bool targetAllowSplit = !initialAllowSplit;
    const bool targetKeepNext = !initialKeepNext;
    const bool targetOrphan = !initialOrphan;
    const bool targetWidow = !initialWidow;

    session->command(".uno:LeftRightParaMargin",
                     R"({"LRSpace.TextLeftMargin":{"type":"long","value":1270}})");
    QVERIFY(session->paragraphIndentsError().contains("typed"));
    QVERIFY(!session->dirty());
    QVERIFY(!session->updateParagraphIndentsAndSpacing(
        targetBefore, initial.value("afterText").toDouble(),
        initial.value("firstLine").toDouble(), targetAbove, targetBelow,
        targetLineSpacing, targetAlignment, targetHyphenate,
        targetBreakEnabled, targetBreakType, targetBreakPosition,
        targetAllowSplit,
        targetKeepNext,
        targetOrphan, targetWidow, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket + 1));
    QVERIFY(!session->dirty());

    key(1027); // Move the real caret so the prepared generation becomes stale.
    QVERIFY(!session->updateParagraphIndentsAndSpacing(
        targetBefore, initial.value("afterText").toDouble(),
        initial.value("firstLine").toDouble(), targetAbove, targetBelow,
        targetLineSpacing, targetAlignment, targetHyphenate,
        targetBreakEnabled, targetBreakType, targetBreakPosition,
        targetAllowSplit,
        targetKeepNext,
        targetOrphan, targetWidow, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(!session->dirty());
    prepare();

    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    const auto ticket = preparationTicket;
    const auto updateCount = updated.size();
    QVERIFY(session->updateParagraphIndentsAndSpacing(
        targetBefore, preparedData.value("afterText").toDouble(),
        preparedData.value("firstLine").toDouble(), targetAbove, targetBelow,
        targetLineSpacing, targetAlignment, targetHyphenate,
        targetBreakEnabled, targetBreakType, targetBreakPosition,
        targetAllowSplit,
        targetKeepNext,
        targetOrphan, targetWidow, epoch, generation, ticket));
    QVERIFY(session->paragraphIndentsPending() && session->dirty() &&
            !session->paragraphIndentsAvailable());
    QSignalSpy blockedParagraphSave(session,
                                    &lm::DocumentSession::saved);
    session->save();
    QCOMPARE(blockedParagraphSave.size(), 1);
    QVERIFY(!blockedParagraphSave.last()[0].toBool());
    QVERIFY(!session->savePending() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 15000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[2].toULongLong(), ticket);
    const auto applied = updated.last()[3].toMap();
    QVERIFY(qAbs(applied.value("beforeText").toDouble() - targetBefore) <
            0.006);
    QVERIFY(qAbs(applied.value("aboveParagraph").toDouble() - targetAbove) <
            0.006);
    QVERIFY(qAbs(applied.value("belowParagraph").toDouble() - targetBelow) <
            0.006);
    QCOMPARE(applied.value("lineSpacingIndex").toInt(), targetLineSpacing);
    QCOMPARE(applied.value("alignmentIndex").toInt(), targetAlignment);
    QCOMPARE(applied.value("hyphenateAutomatically").toBool(),
             targetHyphenate);
    QCOMPARE(applied.value("breakEnabled").toBool(), targetBreakEnabled);
    QCOMPARE(applied.value("breakTypeIndex").toInt(), targetBreakType);
    QCOMPARE(applied.value("breakPositionIndex").toInt(),
             targetBreakPosition);
    QCOMPARE(applied.value("allowSplitParagraph").toBool(), targetAllowSplit);
    QCOMPARE(applied.value("keepWithNextParagraph").toBool(), targetKeepNext);
    QCOMPARE(applied.value("orphanControl").toBool(), targetOrphan);
    QCOMPARE(applied.value("widowControl").toBool(), targetWidow);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    QTRY_VERIFY(session->paragraphIndentsAvailable());
    prepare();
    QVERIFY(qAbs(preparedData.value("beforeText").toDouble() -
                 initialBefore) < 0.006);
    QVERIFY(qAbs(preparedData.value("aboveParagraph").toDouble() -
                 initialAbove) < 0.006);
    QVERIFY(qAbs(preparedData.value("belowParagraph").toDouble() -
                 initialBelow) < 0.006);
    QCOMPARE(preparedData.value("lineSpacingIndex").toInt(),
             initialLineSpacing);
    QCOMPARE(preparedData.value("alignmentIndex").toInt(), initialAlignment);
    QCOMPARE(preparedData.value("hyphenateAutomatically").toBool(),
             initialHyphenate);
    QCOMPARE(preparedData.value("breakEnabled").toBool(),
             initialBreakEnabled);
    QCOMPARE(preparedData.value("breakTypeIndex").toInt(), initialBreakType);
    QCOMPARE(preparedData.value("breakPositionIndex").toInt(),
             initialBreakPosition);
    QCOMPARE(preparedData.value("allowSplitParagraph").toBool(),
             initialAllowSplit);
    QCOMPARE(preparedData.value("keepWithNextParagraph").toBool(),
             initialKeepNext);
    QCOMPARE(preparedData.value("orphanControl").toBool(), initialOrphan);
    QCOMPARE(preparedData.value("widowControl").toBool(), initialWidow);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    QTRY_VERIFY(session->paragraphIndentsAvailable());
    prepare();
    QVERIFY(qAbs(preparedData.value("beforeText").toDouble() - targetBefore) <
            0.006);
    QVERIFY(qAbs(preparedData.value("aboveParagraph").toDouble() -
                 targetAbove) < 0.006);
    QVERIFY(qAbs(preparedData.value("belowParagraph").toDouble() -
                 targetBelow) < 0.006);
    QCOMPARE(preparedData.value("lineSpacingIndex").toInt(),
             targetLineSpacing);
    QCOMPARE(preparedData.value("alignmentIndex").toInt(), targetAlignment);
    QCOMPARE(preparedData.value("hyphenateAutomatically").toBool(),
             targetHyphenate);
    QCOMPARE(preparedData.value("breakEnabled").toBool(), targetBreakEnabled);
    QCOMPARE(preparedData.value("breakTypeIndex").toInt(), targetBreakType);
    QCOMPARE(preparedData.value("breakPositionIndex").toInt(),
             targetBreakPosition);
    QCOMPARE(preparedData.value("allowSplitParagraph").toBool(),
             targetAllowSplit);
    QCOMPARE(preparedData.value("keepWithNextParagraph").toBool(),
             targetKeepNext);
    QCOMPARE(preparedData.value("orphanControl").toBool(), targetOrphan);
    QCOMPARE(preparedData.value("widowControl").toBool(), targetWidow);

    QSignalSpy saved(session, &lm::DocumentSession::saved);
    session->save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session->dirty());
    QProcess odfOracle;
    odfOracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_indents.py"),
         owned, QString::number(targetBefore, 'f', 4),
         QString::number(targetAbove, 'f', 4),
         QString::number(targetBelow, 'f', 4),
         QString::number(targetLineSpacing),
         QString::number(targetAlignment), targetHyphenate ? "1" : "0",
         targetBreakEnabled ? "1" : "0", QString::number(targetBreakType),
         QString::number(targetBreakPosition),
         targetAllowSplit ? "1" : "0", targetKeepNext ? "1" : "0",
         targetOrphan ? "1" : "0", targetWidow ? "1" : "0"});
    QVERIFY2(odfOracle.waitForFinished(10000),
             qPrintable(odfOracle.errorString()));
    QVERIFY2(odfOracle.exitStatus() == QProcess::NormalExit &&
                 odfOracle.exitCode() == 0,
             qPrintable(QString::fromUtf8(odfOracle.readAllStandardError())));
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QVERIFY(qAbs(preparedData.value("beforeText").toDouble() - targetBefore) <
            0.006);
    QVERIFY(qAbs(preparedData.value("aboveParagraph").toDouble() -
                 targetAbove) < 0.006);
    QVERIFY(qAbs(preparedData.value("belowParagraph").toDouble() -
                 targetBelow) < 0.006);
    QCOMPARE(preparedData.value("lineSpacingIndex").toInt(),
             targetLineSpacing);
    QCOMPARE(preparedData.value("alignmentIndex").toInt(), targetAlignment);
    QCOMPARE(preparedData.value("hyphenateAutomatically").toBool(),
             targetHyphenate);
    QCOMPARE(preparedData.value("breakEnabled").toBool(), targetBreakEnabled);
    QCOMPARE(preparedData.value("breakTypeIndex").toInt(), targetBreakType);
    QCOMPARE(preparedData.value("breakPositionIndex").toInt(),
             targetBreakPosition);
    QCOMPARE(preparedData.value("allowSplitParagraph").toBool(),
             targetAllowSplit);
    QCOMPARE(preparedData.value("keepWithNextParagraph").toBool(),
             targetKeepNext);
    QCOMPARE(preparedData.value("orphanControl").toBool(), targetOrphan);
    QCOMPARE(preparedData.value("widowControl").toBool(), targetWidow);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    const auto readonly = harness.workPath() + "/paragraph indents readonly 中文.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    QVERIFY(!session->requestParagraphIndents(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());

  }
  void paragraphProportionalSpacingWorkflow() {
    open();
    QSignalSpy prepared(session, &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy updated(session, &lm::DocumentSession::paragraphIndentsUpdated);
    QVariantMap values;
    quint64 ticket = 0;
    const auto prepare = [&] {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      values = prepared.last()[3].toMap();
      ticket = prepared.last()[2].toULongLong();
      QVERIFY(ticket && !values.value("proportionalSpacing").toMap().isEmpty());
    };
    const auto request = [&](int percent, quint64 preparation) {
      return session->updateParagraphIndentsAndSpacing(
          values.value("beforeText").toDouble(), values.value("afterText").toDouble(),
          values.value("firstLine").toDouble(), values.value("aboveParagraph").toDouble(),
          values.value("belowParagraph").toDouble(), 4, values.value("alignmentIndex").toInt(),
          values.value("hyphenateAutomatically").toBool(), values.value("breakEnabled").toBool(),
          values.value("breakTypeIndex").toInt(), values.value("breakPositionIndex").toInt(),
          values.value("allowSplitParagraph").toBool(), values.value("keepWithNextParagraph").toBool(),
          values.value("orphanControl").toBool(), values.value("widowControl").toBool(),
          session->documentEpoch(), session->textContextGeneration(), preparation, percent);
    };
    const auto apply = [&](int percent, int mode) {
      const auto count = updated.size();
      QVERIFY(request(percent, ticket));
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), count + 1, 15000);
      QVERIFY2(updated.last()[4].toBool(),
               qPrintable(updated.last()[5].toString()));
      const auto readback = updated.last()[3].toMap();
      QCOMPARE(readback.value("lineSpacingIndex").toInt(), mode);
      if (mode == 4)
        QCOMPARE(readback.value("proportionalSpacing").toMap().value("percent").toInt(),
                 percent);
      QVERIFY(session->dirty() && !session->recoveryRequired());
    };
    const auto saveAndVerify = [&](int percent) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_indents.py"),
                    QStringLiteral("--proportional"), owned, QString::number(percent)});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    prepare();
    QVERIFY(!request(301, ticket) && !request(137, ticket + 1));
    QVERIFY(!session->dirty() && updated.isEmpty());
    apply(137, 4);
    saveAndVerify(137);
    prepare();
    QVERIFY(!request(137, ticket) && !session->dirty());
    apply(143, 4);
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(values.value("proportionalSpacing").toMap().value("percent").toInt(), 137);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(values.value("proportionalSpacing").toMap().value("percent").toInt(), 143);
    apply(115, 1);
    saveAndVerify(115);
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QCOMPARE(values.value("lineSpacingIndex").toInt(), 1);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
  }
  void paragraphAbsoluteSpacingWorkflow_data() {
    QTest::addColumn<int>("mode");
    QTest::newRow("at-least") << 5;
    QTest::newRow("fixed") << 7;
  }
  void paragraphAbsoluteSpacingWorkflow() {
    QFETCH(int, mode);
    open();
    QSignalSpy prepared(session, &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy changed(session, &lm::DocumentSession::paragraphIndentsUpdated);
    QVariantMap data;
    quint64 ticket = 0;
    const auto prepare = [&] {
      const auto before = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(session->documentEpoch(),
                                               session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), before + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(), qPrintable(prepared.last()[5].toString()));
      data = prepared.last()[3].toMap();
      ticket = prepared.last()[2].toULongLong();
      QVERIFY(ticket && !data.value("absoluteSpacing").toMap().isEmpty());
    };
    const auto apply = [&](int length, quint64 requestedTicket, int percent = 0) {
      return session->updateParagraphIndentsAndSpacing(
          data.value("beforeText").toDouble(), data.value("afterText").toDouble(),
          data.value("firstLine").toDouble(), data.value("aboveParagraph").toDouble(),
          data.value("belowParagraph").toDouble(), mode, data.value("alignmentIndex").toInt(),
          data.value("hyphenateAutomatically").toBool(), data.value("breakEnabled").toBool(),
          data.value("breakTypeIndex").toInt(), data.value("breakPositionIndex").toInt(),
          data.value("allowSplitParagraph").toBool(), data.value("keepWithNextParagraph").toBool(),
          data.value("orphanControl").toBool(), data.value("widowControl").toBool(),
          session->documentEpoch(), session->textContextGeneration(), requestedTicket,
          percent, length);
    };
    const auto readback = [&](const QVariantMap &value, int expectedLength) {
      QCOMPARE(value.value("lineSpacingIndex").toInt(), mode);
      QCOMPARE(value.value("absoluteSpacing").toMap().value("hundredths").toInt(),
               expectedLength);
    };
    const auto save = [&](int length) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_paragraph_indents.py"),
                    QStringLiteral("--absolute"), owned, QString::number(mode),
                    QString::number(length)});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit && oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    prepare();
    QVERIFY(!apply(28, ticket + 1));
    QVERIFY(!apply(28, ticket, 137));
    QVERIFY(!apply(-2, ticket));
    QVERIFY(!apply(data.value("absoluteSpacing").toMap().value("maximum").toInt() + 1,
                   ticket));
    if (mode == 7)
      QVERIFY(!apply(0, ticket));
    QVERIFY(changed.isEmpty() && !session->dirty());
    QVERIFY(apply(28, ticket));
    QTRY_COMPARE_WITH_TIMEOUT(changed.size(), 1, 15000);
    QVERIFY2(changed.last()[4].toBool(), qPrintable(changed.last()[5].toString()));
    readback(changed.last()[3].toMap(), 28);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    save(28);

    prepare();
    readback(data, 28);
    QVERIFY(!apply(28, ticket));
    QVERIFY(!session->dirty());
    QVERIFY(apply(42, ticket));
    QTRY_COMPARE_WITH_TIMEOUT(changed.size(), 2, 15000);
    QVERIFY2(changed.last()[4].toBool(), qPrintable(changed.last()[5].toString()));
    readback(changed.last()[3].toMap(), 42);
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    readback(data, 28);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    readback(data, 42);
    save(42);
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    readback(data, 42);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
  }
  void paragraphTabStopWorkflow() {
    open();
    QSignalSpy prepared(session,
                       &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy updated(session,
                      &lm::DocumentSession::paragraphIndentsUpdated);
    quint64 ticket = 0;
    QVariantList positions;
    int limit = 0;
    const auto prepare = [&] {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->paragraphIndentsAvailable(), 10000);
      QVERIFY(session->requestParagraphIndents(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 15000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      ticket = prepared.last()[2].toULongLong();
      const auto tabStops = prepared.last()[3].toMap().value("tabStops").toMap();
      positions = tabStops.value("positions").toList();
      limit = tabStops.value("maximumHundredths").toInt();
      QVERIFY(ticket && limit >= 200);
    };
    const auto apply = [&](int position, const QVariantList &expected) {
      const auto count = updated.size();
      QVERIFY(session->addParagraphTabStop(
          position, session->documentEpoch(), session->textContextGeneration(),
          ticket));
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), count + 1, 15000);
      QVERIFY2(updated.last()[4].toBool(),
               qPrintable(updated.last()[5].toString()));
      QCOMPARE(updated.last()[2].toULongLong(), ticket);
      QCOMPARE(updated.last()[3].toMap().value("tabStops").toMap()
                   .value("positions").toList(), expected);
      QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
              !session->recoveryRequired());
    };
    const auto saveAndVerify = [&](const QStringList &expected) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   QStringList{QStringLiteral(LM_TEST_SCRIPTS
                                              "/verify_paragraph_tabs.py"),
                               owned} + expected);
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    prepare();
    QVERIFY(positions.isEmpty());
    const auto epoch = session->documentEpoch();
    const auto generation = session->textContextGeneration();
    QVERIFY(!session->addParagraphTabStop(0, epoch, generation, ticket));
    QVERIFY(!session->addParagraphTabStop(limit + 1, epoch, generation, ticket));
    QVERIFY(!session->addParagraphTabStop(125, epoch, generation, ticket + 1));
    key(1027);
    QTRY_VERIFY(session->textContextGeneration() != generation);
    QVERIFY(!session->addParagraphTabStop(125, epoch, generation, ticket));
    QVERIFY(!session->dirty() && updated.isEmpty());
    prepare();
    apply(125, {125});
    saveAndVerify({"1.25"});

    prepare();
    QCOMPARE(positions, QVariantList{125});
    QVERIFY(!session->addParagraphTabStop(
        125, session->documentEpoch(), session->textContextGeneration(),
        ticket));
    QVERIFY(!session->dirty());
    apply(200, (QVariantList{125, 200}));
    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(positions, QVariantList{125});
    QTRY_VERIFY(!session->dirty() && commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(positions, (QVariantList{125, 200}));
    saveAndVerify({"1.25", "2"});

    const auto previousTicket = ticket;
    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QVERIFY(!session->addParagraphTabStop(250, epoch, generation, previousTicket));
    prepare();
    QCOMPARE(positions, (QVariantList{125, 200}));
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    const auto remove = [&](int position, quint64 token) {
      return session->removeParagraphTabStop(
          position, session->documentEpoch(), session->textContextGeneration(),
          token);
    };
    const auto applyRemoval = [&](int position, const QVariantList &expected) {
      const auto count = updated.size();
      QVERIFY(remove(position, ticket));
      QTRY_COMPARE_WITH_TIMEOUT(updated.size(), count + 1, 15000);
      QVERIFY2(updated.last()[4].toBool(), qPrintable(updated.last()[5].toString()));
      QCOMPARE(updated.last()[3].toMap().value("tabStops").toMap()
                   .value("positions").toList(), expected);
      QVERIFY(session->dirty() && !session->dirtyStateUnknown());
    };
    QVERIFY(!remove(150, ticket) && !remove(200, ticket + 1));
    QVERIFY(!session->dirty());
    applyRemoval(200, {125});
    saveAndVerify({"1.25"});

    barrier();
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(positions, (QVariantList{125, 200}));
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(positions, QVariantList{125});
    applyRemoval(125, {});
    saveAndVerify({});
    session->open(QUrl::fromLocalFile(owned),true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(),20000);
    barrier();
    prepare();
    QVERIFY(positions.isEmpty() && !session->dirty());
    QVERIFY(!remove(125,ticket));
  }
  void pageColumnsWorkflow() {
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.pageColumns");
    QVERIFY(action && action->uno == ".uno:FormatColumns" &&
            !action->checkable && !action->requiresValue);
    QTRY_VERIFY(session->pageColumnsAvailable() && action->enabled);

    key(1028 | 0x2000); // Ctrl+Home, then use a collapsed text caret.
    key(1027);
    key(1026 | 0x1000); // Selected text is deliberately outside page-style v1.
    QTRY_VERIFY(!session->pageColumnsAvailable() && !action->enabled);
    QVERIFY(!session->requestPageColumns(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());
    key(1027);
    QTRY_VERIFY(session->pageColumnsAvailable() && action->enabled);

    QSignalSpy requested(commands,
                         &lm::CommandRegistry::pageColumnsDialogRequested);
    QVERIFY(commands->trigger("writer.pageColumns"));
    QCOMPARE(requested.size(), 1);
    QSignalSpy prepared(session,
                        &lm::DocumentSession::pageColumnsPrepared);
    QSignalSpy updated(session,
                       &lm::DocumentSession::pageColumnsUpdated);
    QVariantMap preparedData;
    quint64 preparationTicket = 0;
    const auto prepare = [&]() {
      const auto count = prepared.size();
      QTRY_VERIFY_WITH_TIMEOUT(session->pageColumnsAvailable(), 10000);
      QVERIFY(session->requestPageColumns(
          session->documentEpoch(), session->textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), count + 1, 20000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      preparedData = prepared.last()[3].toMap();
      preparationTicket = prepared.last()[2].toULongLong();
      QVERIFY(preparationTicket && lm::pageColumnsDataValid(preparedData));
    };
    prepare();
    const int initialCount = preparedData.value("count").toInt();
    QVERIFY(initialCount >= 1 && initialCount <= 3);
    const int targetCount = initialCount == 2 ? 3 : 2;
    QCOMPARE(preparedData.value("automaticWidth").toBool(), true);
    QVERIFY(!preparedData.value("applyLabel").toString().isEmpty());

    session->command(".uno:FormatColumns", {});
    QVERIFY(session->pageColumnsError().contains("typed"));
    QVERIFY(!session->dirty());
    QVERIFY(!session->updatePageColumns(
        targetCount, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket + 1));
    QVERIFY(!session->dirty());
    key(1027); // Invalidate the native generation before using the ticket.
    QVERIFY(!session->updatePageColumns(
        targetCount, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(!session->dirty());
    prepare();

    const auto updateCount = updated.size();
    QVERIFY(session->updatePageColumns(
        targetCount, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(session->pageColumnsPending() && session->dirty() &&
            !session->pageColumnsAvailable());
    QSignalSpy blockedSave(session, &lm::DocumentSession::saved);
    session->save();
    QCOMPARE(blockedSave.size(), 1);
    QVERIFY(!blockedSave.last()[0].toBool() && session->dirty());
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), updateCount + 1, 30000);
    QVERIFY2(updated.last()[4].toBool(),
             qPrintable(updated.last()[5].toString()));
    QCOMPARE(updated.last()[3].toMap().value("count").toInt(), targetCount);
    QVERIFY(session->dirty() && !session->dirtyStateUnknown() &&
            !session->recoveryRequired());

    const auto baseline = harness.workPath() + "/page-columns-baseline.odt";
    const auto applied = harness.workPath() + "/page-columns-applied.odt";
    const auto undone = harness.workPath() + "/page-columns-undone.odt";
    const auto redone = harness.workPath() + "/page-columns-redone.odt";
    QVERIFY(QFile::copy(QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                            .dir().filePath("mixed script formatting.odt"),
                        baseline));
    QSignalSpy saved(session, &lm::DocumentSession::saved);
    const auto saveSnapshot = [&](const QString &path) {
      const auto count = saved.size();
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), count + 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      QFile::remove(path);
      QVERIFY(QFile::copy(owned, path));
    };
    saveSnapshot(applied);
    QTRY_VERIFY(commands->get("edit.undo")->enabled);
    QVERIFY(commands->trigger("edit.undo"));
    barrier();
    prepare();
    QCOMPARE(preparedData.value("count").toInt(), initialCount);
    saveSnapshot(undone);
    QTRY_VERIFY(commands->get("edit.redo")->enabled);
    QVERIFY(commands->trigger("edit.redo"));
    barrier();
    prepare();
    QCOMPARE(preparedData.value("count").toInt(), targetCount);
    saveSnapshot(redone);

    session->open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    prepare();
    QCOMPARE(preparedData.value("count").toInt(), targetCount);
    QVERIFY(!session->dirty() && !session->recoveryRequired());

    QProcess oracle;
    oracle.start(
        QStringLiteral(LM_PYTHON_EXECUTABLE),
        {QStringLiteral(LM_TEST_SCRIPTS "/verify_page_columns.py"),
         baseline, QString::number(initialCount), applied,
         QString::number(targetCount), undone, QString::number(initialCount),
         redone, QString::number(targetCount), owned,
         QString::number(targetCount)});
    QVERIFY2(oracle.waitForFinished(10000), qPrintable(oracle.errorString()));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             qPrintable(QString::fromUtf8(oracle.readAllStandardError())));

    if (const auto evidence =
            formattingEvidenceDir();
        !evidence.isEmpty()) {
      QVERIFY(QDir().mkpath(evidence));
      for (const auto &path : {baseline, applied, undone, redone}) {
        const auto target = evidence + "/" + QFileInfo(path).fileName();
        QFile::remove(target);
        QVERIFY(QFile::copy(path, target));
      }
    }

    const auto readonly = harness.workPath() + "/page columns readonly.odt";
    QProcess copy;
    copy.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
               {QStringLiteral(LM_TEST_SCRIPTS
                               "/verify_table_insertion.py"),
                "--readonly-copy", owned, readonly});
    QVERIFY(copy.waitForFinished(10000) && copy.exitCode() == 0);
    session->open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session->ready() && session->readOnly(), 20000);
    barrier();
    QVERIFY(!session->pageColumnsAvailable() && !action->enabled);
    QVERIFY(!session->requestPageColumns(
        session->documentEpoch(), session->textContextGeneration()));
    QVERIFY(!session->dirty());

  }
  void listStructureWorkflow() {
    const auto createFixtures = [&](const QString &writablePath,
                                    const QString &readonlyPath) {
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
                 {QStringLiteral("-c"), script, writablePath, readonlyPath});
      QVERIFY(proc.waitForFinished(10000));
      QVERIFY2(proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0,
               proc.readAllStandardError().constData());
    };
    const auto openLocal = [&](const QString &sourcePath, const QString &tag,
                               bool copyFile = true) {
      createEmptySession(QStringLiteral("list-structure-") + tag);
      if (copyFile) {
        owned = harness.workPath() + "/list-structure-" + tag + ".odt";
        QFile::remove(owned);
        QVERIFY(QFile::copy(sourcePath, owned));
      } else {
        owned = sourcePath;
      }
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready() || !session->error().isEmpty(),
                               20000);
      QVERIFY2(session->ready(), qPrintable(session->error()));
      barrier();
    };
    const auto focusText = [&](const QString &needle) {
      QSignalSpy found(session, &lm::DocumentSession::findFinished);
      QVERIFY(session->findLiteral(needle, false, true,
                                   session->documentEpoch()));
      QTRY_COMPARE_WITH_TIMEOUT(found.size(), 1, 10000);
      QVERIFY2(found.last()[2].toBool(), qPrintable(needle));
      barrier();
    };
    const auto verifyOracle = [&](const QString &mode) {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_structure.py"),
                    owned, mode});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                   oracle.exitCode() == 0,
               oracle.readAllStandardError().constData());
    };
    const auto saveAndVerify = [&](const QString &mode) {
      QSignalSpy saved(session, &lm::DocumentSession::saved);
      session->save();
      QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
      QVERIFY(saved.last()[0].toBool() && !session->dirty());
      verifyOracle(mode);
    };

    const QString baseWritable = harness.workPath() + "/list-structure-base.odt";
    const QString baseReadonly = harness.workPath() + "/list-structure-readonly.odt";
    createFixtures(baseWritable, baseReadonly);
    {
      QProcess oracle;
      oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                   {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_structure.py"),
                    baseWritable, QStringLiteral("baseline")});
      QVERIFY(oracle.waitForFinished(10000));
      QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    }

    const QStringList allIds{
        QStringLiteral("writer.listPromote"),
        QStringLiteral("writer.listDemote"),
        QStringLiteral("writer.listPromoteSubLevels"),
        QStringLiteral("writer.listDemoteSubLevels"),
        QStringLiteral("writer.listInsertUnnumbered"),
    };

    // 1. Plain paragraph & mixed plain+list selection disable all 5; level 0
    //    demote + Undo/Redo + Save + Reopen + ODF oracle.
    openLocal(baseWritable, QStringLiteral("demote"));
    focusText(QStringLiteral("PLAIN_P1"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DefaultBullet")),
                 QStringLiteral("false"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("false"));
    for (const auto &id : allIds) {
      QVERIFY(!commands->get(id)->enabled);
      QVERIFY(!commands->trigger(id));
    }
    QVERIFY(!session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                          session->documentEpoch(),
                                          session->textContextGeneration()));
    QVERIFY(!session->dirty());

    focusText(QStringLiteral("PLAIN_MID"));
    key(1028);
    key(1024 | 0x1000); // Shift+Down spans plain + NUM_L0_1
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DefaultBullet")),
                 QStringLiteral("false"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("false"));
    for (const auto &id : allIds)
      QVERIFY(!commands->get(id)->enabled);

    focusText(QStringLiteral("BULL_L0_A"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DefaultBullet")),
                 QStringLiteral("true"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DecrementIndent")),
                 QStringLiteral("disabled"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:IncrementIndent")),
                 QStringLiteral("enabled"));
    QVERIFY(!commands->get(QStringLiteral("writer.listPromote"))->enabled);
    QVERIFY(!commands->get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);

    // Raw UNO command rejection keeps document clean.
    session->command(QStringLiteral(".uno:DecrementLevel"));
    QVERIFY(session->listStructureError().contains(QStringLiteral("validated")));
    QVERIFY(!session->dirty());

    {
      QSignalSpy finished(session,
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listDemote")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool() && !finished.last()[4].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QTRY_VERIFY(session->dirty() && !session->dirtyStateUnknown());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      QTRY_VERIFY(session->dirty());
      saveAndVerify(QStringLiteral("demote_a"));
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      verifyOracle(QStringLiteral("demote_a"));
      QVERIFY(!session->dirty());
    }

    // 2. Promote Outline Level (.uno:IncrementLevel) on BULL_L1_A1.
    openLocal(baseWritable, QStringLiteral("promote"));
    focusText(QStringLiteral("BULL_L1_A1"));
    QTRY_VERIFY(commands->get(QStringLiteral("writer.listPromote"))->enabled);
    {
      QSignalSpy finished(session,
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listPromote")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      QTRY_VERIFY(session->dirty());
      saveAndVerify(QStringLiteral("promote_a1"));
      session->open(QUrl::fromLocalFile(owned));
      QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
      barrier();
      verifyOracle(QStringLiteral("promote_a1"));
    }

    // 3. Demote Outline Level with Subpoints (.uno:DecrementSubLevels) on BULL_L0_A.
    openLocal(baseWritable, QStringLiteral("demote-sub"));
    focusText(QStringLiteral("BULL_L0_A"));
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    {
      QSignalSpy finished(session,
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listDemoteSubLevels")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      saveAndVerify(QStringLiteral("demote_sublevels"));
    }

    // 4. Promote Outline Level with Subpoints (.uno:IncrementSubLevels) on NUM_L1_1a.
    openLocal(baseWritable, QStringLiteral("promote-sub"));
    focusText(QStringLiteral("NUM_L1_1a"));
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    {
      QSignalSpy finished(session,
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listPromoteSubLevels")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(!session->dirty());
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      saveAndVerify(QStringLiteral("promote_sublevels"));
    }

    // 5. Insert Unnumbered Entry (.uno:InsertNeutralParagraph) on BULL_L1_A1.
    openLocal(baseWritable, QStringLiteral("unnumbered"));
    focusText(QStringLiteral("BULL_L1_A"));
    key(1027); // Collapses selection to end of BULL_L1_A1.
    key(1026); // Places caret right after 'BULL_L1_A', before '1'.
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);
    {
      QSignalSpy finished(session,
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listInsertUnnumbered")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY2(finished.last()[3].toBool(),
               qPrintable(finished.last()[5].toString()));
      barrier();
      QVERIFY(session->dirty());
      saveAndVerify(QStringLiteral("insert_unnumbered"));
      QTRY_VERIFY(commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.undo")));
      barrier();
      QTRY_VERIFY(session->dirty());
      saveAndVerify(QStringLiteral("baseline"));
      QTRY_VERIFY(commands->get(QStringLiteral("edit.redo"))->enabled);
      QVERIFY(commands->trigger(QStringLiteral("edit.redo")));
      barrier();
      QTRY_VERIFY(session->dirty() &&
                  commands->get(QStringLiteral("edit.undo"))->enabled);
    }

    // 6. DEEP_L9 disables demote; DEEP_L8 DecrementSubLevels resolves as clean
    //    unchanged no-op without dirtying or quarantining.
    openLocal(baseWritable, QStringLiteral("deep-boundary"));
    focusText(QStringLiteral("DEEP_L9"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("true"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:IncrementIndent")),
                 QStringLiteral("disabled"));
    QVERIFY(!commands->get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(
        !commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands->get(QStringLiteral("writer.listPromote"))->enabled);

    focusText(QStringLiteral("DEEP_L8"));
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:IncrementIndent")),
                 QStringLiteral("enabled"));
    QTRY_VERIFY(
        commands->get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    {
      QSignalSpy finished(session,
                          &lm::DocumentSession::listStructureFinished);
      QVERIFY(commands->trigger(QStringLiteral("writer.listDemoteSubLevels")));
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
      QVERIFY(!finished.last()[3].toBool() && finished.last()[4].toBool());
      QVERIFY(!finished.last()[5].toString().isEmpty());
      barrier();
      QVERIFY(!session->dirty() && !session->dirtyStateUnknown());
      QVERIFY(!session->recoveryRequired());
      QVERIFY(!commands->get(QStringLiteral("edit.undo"))->enabled);
      QVERIFY(session->listStructureAvailable(
          QStringLiteral(".uno:IncrementLevel")));
    }

    // 7. LoadReadonly disables all 5 and keeps file byte-for-byte invariant.
    QFile readonlyFile(baseReadonly);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    const auto readonlyBytes = readonlyFile.readAll();
    readonlyFile.close();
    openLocal(baseReadonly, QStringLiteral("readonly"), false);
    QVERIFY(session->readOnly());
    focusText(QStringLiteral("BULL_L1_A1"));
    for (const auto &id : allIds) {
      QVERIFY(!commands->get(id)->enabled);
      QVERIFY(!commands->trigger(id));
    }
    QVERIFY(!session->applyListStructure(QStringLiteral(".uno:IncrementLevel"),
                                          session->documentEpoch(),
                                          session->textContextGeneration()));
    session->command(QStringLiteral(".uno:IncrementLevel"));
    QVERIFY(!session->dirty());
    session->close(true);
    QVERIFY(readonlyFile.open(QIODevice::ReadOnly));
    QCOMPARE(readonlyFile.readAll(), readonlyBytes);
  }
  void listStructureNativeGuard() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/list-structure-native-profile";
    lm::LibreOfficeEngine native(
        config, std::make_shared<std::atomic<quint64>>(0));
    QSignalSpy opened(&native, &lm::LibreOfficeEngine::opened);
    QSignalSpy context(&native, &lm::LibreOfficeEngine::textContext);
    QSignalSpy unchanged(&native, &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy results(&native, &lm::LibreOfficeEngine::listStructureResult);
    QSignalSpy saved(&native, &lm::LibreOfficeEngine::saved);
    QSignalSpy shutdown(&native, &lm::LibreOfficeEngine::shutdownComplete);
    const auto readonly = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                              .dir()
                              .filePath(QStringLiteral("readonly number list.odt"));
    native.open(readonly, 77);
    QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, 20000);
    native.key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    QTRY_VERIFY(!context.isEmpty());
    const auto row = context.last();
    const auto paragraph = QJsonDocument::fromJson(row[1].toByteArray())
                               .object()
                               .value(QStringLiteral("content"))
                               .toString();
    const int cursor = row[2].toInt();
    native.command(QStringLiteral(".uno:DecrementLevel"), {}, 991);
    QTRY_COMPARE_WITH_TIMEOUT(unchanged.size(), 1, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 1, 10000);
    QVERIFY(!results.last()[4].toBool() && !results.last()[5].toBool());
    native.applyListStructure(QStringLiteral(".uno:DecrementLevel"), paragraph,
                              cursor, cursor, 1, 77, 992);
    QTRY_COMPARE_WITH_TIMEOUT(results.size(), 2, 10000);
    QCOMPARE(unchanged.size(), 2);
    QVERIFY(!results.last()[4].toBool() && results.last()[5].toBool() &&
            !results.last()[6].toString().isEmpty());
    const auto after = harness.workPath() + "/list structure native readonly after.odt";
    native.save(after, 700);
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[2].toBool());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_list_action.py"),
                  after, QStringLiteral("baseline")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0, oracle.readAllStandardError().constData());
    native.shutdown();
    QTRY_COMPARE_WITH_TIMEOUT(shutdown.size(), 1, 5000);
    QVERIFY(shutdown.last()[0].toBool());
  }
  void paragraphDirectionJsonStateIsBounded() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/paragraph-direction-state-profile";
    lm::DocumentSession owned(config);
    QSignalSpy states(&owned, &lm::DocumentSession::commandState);

    lm::test::SessionTestAccess::handleCallback(owned,
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ParaLeftToRight","disabled":"false","state":"false"})");
    QCOMPARE(states.size(), 0);
    lm::test::SessionTestAccess::handleCallback(owned,
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ParaLeftToRight","disabled":true,"state":"true"})");
    QCOMPARE(states.size(), 1);
    QCOMPARE(states.last()[0].toString(), QString(".uno:ParaLeftToRight"));
    QCOMPARE(states.last()[1].toString(), QString("disabled"));
    lm::test::SessionTestAccess::handleCallback(owned,
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:ParaRightToLeft","disabled":false,"state":"false"})");
    QCOMPARE(states.size(), 2);
    QCOMPARE(states.last()[0].toString(), QString(".uno:ParaRightToLeft"));
    QCOMPARE(states.last()[1].toString(), QString("false"));
    lm::test::SessionTestAccess::handleCallback(owned,
        LOK_CALLBACK_STATE_CHANGED,
        R"({"commandName":".uno:Unrelated","disabled":false,"state":"true"})");
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED, QByteArrayLiteral("{"));
    QCOMPARE(states.size(), 2);
  }
  void listActionCrashRecovery() {
    open("separate number lists.odt");
    key(1029 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(".uno:DefaultNumbering"), QString("true"));
    QTRY_VERIFY(session->listActionAvailable());
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session, &lm::DocumentSession::listActionFinished);
    QVERIFY(session->applyListAction(".uno:ContinueNumbering",
                                     session->documentEpoch(),
                                     session->textContextGeneration()));
    QVERIFY(session->listActionPending() && session->dirty());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[4].toString().isEmpty());
    QVERIFY(!session->listActionPending() && !session->listActionAvailable());
    const auto recovered = harness.workPath() + "/list action recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    QTRY_VERIFY(session->listActionAvailable());
    QVERIFY(session->engineProcessId() > 0 && session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void listStructureCrashRecovery() {
    open(QStringLiteral("number list validation.odt"));
    key(1029 | 0x2000);
    QTRY_COMPARE(harness.commandStates().value(QStringLiteral(".uno:DefaultNumbering")),
                 QStringLiteral("true"));
    QTRY_VERIFY(session->listStructureAvailable(
        QStringLiteral(".uno:DecrementLevel")));
#ifdef Q_OS_UNIX
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    QSignalSpy finished(session,
                        &lm::DocumentSession::listStructureFinished);
    QVERIFY(session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                        session->documentEpoch(),
                                        session->textContextGeneration()));
    QVERIFY(session->listStructurePending() && session->dirty() &&
            session->exclusiveDocumentOperationPending());
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready() && session->recoveryRequired(),
                             10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    QVERIFY(!finished.last()[5].toString().isEmpty());
    QVERIFY(!session->listStructurePending() &&
            !session->listStructureAvailable(
                QStringLiteral(".uno:DecrementLevel")));
    const auto recovered = harness.workPath() + "/list structure recovery.odt";
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    key(1029 | 0x2000);
    QTRY_VERIFY(session->listStructureAvailable(
        QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
#endif
  }
  void formattingMarksCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    QSignalSpy finished(session,
                        &lm::DocumentSession::formattingMarksFinished);
    QTRY_VERIFY_WITH_TIMEOUT(session->formattingMarksAvailable(), 10000);
    const auto firstPid = session->engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto failedCount = finished.size();
    QVERIFY(session->setFormattingMarksVisible(
        !session->formattingMarksVisible(), session->documentEpoch()));
    QVERIFY(session->formattingMarksPending() &&
            session->reviewOperationPending());
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session->ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), failedCount + 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    QVERIFY(!session->formattingMarksPending());
    const auto recovery = harness.workPath() + "/formatting marks recovery.odt";
    QFile::remove(recovery);
    QVERIFY(QFile::copy(owned, recovery));
    session->open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->formattingMarksAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != firstPid && !session->dirty());
#endif
  }
  void paragraphIndentDialogCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    auto *action = commands->get("writer.paragraphDialog");
    QVERIFY(action);
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY(session->paragraphIndentsAvailable() && action->enabled);
    QSignalSpy prepared(session,
                        &lm::DocumentSession::paragraphIndentsPrepared);
    QSignalSpy updated(session,
                       &lm::DocumentSession::paragraphIndentsUpdated);
    QVERIFY(session->requestParagraphIndents(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 15000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto preparedData = prepared.last()[3].toMap();
    const auto crashTicket = prepared.last()[2].toULongLong();
    QVERIFY(crashTicket && preparedData.value("unit") == "in");
    QFile original(owned);
    QVERIFY(original.open(QIODevice::ReadOnly));
    const auto originalBytes = original.readAll();
    original.close();
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto crashCount = updated.size();
    QVERIFY(session->updateParagraphIndents(
        preparedData.value("beforeText").toDouble() + 0.25,
        preparedData.value("afterText").toDouble(),
        preparedData.value("firstLine").toDouble(),
        session->documentEpoch(), session->textContextGeneration(),
        crashTicket));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), crashCount + 1, 10000);
    QVERIFY(!updated.last()[4].toBool());
    QVERIFY(updated.last()[5].toString().contains("disconnected"));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && !session->paragraphIndentsPending());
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
    QVERIFY(!session->paragraphIndentsAvailable() && !action->enabled);
    QVERIFY(!session->dirty() && !session->recoveryRequired());
    QFile unchanged(owned);
    QVERIFY(unchanged.open(QIODevice::ReadOnly));
    QCOMPARE(unchanged.readAll(), originalBytes);
    unchanged.close();

    const auto recovered = harness.workPath() +
        "/fresh paragraph indents recovery 中文.odt";
    QFile::remove(recovered);
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 20000);
    barrier();
    QTRY_VERIFY(session->paragraphIndentsAvailable());
    QVERIFY(action->enabled && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void pageColumnsCrashRecovery() {
#ifdef Q_OS_UNIX
    open("mixed script formatting.odt");
    key(1028 | 0x2000);
    key(1027);
    QTRY_VERIFY(session->pageColumnsAvailable());
    QSignalSpy prepared(session, &lm::DocumentSession::pageColumnsPrepared);
    QSignalSpy updated(session, &lm::DocumentSession::pageColumnsUpdated);
    QVERIFY(session->requestPageColumns(
        session->documentEpoch(), session->textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto preparedData = prepared.last()[3].toMap();
    const auto preparationTicket = prepared.last()[2].toULongLong();
    QVERIFY(preparationTicket && lm::pageColumnsDataValid(preparedData));
    const int crashTarget = preparedData.value("count").toInt() == 2 ? 3 : 2;
    const auto pid = session->engineProcessId();
    QVERIFY(pid > 0 && ::kill(pid, SIGSTOP) == 0);
    auto resume = qScopeGuard([pid] { ::kill(pid, SIGCONT); });
    const auto crashResults = updated.size();
    QVERIFY(session->updatePageColumns(
        crashTarget, session->documentEpoch(),
        session->textContextGeneration(), preparationTicket));
    QVERIFY(::kill(pid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(updated.size(), crashResults + 1, 10000);
    QVERIFY(!updated.last()[4].toBool());
    QVERIFY(updated.last()[5].toString().contains("disconnected"));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            !session->ready() && !session->pageColumnsPending());
    const auto recovered = harness.workPath() + "/page columns recovery.odt";
    QFile::remove(recovered);
    QVERIFY(QFile::copy(owned, recovered));
    session->open(QUrl::fromLocalFile(recovered), true);
    QTRY_VERIFY_WITH_TIMEOUT(session->ready(), 30000);
    barrier();
    QTRY_VERIFY(session->pageColumnsAvailable());
    QVERIFY(session->engineProcessId() > 0 &&
            session->engineProcessId() != pid && !session->dirty() &&
            !session->recoveryRequired());
#endif
  }
  void listStructureStateAndGuards() {
    auto config = lm::RuntimeConfig::discover();
    config.profile = harness.workPath() + "/list-structure-state-profile";
    lm::DocumentSession owned(config);
    lm::CommandRegistry commands(&owned);
    const QStringList ids{
        QStringLiteral("writer.listPromote"),
        QStringLiteral("writer.listDemote"),
        QStringLiteral("writer.listPromoteSubLevels"),
        QStringLiteral("writer.listDemoteSubLevels"),
        QStringLiteral("writer.listInsertUnnumbered"),
    };
    const QStringList unos{
        QStringLiteral(".uno:IncrementLevel"),
        QStringLiteral(".uno:DecrementLevel"),
        QStringLiteral(".uno:IncrementSubLevels"),
        QStringLiteral(".uno:DecrementSubLevels"),
        QStringLiteral(".uno:InsertNeutralParagraph"),
    };
    for (int i = 0; i < ids.size(); ++i) {
      auto *action = commands.get(ids.at(i));
      QVERIFY(action);
      QCOMPARE(action->category, QStringLiteral("Paragraph"));
      QCOMPARE(action->uno, unos.at(i));
      QVERIFY(!action->checkable && action->icon.isEmpty() &&
              action->shortcut.isEmpty());
      QVERIFY(!action->enabled && !action->checked && !action->stateObserved);
    }

    lm::test::SessionTestAccess::ready(owned) = true;
    lm::test::SessionTestAccess::epoch(owned) = 17;
    lm::test::SessionTestAccess::contextValid(owned) = true;
    lm::test::SessionTestAccess::contextNoSelection(owned) = true;
    lm::test::SessionTestAccess::contextText(owned) = QStringLiteral("Item");
    lm::test::SessionTestAccess::contextCursor(owned) = lm::test::SessionTestAccess::contextAnchor(owned) = 2;
    lm::test::SessionTestAccess::textContextGeneration(owned) = 5;
    lm::test::SessionTestAccess::graphicSelectionKnown(owned) = true;
    lm::test::SessionTestAccess::graphicSelectionActive(owned) = false;
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:EditDoc=true"));
    // Plain paragraph / mixed selection keeps all 5 disabled.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultBullet=false"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultNumbering=false"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:IncrementIndent=enabled"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DecrementIndent=enabled"));
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);

    // Level 0 bullet list enables demote + unnumbered only.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultBullet=true"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DecrementIndent=disabled"));
    QVERIFY(!commands.get(QStringLiteral("writer.listPromote"))->enabled);
    QVERIFY(!commands.get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);

    // Level 9 numbered list enables promote + unnumbered only.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultBullet=false"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DefaultNumbering=true"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:IncrementIndent=disabled"));
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:DecrementIndent=enabled"));
    QVERIFY(commands.get(QStringLiteral("writer.listPromote"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listPromoteSubLevels"))->enabled);
    QVERIFY(!commands.get(QStringLiteral("writer.listDemote"))->enabled);
    QVERIFY(!commands.get(QStringLiteral("writer.listDemoteSubLevels"))->enabled);
    QVERIFY(commands.get(QStringLiteral("writer.listInsertUnnumbered"))->enabled);

    // Mid-level enables all 5; readOnly / viewReadOnly / EditDoc=disabled /
    // recoveryRequired / graphicSelection disable all 5.
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:IncrementIndent=enabled"));
    for (const auto &id : ids)
      QVERIFY(commands.get(id)->enabled);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:EditDoc=disabled"));
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    lm::test::SessionTestAccess::handleCallback(owned, LOK_CALLBACK_STATE_CHANGED,
                         QByteArrayLiteral(".uno:EditDoc=true"));
    lm::test::SessionTestAccess::readOnly(owned) = true;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    lm::test::SessionTestAccess::readOnly(owned) = false;
    lm::test::SessionTestAccess::viewReadOnly(owned) = true;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    lm::test::SessionTestAccess::viewReadOnly(owned) = false;
    lm::test::SessionTestAccess::recoveryRequired(owned) = true;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(!commands.get(id)->enabled);
    lm::test::SessionTestAccess::recoveryRequired(owned) = false;
    emit owned.changed();
    for (const auto &id : ids)
      QVERIFY(commands.get(id)->enabled);

    // Stale epoch/generation, excluded commands, and raw UNO rejection.
    QVERIFY(!owned.applyListStructure(QStringLiteral(".uno:IncrementLevel"), 16, 5));
    QVERIFY(!owned.applyListStructure(QStringLiteral(".uno:IncrementLevel"), 17, 4));
    for (const auto &excluded : {QStringLiteral(".uno:MoveUp"),
                                 QStringLiteral(".uno:MoveDown"),
                                 QStringLiteral(".uno:MoveUpSubItems"),
                                 QStringLiteral(".uno:MoveDownSubItems"),
                                 QStringLiteral(".uno:OutlineBullet")}) {
      QVERIFY(!owned.applyListStructure(excluded, 17, 5));
    }
    for (const auto &uno : unos) {
      owned.command(uno);
      QVERIFY(owned.listStructureError().contains(QStringLiteral("validated")));
    }
    QVERIFY(!owned.dirty() && !owned.listStructurePending());

    // Live worker + session guards, timeout/malformed quarantine, and clean
    // no-op restoration (both clean and previously-dirty).
    createEmptySession(QStringLiteral("list-structure-live-profile"));
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath(QStringLiteral("number list validation.odt"));
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);

    // Raw UNO rejection in LibreOfficeWorker::command() over IPC.
    QSignalSpy workerUnchanged(lm::test::SessionTestAccess::engine(*session),
                               &lm::LibreOfficeEngine::editUnchanged);
    QSignalSpy workerResult(lm::test::SessionTestAccess::engine(*session),
                            &lm::LibreOfficeEngine::listStructureResult);
    QMetaObject::invokeMethod(lm::test::SessionTestAccess::engine(*session), [engine = lm::test::SessionTestAccess::engine(*session)] {
      engine->command(QStringLiteral(".uno:DecrementLevel"), {}, 805);
    });
    QTRY_COMPARE_WITH_TIMEOUT(workerUnchanged.size(), 1, 10000);
    QTRY_COMPARE_WITH_TIMEOUT(workerResult.size(), 1, 10000);
    QVERIFY(!workerResult.last()[4].toBool() && !workerResult.last()[5].toBool());
    QVERIFY(!session->dirty());

#ifdef Q_OS_UNIX
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);
    const auto epoch1 = session->documentEpoch();
    const auto gen1 = session->textContextGeneration();
    const auto pid1 = session->engineProcessId();
    QVERIFY(pid1 > 0 && ::kill(pid1, SIGSTOP) == 0);
    auto resume1 = qScopeGuard([pid1] {
      if (pid1 > 0)
        ::kill(pid1, SIGCONT);
    });
    QSignalSpy finished(session,
                        &lm::DocumentSession::listStructureFinished);
    QVERIFY(session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                        epoch1, gen1));
    QVERIFY(session->listStructurePending() && session->dirty());
    QVERIFY(session->exclusiveDocumentOperationPending());
    QVERIFY(!session->listStructureAvailable(
        QStringLiteral(".uno:InsertNeutralParagraph")));
    const auto intent1 = lm::test::SessionTestAccess::listStructureState(*session)->intent;
    QVERIFY(intent1 > 0);
    QVERIFY(!session->applyListStructure(
        QStringLiteral(".uno:InsertNeutralParagraph"), epoch1, gen1));
    QCOMPARE(lm::test::SessionTestAccess::listStructureState(*session)->intent, intent1);
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    finished.clear();

    // Pending list-structure operation blocks concurrent commands, undo/redo
    // history, save, saveAs, export*, and saveCopy without mutating history.
    const auto editGenBefore = lm::test::SessionTestAccess::editGeneration(*session);
    QCOMPARE(lm::test::SessionTestAccess::unconfirmedEdits(*session).size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));

    session->command(QStringLiteral(".uno:Bold"));
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));
    QCOMPARE(session->error(), session->listStructureError());
    QCOMPARE(lm::test::SessionTestAccess::editGeneration(*session), editGenBefore);
    QCOMPARE(lm::test::SessionTestAccess::unconfirmedEdits(*session).size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));

    session->command(QStringLiteral(".uno:Undo"));
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));
    QCOMPARE(session->error(), session->listStructureError());
    QCOMPARE(lm::test::SessionTestAccess::editGeneration(*session), editGenBefore);
    QCOMPARE(lm::test::SessionTestAccess::unconfirmedEdits(*session).size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));

    const auto undoGen = session->undoRedoHistoryGeneration() + 1;
    emit lm::test::SessionTestAccess::engine(*session)->undoRedoHistory(
        epoch1, undoGen, {QStringLiteral("Prior edit")}, {}, {});
    QVERIFY(session->undoRedoHistoryKnown());
    QVERIFY(!session->applyUndoRedoHistory(QStringLiteral("edit.undo"), 1,
                                            epoch1, undoGen));
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));
    QCOMPARE(session->error(), session->listStructureError());
    QCOMPARE(lm::test::SessionTestAccess::editGeneration(*session), editGenBefore);
    QCOMPARE(lm::test::SessionTestAccess::unconfirmedEdits(*session).size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));

    QTemporaryDir pendingTargets;
    QVERIFY(pendingTargets.isValid());
    QSignalSpy savedSpy(session, &lm::DocumentSession::saved);
    QSignalSpy exportedPdfSpy(session, &lm::DocumentSession::exportedPdf);
    QSignalSpy exportedEpubSpy(session,
                                &lm::DocumentSession::exportedEpub);
    QSignalSpy exportedHtmlSpy(session,
                                &lm::DocumentSession::exportedHtml);
    QSignalSpy savedCopySpy(session, &lm::DocumentSession::savedCopy);

    session->save();
    QTRY_COMPARE(savedSpy.size(), 1);
    QVERIFY(!savedSpy.last()[0].toBool());
    QVERIFY(!session->savePending() &&
            session->lifecycle() != lm::DocumentSession::Saving &&
            lm::test::SessionTestAccess::saveRequest(*session) == 0);
    QVERIFY(session->listStructureError().contains(
        QStringLiteral("Wait for list structure action")));

    const auto saveAsPath =
        pendingTargets.filePath(QStringLiteral("list-pending.odt"));
    session->saveAs(QUrl::fromLocalFile(saveAsPath), QStringLiteral("odt"),
                    epoch1);
    QTRY_COMPARE(savedSpy.size(), 2);
    QVERIFY(!savedSpy.last()[0].toBool());
    QVERIFY(!session->savePending() && lm::test::SessionTestAccess::saveRequest(*session) == 0);
    QVERIFY(!QFileInfo::exists(saveAsPath));

    const auto pdfPath =
        pendingTargets.filePath(QStringLiteral("list-pending.pdf"));
    session->exportPdf(QUrl::fromLocalFile(pdfPath), epoch1);
    QTRY_COMPARE(exportedPdfSpy.size(), 1);
    QVERIFY(!exportedPdfSpy.last()[0].toBool());
    QVERIFY(!session->exportPending() && !QFileInfo::exists(pdfPath));

    const auto epubPath =
        pendingTargets.filePath(QStringLiteral("list-pending.epub"));
    session->exportEpub(QUrl::fromLocalFile(epubPath), epoch1);
    QTRY_COMPARE(exportedEpubSpy.size(), 1);
    QVERIFY(!exportedEpubSpy.last()[0].toBool());
    QVERIFY(!session->exportPending() && !QFileInfo::exists(epubPath));

    const auto htmlPath =
        pendingTargets.filePath(QStringLiteral("list-pending.html"));
    session->exportHtml(QUrl::fromLocalFile(htmlPath), epoch1);
    QTRY_COMPARE(exportedHtmlSpy.size(), 1);
    QVERIFY(!exportedHtmlSpy.last()[0].toBool());
    QVERIFY(!session->exportPending() && !QFileInfo::exists(htmlPath));

    const auto copyPath =
        pendingTargets.filePath(QStringLiteral("list-pending-copy.odt"));
    session->saveCopy(QUrl::fromLocalFile(copyPath), epoch1);
    QTRY_COMPARE(savedCopySpy.size(), 1);
    QVERIFY(!savedCopySpy.last()[0].toBool());
    QVERIFY(!session->copyPending() && !QFileInfo::exists(copyPath));

    QVERIFY(session->listStructurePending() && session->dirty() &&
            !session->recoveryRequired());
    QCOMPARE(lm::test::SessionTestAccess::listStructureState(*session)->intent, intent1);
    QCOMPARE(lm::test::SessionTestAccess::editGeneration(*session), editGenBefore);
    QCOMPARE(lm::test::SessionTestAccess::unconfirmedEdits(*session).size(), 1);
    QVERIFY(lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));

    // Stale/mismatched receipts are ignored.
    emit lm::test::SessionTestAccess::engine(*session)->listStructureResult(
        epoch1 - 1, intent1, gen1, QStringLiteral(".uno:DecrementLevel"), true,
        false, {});
    emit lm::test::SessionTestAccess::engine(*session)->listStructureResult(
        epoch1, intent1 + 1, gen1, QStringLiteral(".uno:DecrementLevel"), true,
        false, {});
    emit lm::test::SessionTestAccess::engine(*session)->listStructureResult(
        epoch1, intent1, gen1 + 1, QStringLiteral(".uno:DecrementLevel"), true,
        false, {});
    emit lm::test::SessionTestAccess::engine(*session)->listStructureResult(
        epoch1, intent1, gen1, QStringLiteral(".uno:IncrementLevel"), true,
        false, {});
    QTest::qWait(30);
    QCOMPARE(finished.size(), 0);
    QVERIFY(session->listStructurePending());

    // Deadline expiry quarantines safely.
    lm::test::SessionTestAccess::listStructureState(*session)->deadline->start(1);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 10000);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains(QStringLiteral("timed out")));
    QVERIFY(!session->listStructurePending() &&
            lm::test::SessionTestAccess::listStructureState(*session)->blocked);
    QVERIFY(!session->listStructureAvailable(
        QStringLiteral(".uno:DecrementLevel")));
    QVERIFY(session->dirty() && session->recoveryRequired() &&
            lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent1));
    ::kill(pid1, SIGCONT);

    // Malformed receipt (applied && unchanged) quarantines.
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);
    const auto pid2 = session->engineProcessId();
    QVERIFY(pid2 > 0 && ::kill(pid2, SIGSTOP) == 0);
    auto resume2 = qScopeGuard([pid2] {
      if (pid2 > 0)
        ::kill(pid2, SIGCONT);
    });
    const auto epoch2 = session->documentEpoch();
    const auto gen2 = session->textContextGeneration();
    QVERIFY(session->applyListStructure(QStringLiteral(".uno:DecrementLevel"),
                                        epoch2, gen2));
    const auto intent2 = lm::test::SessionTestAccess::listStructureState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->listStructureResult(
        epoch2, intent2, gen2, QStringLiteral(".uno:DecrementLevel"), true,
        true, {});
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 2, 10000);
    QVERIFY(!finished.last()[3].toBool() && !finished.last()[4].toBool());
    QVERIFY(finished.last()[5].toString().contains(QStringLiteral("Malformed")));
    QVERIFY(lm::test::SessionTestAccess::listStructureState(*session)->blocked &&
            session->recoveryRequired());
    QVERIFY(session->dirty() && lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent2));
    ::kill(pid2, SIGCONT);

    // Unchanged no-op restores pre-dispatch clean state with non-empty error
    // and NO quarantine, even across spurious ModifiedStatus=true.
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementSubLevels")),
        10000);
    const auto pid3 = session->engineProcessId();
    QVERIFY(pid3 > 0 && ::kill(pid3, SIGSTOP) == 0);
    auto resume3 = qScopeGuard([pid3] {
      if (pid3 > 0)
        ::kill(pid3, SIGCONT);
    });
    const auto epoch3 = session->documentEpoch();
    const auto gen3 = session->textContextGeneration();
    QVERIFY(!session->dirty());
    QVERIFY(session->applyListStructure(
        QStringLiteral(".uno:DecrementSubLevels"), epoch3, gen3));
    const auto intent3 = lm::test::SessionTestAccess::listStructureState(*session)->intent;
    lm::test::SessionTestAccess::handleCallback(*session, LOK_CALLBACK_STATE_CHANGED,
                            QByteArrayLiteral(".uno:ModifiedStatus=true"));
    QVERIFY(lm::test::SessionTestAccess::confirmedDirty(*session) && session->dirty());
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(epoch3, intent3,
                                          QStringLiteral("unchanged"));
    emit lm::test::SessionTestAccess::engine(*session)->listStructureResult(
        epoch3, intent3, gen3, QStringLiteral(".uno:DecrementSubLevels"),
        false, true,
        QStringLiteral("LibreOffice left the list structure unchanged"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 3, 10000);
    QVERIFY(!finished.last()[3].toBool() && finished.last()[4].toBool());
    QCOMPARE(finished.last()[5].toString(),
             QStringLiteral("LibreOffice left the list structure unchanged"));
    QVERIFY(!lm::test::SessionTestAccess::listStructureState(*session)->blocked &&
            !session->recoveryRequired());
    QVERIFY(!session->dirty() && !lm::test::SessionTestAccess::confirmedDirty(*session) &&
            !lm::test::SessionTestAccess::unconfirmedEdits(*session).contains(intent3));
    QVERIFY(session->listStructureAvailable(
        QStringLiteral(".uno:DecrementSubLevels")));

    // Unchanged no-op also preserves pre-existing dirty/history state.
    lm::test::SessionTestAccess::dirty(*session) = true;
    lm::test::SessionTestAccess::confirmedDirty(*session) = false;
    lm::test::SessionTestAccess::validatedHistoryBoundary(*session) = true;
    lm::test::SessionTestAccess::dirtyReason(*session) = QStringLiteral("Prior edit");
    QVERIFY(session->applyListStructure(
        QStringLiteral(".uno:DecrementSubLevels"), epoch3, gen3));
    const auto intent3b = lm::test::SessionTestAccess::listStructureState(*session)->intent;
    emit lm::test::SessionTestAccess::engine(*session)->editUnchanged(epoch3, intent3b,
                                          QStringLiteral("unchanged"));
    emit lm::test::SessionTestAccess::engine(*session)->listStructureResult(
        epoch3, intent3b, gen3, QStringLiteral(".uno:DecrementSubLevels"),
        false, true,
        QStringLiteral("LibreOffice left the list structure unchanged"));
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 4, 10000);
    QVERIFY(!finished.last()[3].toBool() && finished.last()[4].toBool());
    QVERIFY(session->dirty() && !lm::test::SessionTestAccess::confirmedDirty(*session) &&
            lm::test::SessionTestAccess::validatedHistoryBoundary(*session));
    QCOMPARE(lm::test::SessionTestAccess::dirtyReason(*session), QStringLiteral("Prior edit"));
    ::kill(pid3, SIGCONT);

    // Helper SIGKILL while pending triggers failDisconnected cleanly.
    openInSession(fixture);
    session->key(LOK_KEYEVENT_KEYINPUT, 0, 1029 | 0x2000);
    barrier();
    QTRY_VERIFY_WITH_TIMEOUT(
        session->listStructureAvailable(QStringLiteral(".uno:DecrementLevel")),
        10000);
    const auto pid4 = session->engineProcessId();
    QVERIFY(pid4 > 0 && ::kill(pid4, SIGSTOP) == 0);
    auto resume4 = qScopeGuard([pid4] {
      if (pid4 > 0)
        ::kill(pid4, SIGCONT);
    });
    QVERIFY(session->applyListStructure(
        QStringLiteral(".uno:DecrementLevel"), session->documentEpoch(),
        session->textContextGeneration()));
    QVERIFY(session->listStructurePending() && session->dirty());
    QVERIFY(::kill(pid4, SIGKILL) == 0);
    resume4.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(session->recoveryRequired() && !session->ready(),
                             10000);
    QVERIFY(session->dirty() && !session->listStructurePending() &&
            !session->listStructureAvailable(
                QStringLiteral(".uno:DecrementLevel")));
    session->close(true);
    resetSession();
#endif
  }
};
QTEST_MAIN(WriterParagraphListsTests)
#include "WriterParagraphListsTests.moc"
