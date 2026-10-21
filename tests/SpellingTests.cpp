#define LOK_USE_UNSTABLE_API
#include "commands/CommandRegistry.h"
#include "engine/RuntimeConfig.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QFile>
#include <QProcess>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>
#ifdef Q_OS_UNIX
#include <signal.h>
#endif

class SpellingTests : public QObject {
  Q_OBJECT
  static QByteArray bytes(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
  }
  static QByteArray tileHash(const QImage &image) {
    return QCryptographicHash::hash(
        QByteArrayView(reinterpret_cast<const char *>(image.constBits()),
                       image.sizeInBytes()),
        QCryptographicHash::Sha256);
  }
  static lm::TileRequest tileRequest(lm::DocumentSession &session,
                                     const QString &key) {
    return {key,
            QRect(0, 0, session.documentSize().width(),
                  qMin(session.documentSize().width(),
                       session.documentSize().height())),
            QSize(900, 900)};
  }
  static void barrier(lm::DocumentSession &session) {
    QSignalSpy selected(&session, &lm::DocumentSession::selectionReady);
    session.requestSelection();
    QTRY_VERIFY_WITH_TIMEOUT(!selected.isEmpty(), 10000);
  }

private slots:
  void spellingSafety() {
    QTemporaryDir work;
    QVERIFY(work.isValid());
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension.clear();
    QVERIFY2(config.validate().isEmpty(), qPrintable(config.validate()));

    config.dictionaryExtension = work.path() + "/missing.oxt";
    QVERIFY(config.validate().contains("missing or unsafe"));
    const auto wrong = work.path() + "/wrong.oxt";
    QFile file(wrong);
    QVERIFY(file.open(QIODevice::WriteOnly));
    const QByteArray wrongPayload("not the pinned LibreOffice dictionary");
    QCOMPARE(file.write(wrongPayload), wrongPayload.size());
    file.close();
    config.dictionaryExtension = wrong;
    QVERIFY(config.validate().contains("SHA256 mismatch"));

    const auto link = work.path() + "/linked.oxt";
    QVERIFY(QFile::link(wrong, link));
    config.dictionaryExtension = link;
    QVERIFY(config.validate().contains("missing or unsafe"));
  }

  void dictionaryUnavailableIsFailClosed() {
    QTemporaryDir work;
    QVERIFY(work.isValid());
    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension.clear();
    lm::DocumentSession session(config);
    lm::CommandRegistry commands(&session);
    const auto fixture = QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT"))
                             .dir()
                             .filePath("spelling validation.odt");
    session.open(QUrl::fromLocalFile(fixture));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() || !session.error().isEmpty(),
                             20000);
    QVERIFY2(session.ready(), qPrintable(session.error()));
    barrier(session);
    auto *action = commands.get("writer.spellOnline");
    QVERIFY(action && action->uno == ".uno:SpellOnline" && action->checkable);
    QVERIFY(!session.spellcheckDictionaryAvailable());
    QVERIFY(!session.spellcheckAvailable());
    QVERIFY(!action->enabled && !commands.trigger("writer.spellOnline"));
    QVERIFY(!session.setSpellcheckEnabled(true, session.documentEpoch()));
    QVERIFY(session.error().contains("isolated dictionary"));
    QVERIFY(!session.dirty());
  }

  void spellOnlineWorkflow() {
    const auto dictionary = qEnvironmentVariable("LM_TEST_DICTIONARY_EXTENSION");
    QVERIFY2(!dictionary.isEmpty(),
             "LM_TEST_DICTIONARY_EXTENSION is required for this native gate");
    QTemporaryDir work;
    QVERIFY(work.isValid());
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/spelling workflow 中文.odt";
    const auto control = work.path() + "/spelling control 中文.odt";
    const auto readonly = work.path() + "/readonly spelling workflow 中文.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), owned));
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), control));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly spelling validation.odt"), readonly));
    const auto readonlyOriginal = bytes(readonly);
    QVERIFY(!bytes(owned).isEmpty() && !readonlyOriginal.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension = dictionary;
    lm::DocumentSession session(config);
    lm::CommandRegistry commands(&session);
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() || !session.error().isEmpty(),
                             30000);
    QVERIFY2(session.ready(), qPrintable(session.error()));
    barrier(session);
    auto *action = commands.get("writer.spellOnline");
    QVERIFY(action && action->uno == ".uno:SpellOnline" &&
            action->shortcut == "Shift+F7" && action->checkable &&
            !action->requiresValue);
    QTRY_VERIFY_WITH_TIMEOUT(session.spellcheckDictionaryAvailable() &&
                                 session.spellcheckKnown() &&
                                 session.spellcheckAvailable() &&
                                 action->stateObserved && action->enabled,
                             10000);

    const auto epoch = session.documentEpoch();
    QVERIFY(!session.setSpellcheckEnabled(!session.spellcheckEnabled(),
                                          epoch - 1));
    session.command(
        ".uno:SpellOnline",
        R"({"Enable":{"type":"boolean","value":true}})");
    QVERIFY(session.error().contains("typed automatic spellcheck"));
    QVERIFY(!session.dirty());

    QSignalSpy finished(&session, &lm::DocumentSession::spellcheckFinished);
    const auto apply = [&](bool enabled) {
      if (session.spellcheckEnabled() == enabled)
        return;
      const auto count = finished.size();
      QVERIFY(session.setSpellcheckEnabled(enabled, session.documentEpoch()));
      QVERIFY(session.spellcheckPending() && session.reviewOperationPending());
      QTRY_COMPARE_WITH_TIMEOUT(finished.size(), count + 1, 12000);
      QVERIFY2(finished.last()[3].toString().isEmpty(),
               qPrintable(finished.last()[3].toString()));
      QTRY_COMPARE(session.spellcheckEnabled(), enabled);
      QVERIFY(!session.spellcheckPending() && session.spellcheckAvailable());
      QVERIFY(!session.dirty() && !session.dirtyStateUnknown());
      QVERIFY(!commands.get("edit.undo")->enabled &&
              !commands.get("edit.redo")->enabled);
    };

    apply(false);
    const auto offRequest = tileRequest(session, "spell-off");
    session.setVisibleTiles({offRequest});
    QTRY_VERIFY_WITH_TIMEOUT(!session.tile(offRequest.key).isNull(), 10000);
    const auto offHash = tileHash(session.tile(offRequest.key));

    apply(true);
    QTest::qWait(5000); // Native spell analysis completes after state callback.
    const auto onRequest = tileRequest(session, "spell-on");
    session.setVisibleTiles({onRequest});
    QTRY_VERIFY_WITH_TIMEOUT(!session.tile(onRequest.key).isNull(), 10000);
    const auto onHash = tileHash(session.tile(onRequest.key));
    QVERIFY2(onHash != offHash,
             "The verified dictionary did not change the rendered spelling output");

    QSignalSpy commandResults(&session, &lm::DocumentSession::commandResult);
    session.command(".uno:GoToStartOfDoc");
    QTRY_VERIFY_WITH_TIMEOUT(
        std::any_of(commandResults.cbegin(), commandResults.cend(),
                    [](const auto &arguments) {
                      return QJsonDocument::fromJson(arguments[0].toByteArray())
                                 .object()
                                 .value("commandName")
                                 .toString() == ".uno:GoToStartOfDoc";
                    }),
        10000);
    QTest::qWait(3000); // Pinned runtime completes spell analysis asynchronously.
    session.key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session.key(LOK_KEYEVENT_KEYUP, 0, 1027);
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.currentWordMisspelled(), 10000);
    QVERIFY(!session.dirty());

    QKeyEvent shortcut(QEvent::KeyPress, Qt::Key_F7, Qt::ShiftModifier);
    auto shortcutResults = finished.size();
    QVERIFY(commands.dispatchKey(&shortcut));
    ++shortcutResults;
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutResults, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QCOMPARE(session.spellcheckEnabled(), false);
    QVERIFY(!session.spellcheckPending());
    QVERIFY(!session.dirty());
    QVERIFY(commands.dispatchKey(&shortcut));
    ++shortcutResults;
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), shortcutResults, 12000);
    QVERIFY(finished.last()[3].toString().isEmpty());
    QCOMPARE(session.spellcheckEnabled(), true);
    QVERIFY(!session.spellcheckPending());

    QSignalSpy saved(&session, &lm::DocumentSession::saved);
    session.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session.dirty());
    auto controlConfig = config;
    controlConfig.profile = work.path() + "/control-profile";
    lm::DocumentSession controlSession(controlConfig);
    QSignalSpy controlSaved(&controlSession, &lm::DocumentSession::saved);
    controlSession.open(QUrl::fromLocalFile(control));
    QTRY_VERIFY_WITH_TIMEOUT(controlSession.ready(), 30000);
    controlSession.save();
    QTRY_COMPARE_WITH_TIMEOUT(controlSaved.size(), 1, 10000);
    QVERIFY(controlSaved.last()[0].toBool() && !controlSession.dirty());
    controlSession.close(true);
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS "/verify_spelling.py"),
                  control, owned});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckDictionaryAvailable() &&
                session.spellcheckKnown() && session.spellcheckAvailable());
    QVERIFY(!session.dirty());

    session.open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() && session.readOnly(), 20000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckAvailable());
    const bool readonlyInitial = session.spellcheckEnabled();
    apply(!readonlyInitial);
    apply(readonlyInitial);
    QVERIFY(!session.dirty());
    session.close(true);
    QCOMPARE(bytes(readonly), readonlyOriginal);

#ifdef Q_OS_UNIX
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckAvailable());
    const auto firstPid = session.engineProcessId();
    QVERIFY(firstPid > 0 && ::kill(firstPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([firstPid] { ::kill(firstPid, SIGCONT); });
    const auto resultCount = finished.size();
    QVERIFY(session.setSpellcheckEnabled(!session.spellcheckEnabled(),
                                         session.documentEpoch()));
    QVERIFY(::kill(firstPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_VERIFY_WITH_TIMEOUT(!session.ready(), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), resultCount + 1, 10000);
    QVERIFY(!finished.last()[3].toString().isEmpty());
    const auto recovery = work.path() + "/spelling recovery.odt";
    QVERIFY(QFile::copy(owned, recovery));
    session.open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 30000);
    barrier(session);
    QTRY_VERIFY(session.spellcheckDictionaryAvailable() &&
                session.spellcheckAvailable());
    QVERIFY(session.engineProcessId() > 0 &&
            session.engineProcessId() != firstPid && !session.dirty());
#endif
  }

  void spellingDialogWorkflow() {
    const auto dictionary = qEnvironmentVariable("LM_TEST_DICTIONARY_EXTENSION");
    QVERIFY2(!dictionary.isEmpty(),
             "LM_TEST_DICTIONARY_EXTENSION is required for this native gate");
    QTemporaryDir work;
    QVERIFY(work.isValid());
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/spelling correction 中文.odt";
    const auto readonly = work.path() + "/readonly spelling correction.odt";
    const auto secondSuggestion =
        work.path() + "/spelling second suggestion.odt";
    const auto lastSuggestion =
        work.path() + "/spelling last suggestion.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"), owned));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("spelling suggestions validation.odt"),
        secondSuggestion));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("spelling suggestions validation.odt"),
        lastSuggestion));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly spelling validation.odt"), readonly));
    const auto readonlyOriginal = bytes(readonly);
    QVERIFY(!bytes(owned).isEmpty() && !readonlyOriginal.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension = dictionary;
    lm::DocumentSession session(config);
    lm::CommandRegistry commands(&session);
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() || !session.error().isEmpty(),
                             30000);
    QVERIFY2(session.ready(), qPrintable(session.error()));
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.spellcheckDictionaryAvailable() &&
                                 session.spellingDialogAvailable(),
                             10000);

    auto *action = commands.get("writer.spellingGrammar");
    QVERIFY(action && action->uno == ".uno:SpellingAndGrammarDialog" &&
            action->shortcut == "F7" && !action->checkable &&
            !action->requiresValue && action->enabled);
    QSignalSpy requested(&commands, &lm::CommandRegistry::spellingRequested);
    QVERIFY(commands.trigger("writer.spellingGrammar"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(&session,
                        &lm::DocumentSession::spellingDialogPrepared);
    QSignalSpy applied(&session,
                       &lm::DocumentSession::spellingSuggestionApplied);
    const auto epoch = session.documentEpoch();
    const auto generation = session.textContextGeneration();
    QVERIFY(!session.requestSpellingDialog(epoch - 1, generation));
    QVERIFY(!session.requestSpellingDialog(epoch, generation + 1));
    QVERIFY(!session.dirty());
    session.command(".uno:SpellingAndGrammarDialog");
    QVERIFY(session.spellingDialogError().contains("typed"));
    QVERIFY(!session.dirty());

    QVERIFY(session.requestSpellingDialog(epoch, generation));
    QVERIFY(session.spellingDialogPending());
    QVERIFY(!session.spellingDialogAvailable());
    QVERIFY(!session.requestSpellingDialog(epoch, generation));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    QCOMPARE(prepared.last()[0].toULongLong(), epoch);
    const auto preparedGeneration = prepared.last()[1].toULongLong();
    QCOMPARE(preparedGeneration, session.textContextGeneration());
    const auto ticket = prepared.last()[2].toULongLong();
    const auto data = prepared.last()[3].toMap();
    const auto suggestions = data.value("suggestions").toList();
    QVERIFY(ticket && data.size() == 7 && !suggestions.isEmpty());
    QCOMPARE(data.value("language").toString(), QStringLiteral("English (USA)"));
    QCOMPARE(suggestions.first().toString(), QStringLiteral("propeller"));
    QVERIFY(data.value("identity").toByteArray().size() ==
            QCryptographicHash::hashLength(QCryptographicHash::Sha256));
    QVERIFY(data.value("errorImage").toString().startsWith(
        QStringLiteral("data:image/png;base64,")));
    QVERIFY(!session.spellingDialogPending() && !session.dirty());
    QVERIFY(!commands.get("edit.undo")->enabled &&
            !commands.get("edit.redo")->enabled);

    QVERIFY(!session.applySpellingSuggestion(
        QStringLiteral("not the prepared suggestion"), 0, epoch,
        preparedGeneration,
        ticket));
    QVERIFY(!session.applySpellingSuggestion(
        suggestions.first().toString(), 0, epoch, preparedGeneration,
        ticket + 1));
    QVERIFY(!session.applySpellingSuggestion(
        suggestions.first().toString(), 1, epoch, preparedGeneration,
        ticket));
    QVERIFY(!session.dirty());

    QVERIFY2(session.applySpellingSuggestion(suggestions.first().toString(),
                                              0, epoch, preparedGeneration,
                                              ticket),
             qPrintable(QStringLiteral("%1 (expected generation %2, current %3)")
                            .arg(session.spellingDialogError())
                            .arg(preparedGeneration)
                            .arg(session.textContextGeneration())));
    QVERIFY(session.spellingDialogPending() && session.dirty());
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 20000);
    QVERIFY2(applied.last()[3].toBool(),
             qPrintable(applied.last()[4].toString()));
    QVERIFY(!session.spellingDialogPending() && session.dirty() &&
            !session.dirtyStateUnknown() && !session.recoveryRequired());
    QTRY_VERIFY_WITH_TIMEOUT(commands.get("edit.undo")->enabled, 5000);

    QVERIFY(commands.trigger("edit.undo"));
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(!session.dirty() &&
                                 commands.get("edit.redo")->enabled,
                             5000);
    QVERIFY(commands.trigger("edit.redo"));
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.dirty() &&
                                 commands.get("edit.undo")->enabled,
                             5000);

    QSignalSpy saved(&session, &lm::DocumentSession::saved);
    session.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session.dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_spelling_correction.py"),
                  owned, QStringLiteral("qqqspellerror"),
                  QStringLiteral("propeller")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session.open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
    barrier(session);
    QVERIFY(!session.dirty() && !session.recoveryRequired());

    const QList<QVariantMap> candidateCases{
        {{"path", secondSuggestion}, {"index", 1}, {"expected", "eh"}},
        {{"path", lastSuggestion}, {"index", 11}, {"expected", "Xen"}}};
    for (const auto &candidateCase : candidateCases) {
      const auto candidatePath = candidateCase.value("path").toString();
      const auto candidateIndex = candidateCase.value("index").toInt();
      const auto expected = candidateCase.value("expected").toString();
      session.open(QUrl::fromLocalFile(candidatePath), true);
      QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
      barrier(session);
      QTRY_VERIFY_WITH_TIMEOUT(session.spellingDialogAvailable(), 10000);
      const auto candidateEpoch = session.documentEpoch();
      const auto preparedBefore = prepared.size();
      const auto appliedBefore = applied.size();
      QVERIFY(session.requestSpellingDialog(
          candidateEpoch, session.textContextGeneration()));
      QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), preparedBefore + 1, 20000);
      QVERIFY2(prepared.last()[4].toBool(),
               qPrintable(prepared.last()[5].toString()));
      const auto candidateGeneration = prepared.last()[1].toULongLong();
      const auto candidateTicket = prepared.last()[2].toULongLong();
      const auto candidateData = prepared.last()[3].toMap();
      const auto candidateSuggestions =
          candidateData.value("suggestions").toList();
      QVERIFY(candidateSuggestions.size() > candidateIndex);
      QCOMPARE(candidateSuggestions.value(candidateIndex).toString(),
               expected);
      QVERIFY(!session.applySpellingSuggestion(
          expected, candidateIndex == 1 ? 11 : 1, candidateEpoch,
          candidateGeneration, candidateTicket));
      QVERIFY(!session.dirty());
      QVERIFY2(session.applySpellingSuggestion(
                   expected, candidateIndex, candidateEpoch,
                   candidateGeneration, candidateTicket),
               qPrintable(session.spellingDialogError()));
      QTRY_COMPARE_WITH_TIMEOUT(applied.size(), appliedBefore + 1, 20000);
      QVERIFY2(applied.last()[3].toBool(),
               qPrintable(applied.last()[4].toString()));
      QVERIFY(session.dirty() && !session.dirtyStateUnknown() &&
              !session.recoveryRequired());
      QSignalSpy candidateSaved(&session, &lm::DocumentSession::saved);
      session.save();
      QTRY_COMPARE_WITH_TIMEOUT(candidateSaved.size(), 1, 10000);
      QVERIFY(candidateSaved.last()[0].toBool() && !session.dirty());
      QProcess candidateOracle;
      candidateOracle.start(
          QStringLiteral(LM_PYTHON_EXECUTABLE),
          {QStringLiteral(LM_TEST_SCRIPTS "/verify_spelling_correction.py"),
           candidatePath, QStringLiteral("teh"), expected});
      QVERIFY(candidateOracle.waitForFinished(10000));
      QVERIFY2(candidateOracle.exitStatus() == QProcess::NormalExit &&
                   candidateOracle.exitCode() == 0,
               candidateOracle.readAllStandardError().constData());
      session.open(QUrl::fromLocalFile(candidatePath), true);
      QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
      barrier(session);
      QVERIFY(!session.dirty() && !session.recoveryRequired());
    }

    session.open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() && session.readOnly(), 20000);
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(!session.spellingDialogAvailable() &&
                                 !action->enabled,
                             10000);
    const auto readOnlyEpoch = session.documentEpoch();
    const auto readOnlyGeneration = session.textContextGeneration();
    QVERIFY(!session.requestSpellingDialog(readOnlyEpoch,
                                           readOnlyGeneration));
    QVERIFY(!session.applySpellingSuggestion(
        QStringLiteral("propeller"), 0,
        readOnlyEpoch, readOnlyGeneration,
        ticket));
    QVERIFY(!session.dirty() && !session.recoveryRequired());
    session.close(true);
    QCOMPARE(bytes(readonly), readonlyOriginal);

#ifdef Q_OS_UNIX
    const auto recovery = work.path() + "/spelling dialog recovery.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("spelling validation.odt"),
                        recovery));
    session.open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 30000);
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.spellingDialogAvailable(), 10000);
    const auto crashEpoch = session.documentEpoch();
    const auto preparedBeforeCrash = prepared.size();
    QVERIFY(session.requestSpellingDialog(crashEpoch,
                                          session.textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), preparedBeforeCrash + 1, 20000);
    QVERIFY(prepared.last()[4].toBool());
    const auto crashPid = session.engineProcessId();
    QVERIFY(crashPid > 0 && ::kill(crashPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([crashPid] { ::kill(crashPid, SIGCONT); });
    const auto resultCount = applied.size();
    const auto crashData = prepared.last()[3].toMap();
    QVERIFY(session.applySpellingSuggestion(
        crashData.value("suggestions").toList().first().toString(),
        0, crashEpoch, prepared.last()[1].toULongLong(),
        prepared.last()[2].toULongLong()));
    QVERIFY(::kill(crashPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), resultCount + 1, 10000);
    QVERIFY(!applied.last()[3].toBool());
    QVERIFY(applied.last()[4].toString().contains("disconnected"));
    QVERIFY(!session.ready() && session.recoveryRequired() &&
            session.dirty() && !session.spellingDialogPending());
    session.open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 30000);
    barrier(session);
    QVERIFY(session.engineProcessId() > 0 &&
            session.engineProcessId() != crashPid);
    QVERIFY(!session.dirty() && !session.recoveryRequired());
    QTRY_VERIFY(session.spellingDialogAvailable());
#endif
  }
  void thesaurusWorkflow() {
    const auto dictionary = qEnvironmentVariable("LM_TEST_DICTIONARY_EXTENSION");
    QVERIFY2(!dictionary.isEmpty(),
             "LM_TEST_DICTIONARY_EXTENSION is required for this native gate");
    QTemporaryDir work;
    QVERIFY(work.isValid());
    const auto fixtureDir =
        QFileInfo(qEnvironmentVariable("LM_TEST_DOCUMENT")).dir();
    const auto owned = work.path() + "/thesaurus workflow 中文.odt";
    const auto readonly = work.path() + "/readonly thesaurus workflow.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("thesaurus validation.odt"),
                        owned));
    QVERIFY(QFile::copy(
        fixtureDir.filePath("readonly thesaurus validation.odt"), readonly));
    const auto readonlyOriginal = bytes(readonly);
    QVERIFY(!bytes(owned).isEmpty() && !readonlyOriginal.isEmpty());

    auto config = lm::RuntimeConfig::discover();
    config.profile = work.path() + "/profile";
    config.dictionaryExtension = dictionary;
    lm::DocumentSession session(config);
    lm::CommandRegistry commands(&session);
    session.open(QUrl::fromLocalFile(owned));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() || !session.error().isEmpty(),
                             30000);
    QVERIFY2(session.ready(), qPrintable(session.error()));
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.spellcheckDictionaryAvailable() &&
                                 session.thesaurusAvailable(),
                             10000);

    auto *action = commands.get("writer.thesaurus");
    QVERIFY(action && action->uno == ".uno:ThesaurusDialog" &&
            action->shortcut == "Ctrl+F7" && !action->checkable &&
            !action->requiresValue && action->enabled);
    QSignalSpy requested(&commands, &lm::CommandRegistry::thesaurusRequested);
    QVERIFY(commands.trigger("writer.thesaurus"));
    QCOMPARE(requested.size(), 1);

    QSignalSpy prepared(&session, &lm::DocumentSession::thesaurusPrepared);
    QSignalSpy applied(&session,
                       &lm::DocumentSession::thesaurusAlternativeApplied);
    const auto epoch = session.documentEpoch();
    const auto generation = session.textContextGeneration();
    QVERIFY(!session.requestThesaurusDialog(epoch - 1, generation));
    QVERIFY(!session.requestThesaurusDialog(epoch, generation + 1));
    session.command(".uno:ThesaurusDialog");
    QVERIFY(session.thesaurusError().contains("typed"));
    session.command(".uno:ThesaurusFromContext");
    QVERIFY(session.thesaurusError().contains("typed"));
    QVERIFY(!session.dirty());

    // Bounded v1 is the native current-word path.  Do not expose an arbitrary
    // selection until the official same-paragraph constraint has its own
    // runtime contract and regression evidence.
    session.key(LOK_KEYEVENT_KEYINPUT, 0, 1027 | 0x1000);
    session.key(LOK_KEYEVENT_KEYUP, 0, 1027 | 0x1000);
    QTRY_VERIFY_WITH_TIMEOUT(!session.thesaurusAvailable() && !action->enabled,
                             10000);
    QVERIFY(!session.requestThesaurusDialog(
        session.documentEpoch(), session.textContextGeneration()));
    QVERIFY(!session.dirty());
    session.key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session.key(LOK_KEYEVENT_KEYUP, 0, 1027);
    QTRY_VERIFY_WITH_TIMEOUT(session.thesaurusAvailable() && action->enabled,
                             10000);
    QVERIFY(!session.dirty());

    const auto collapsedGeneration = session.textContextGeneration();
    QVERIFY(session.requestThesaurusDialog(epoch, collapsedGeneration));
    QVERIFY(session.thesaurusPending() && !session.thesaurusAvailable());
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto preparedGeneration = prepared.last()[1].toULongLong();
    const auto ticket = prepared.last()[2].toULongLong();
    const auto data = prepared.last()[3].toMap();
    const auto candidates = data.value("candidates").toList();
    QVERIFY(ticket && data.size() == 7 && candidates.size() > 3);
    QCOMPARE(data.value("currentWord").toString(), QStringLiteral("fast"));
    QCOMPARE(data.value("language").toString(), QStringLiteral("English (USA)"));
    QCOMPARE(candidates.first().toMap().value("nativeRow").toInt(), 1);
    QCOMPARE(candidates.first().toMap().value("text").toString(),
             QStringLiteral("accelerated (similar term)"));
    QCOMPARE(candidates.at(2).toMap().value("nativeRow").toInt(), 3);
    QCOMPARE(candidates.at(2).toMap().value("text").toString(),
             QStringLiteral("alacritous (similar term)"));
    QVERIFY(data.value("identity").toByteArray().size() ==
            QCryptographicHash::hashLength(QCryptographicHash::Sha256));
    QVERIFY(!session.thesaurusPending() && !session.dirty());
    QVERIFY(!commands.get("edit.undo")->enabled &&
            !commands.get("edit.redo")->enabled);

    QVERIFY(!session.applyThesaurusAlternative(
        -1, epoch, preparedGeneration, ticket));
    QVERIFY(!session.applyThesaurusAlternative(
        0, epoch, preparedGeneration, ticket + 1));
    QVERIFY(!session.applyThesaurusAlternative(
        candidates.size(), epoch, preparedGeneration, ticket));
    QVERIFY(!session.dirty());

    // A real caret movement invalidates the prepared native selection.
    session.key(LOK_KEYEVENT_KEYINPUT, 0, 1027);
    session.key(LOK_KEYEVENT_KEYUP, 0, 1027);
    QTRY_VERIFY_WITH_TIMEOUT(
        session.textContextGeneration() != preparedGeneration, 10000);
    QVERIFY(!session.applyThesaurusAlternative(
        0, epoch, preparedGeneration, ticket));
    QVERIFY(!session.dirty());

    const auto preparedAgain = prepared.size();
    QVERIFY(session.requestThesaurusDialog(
        epoch, session.textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), preparedAgain + 1, 20000);
    QVERIFY2(prepared.last()[4].toBool(),
             qPrintable(prepared.last()[5].toString()));
    const auto applyGeneration = prepared.last()[1].toULongLong();
    const auto applyTicket = prepared.last()[2].toULongLong();
    // Exercise a non-first selectable row so group headings and native row
    // identity cannot accidentally collapse to list index zero.
    QVERIFY2(session.applyThesaurusAlternative(
                 2, epoch, applyGeneration, applyTicket),
             qPrintable(session.thesaurusError()));
    QVERIFY(session.thesaurusPending() && session.dirty());
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), 1, 20000);
    QVERIFY2(applied.last()[3].toBool(),
             qPrintable(applied.last()[4].toString()));
    QVERIFY(!session.thesaurusPending() && session.dirty() &&
            !session.dirtyStateUnknown() && !session.recoveryRequired());
    QTRY_VERIFY_WITH_TIMEOUT(commands.get("edit.undo")->enabled, 5000);
    QVERIFY(commands.trigger("edit.undo"));
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(!session.dirty() &&
                                 commands.get("edit.redo")->enabled,
                             5000);
    QVERIFY(commands.trigger("edit.redo"));
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.dirty(), 5000);

    QSignalSpy saved(&session, &lm::DocumentSession::saved);
    session.save();
    QTRY_COMPARE_WITH_TIMEOUT(saved.size(), 1, 10000);
    QVERIFY(saved.last()[0].toBool() && !session.dirty());
    QProcess oracle;
    oracle.start(QStringLiteral(LM_PYTHON_EXECUTABLE),
                 {QStringLiteral(LM_TEST_SCRIPTS
                                 "/verify_spelling_correction.py"),
                  owned, QStringLiteral("fast"),
                  QStringLiteral("alacritous")});
    QVERIFY(oracle.waitForFinished(10000));
    QVERIFY2(oracle.exitStatus() == QProcess::NormalExit &&
                 oracle.exitCode() == 0,
             oracle.readAllStandardError().constData());
    session.open(QUrl::fromLocalFile(owned), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 20000);
    barrier(session);
    QVERIFY(!session.dirty() && !session.recoveryRequired());

    session.open(QUrl::fromLocalFile(readonly));
    QTRY_VERIFY_WITH_TIMEOUT(session.ready() && session.readOnly(), 20000);
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(!session.thesaurusAvailable() &&
                                 !action->enabled,
                             10000);
    QVERIFY(!session.requestThesaurusDialog(
        session.documentEpoch(), session.textContextGeneration()));
    QVERIFY(!session.applyThesaurusAlternative(
        0, session.documentEpoch(), session.textContextGeneration(), ticket));
    QVERIFY(!session.dirty() && !session.recoveryRequired());
    session.close(true);
    QCOMPARE(bytes(readonly), readonlyOriginal);

#ifdef Q_OS_UNIX
    const auto recovery = work.path() + "/thesaurus recovery.odt";
    QVERIFY(QFile::copy(fixtureDir.filePath("thesaurus validation.odt"),
                        recovery));
    session.open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 30000);
    barrier(session);
    QTRY_VERIFY_WITH_TIMEOUT(session.thesaurusAvailable(), 10000);
    const auto crashEpoch = session.documentEpoch();
    const auto beforeCrash = prepared.size();
    QVERIFY(session.requestThesaurusDialog(
        crashEpoch, session.textContextGeneration()));
    QTRY_COMPARE_WITH_TIMEOUT(prepared.size(), beforeCrash + 1, 20000);
    QVERIFY(prepared.last()[4].toBool());
    const auto crashPid = session.engineProcessId();
    QVERIFY(crashPid > 0 && ::kill(crashPid, SIGSTOP) == 0);
    auto resume = qScopeGuard([crashPid] { ::kill(crashPid, SIGCONT); });
    const auto resultCount = applied.size();
    QVERIFY(session.applyThesaurusAlternative(
        0, crashEpoch, prepared.last()[1].toULongLong(),
        prepared.last()[2].toULongLong()));
    QVERIFY(::kill(crashPid, SIGKILL) == 0);
    resume.dismiss();
    QTRY_COMPARE_WITH_TIMEOUT(applied.size(), resultCount + 1, 10000);
    QVERIFY(!applied.last()[3].toBool());
    QVERIFY(applied.last()[4].toString().contains("disconnected"));
    QVERIFY(!session.ready() && session.recoveryRequired() &&
            session.dirty() && !session.thesaurusPending());
    session.open(QUrl::fromLocalFile(recovery), true);
    QTRY_VERIFY_WITH_TIMEOUT(session.ready(), 30000);
    barrier(session);
    QVERIFY(session.engineProcessId() > 0 &&
            session.engineProcessId() != crashPid);
    QVERIFY(!session.dirty() && !session.recoveryRequired());
    QTRY_VERIFY(session.thesaurusAvailable());
#endif
  }
};

QTEST_MAIN(SpellingTests)
#include "SpellingTests.moc"
