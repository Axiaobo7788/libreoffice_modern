// Experimental round trip through the actual session, IPC and worker queue.
#include "document/DocumentSession.h"
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QtCore/qtestsupport_core.h>
#include <cstdio>

int main(int argc, char **argv) {
    if (argc != 2 || qgetenv("QT_QPA_PLATFORM") != "offscreen"
        || qEnvironmentVariableIsEmpty("LM_GUI_TEST_ISOLATION_MANIFEST")
        || qgetenv("LM_RUNTIME_REQUIRE_MANIFEST") != "1"
        || qEnvironmentVariableIsSet("DISPLAY") || qEnvironmentVariableIsSet("WAYLAND_DISPLAY"))
        return 2;
    const QByteArray mode(argv[1]);
    // In separate fresh sessions persist each prefix of the direction edit.
    // Saving between the steps would move the undo savepoint under test.
    const auto parts = mode.split('-');
    const bool direction = parts.size() == 3 && parts[0] == "direction"
        && (parts[1] == "ltr" || parts[1] == "rtl")
        && (parts[2] == "paste" || parts[2] == "undo" || parts[2] == "redo");
    const QString first = direction && parts[1] == "ltr" ? QStringLiteral("שלום")
                                                         : QStringLiteral("A1 中文");
    const bool menu = mode == "menu-key" || mode == "menu-paste";
    if (!direction && !menu && mode != "plain" && mode != "list" && mode != "history"
        && mode != "typing" && mode != "reopen") return 2;
    QGuiApplication app(argc, argv);
    QElapsedTimer clock;
    clock.start();
    std::setbuf(stdout, nullptr);
    auto url = [](const char *name) { return QUrl::fromLocalFile(QDir::current().absoluteFilePath(name)); };
    if (QFile::exists("result.odt") || !QFile::exists("input.odt")) return 3;
    int replies = 0;
    QList<QJsonObject> history;
    bool saved = false, jumped = false;
    lm::DocumentSession session(lm::RuntimeConfig::discover());
    QObject::connect(&session, &lm::DocumentSession::saved, &app, [&](bool success) {
        ++replies;
        saved = success;
    });
    QObject::connect(&session, &lm::DocumentSession::commandResult, &app, [&](const QByteArray &data) {
        const auto o = QJsonDocument::fromJson(data).object();
        if (o["commandName"].toString() == ".uno:JumpToNextTable")
            jumped = o["success"].toBool();
        if (o["commandName"] == QJsonValue(".uno:Undo") || o["commandName"] == QJsonValue(".uno:Redo"))
            history.append(o);
    });
    auto state = [&](const char *stage) {
        QJsonObject event{{"stage", stage}, {"ns", clock.nsecsElapsed()},
                          {"helper", session.engineProcessId()}, {"epoch", qint64(session.documentEpoch())},
                          {"lifecycle", int(session.lifecycle())}, {"ready", session.ready()},
                          {"dirty", session.dirty()}, {"unknown", session.dirtyStateUnknown()},
                          {"pending", session.savePending()}, {"error", session.error()}};
        if (session.ready())
            event["version"] = QJsonDocument::fromJson(session.runtimeVersion().toUtf8()).object();
        if (direction || menu || mode == "typing") {
            event["text"] = session.surroundingText();
            event["undo"] = session.undoHistory().size();
            event["redo"] = session.redoHistory().size();
        }
        std::puts(QJsonDocument(event).toJson(QJsonDocument::Compact).constData());
    };
    session.open(url("input.odt"));
    if (!QTest::qWaitFor([&] { return session.ready(); }, 20000)) {
        state("load failed");
        return 4;
    }
    state("opened");
    const auto epoch = session.documentEpoch();
    const auto helper = session.engineProcessId();
    if (session.readOnly() || session.dirty() || helper <= 0
        || helper == app.applicationPid()) return 5;
    if (mode != "reopen") {
        session.command(".uno:JumpToNextTable");
        if (!QTest::qWaitFor([&] { return jumped; }, 10000)) return 6;
        if (session.dirty()) return 7;
        if (direction || mode == "plain" || mode == "history") {
            session.paste(first);
            if (!QTest::qWaitFor([&] {
                    return session.surroundingText() == first;
                }, 10000)) return 8;
        }
        // Exercise the actual one-step catalogue command (typed argument)
        // separately from the no-argument Kit path. Never replay a failure.
        if (direction || mode == "history") {
            auto matches = [&](bool edited) {
                return session.undoRedoHistoryKnown() && session.documentEpoch() == epoch
                    && session.undoHistory().size() == int(edited)
                    && session.redoHistory().size() == int(!edited)
                    && session.dirty() == edited
                    && session.surroundingText() == (edited ? first : QString());
            };
            if (!QTest::qWaitFor([&] { return matches(true); }, 10000)) return 13;
            if (direction) state("pasted");
            for (bool redo : {false, true}) {
                if (direction && (parts[2] == "paste" || (redo && parts[2] == "undo"))) break;
                auto generation = session.undoRedoHistoryGeneration();
                if (!session.applyUndoRedoHistory(redo ? "edit.redo" : "edit.undo", 1, epoch, generation))
                    return 14;
                const bool reached = QTest::qWaitFor([&] {
                    return history.size() > int(redo) && matches(redo)
                        && session.undoRedoHistoryGeneration() > generation;
                }, 10000);
                state(redo ? "redo" : "undo");
                if (history.size() != 1 + int(redo)) return 15;
                const auto reply = history.last();
                std::printf("receipt %s\n", QJsonDocument(reply).toJson(QJsonDocument::Compact).constData());
                if (!reached || reply["commandName"] != QJsonValue(redo ? ".uno:Redo" : ".uno:Undo")
                    || reply["success"] != QJsonValue(true)) return 16;
            }
        }
        if (menu) {
            session.paste(QStringLiteral("a"));
            auto matches = [&](QString text, int undo, int redo) {
                return session.undoRedoHistoryKnown() && session.documentEpoch() == epoch
                    && session.undoHistory().size() == undo && session.redoHistory().size() == redo
                    && session.surroundingText() == text && session.dirty();
            };
            if (!QTest::qWaitFor([&] { return matches("a", 1, 0); }, 10000)) return 30;
            const auto old = session.undoRedoHistoryGeneration();
            state("menu opened");
            if (mode == "menu-key") {
                session.key(LOK_KEYEVENT_KEYINPUT, 'b', 513);
                session.key(LOK_KEYEVENT_KEYUP, 'b', 513);
            } else {
                session.paste(QStringLiteral("b"));
            }
            // A displayed selection races a newer input. No event pumping
            // or state reads between dispatching the edit and choosing it.
            const bool accepted = session.applyUndoRedoHistory("edit.undo", 1, epoch, old);
            std::printf("old accepted %d\n", int(accepted));
            if (accepted) {
                if (!QTest::qWaitFor([&] { return !history.empty(); }, 10000)) return 31;
                state("stale dispatch");
                // Retain the resulting document and a fresh reload even on failure.
            } else {
                if (session.error().isEmpty() || !QTest::qWaitFor([&] {
                        return matches("ab", 2, 0) && session.undoRedoHistoryGeneration() > old;
                    }, 10000)) return 32;
                if (!history.empty()) return 33;
                for (bool redo : {false, true}) {
                    const auto gen = session.undoRedoHistoryGeneration();
                    if (!session.applyUndoRedoHistory(redo ? "edit.redo" : "edit.undo", 1, epoch, gen))
                        return 34;
                    if (!QTest::qWaitFor([&] {
                            return history.size() == 1 + int(redo)
                                && session.undoRedoHistoryGeneration() > gen
                                && (redo ? matches("ab", 2, 0) : matches("a", 1, 1));
                        }, 10000)) return 35;
                    state(redo ? "redo" : "undo");
                    std::printf("receipt %s\n", QJsonDocument(history.last()).toJson(QJsonDocument::Compact).constData());
                }
            }
        } else if (mode == "typing") {
            if (QFile::exists("owned.odt")) return 18;
            auto key = [&](int character, int code) {
                session.key(LOK_KEYEVENT_KEYINPUT, character, code);
                session.key(LOK_KEYEVENT_KEYUP, character, code);
            };
            key('b', 513);
            if (!QTest::qWaitFor([&] { return session.surroundingText() == "b"; }, 10000)) return 19;
            session.save(url("owned.odt"));
            if (!QTest::qWaitFor([&] { return replies > 0; }, 20000) || replies != 1 || !saved
                || session.dirty() || session.savePending() || session.documentUrl() != url("owned.odt"))
                return 20;
            state("owned");
            key('c', 514);
            if (!QTest::qWaitFor([&] { return session.surroundingText() == "bc"; }, 10000)) return 21;
            state("continued");
            for (bool redo : {false, true}) {
                const QString cmd = redo ? ".uno:Redo" : ".uno:Undo";
                session.command(cmd);
                // Allow observation of the negative control (empty A1 after Undo).
                // The file and trace oracle still require b, then bc.
                if (!QTest::qWaitFor([&] {
                        return history.size() > int(redo)
                            && (session.surroundingText() == "bc") == redo;
                    }, 10000)) return 22;
                state(redo ? "redo" : "undo");
                if (history.size() != 1 + int(redo)) return 23;
                const auto reply = history.last();
                std::printf("receipt %s\n", QJsonDocument(reply).toJson(QJsonDocument::Compact).constData());
                if (reply["commandName"] != cmd || reply["success"] != QJsonValue(true)) return 24;
            }
            if (!session.dirty() || session.documentUrl() != url("owned.odt")) return 25;
            int protectedActions = 0;
            const auto guard = QObject::connect(&session, &lm::DocumentSession::protectedAction,
                                                &app, [&] { ++protectedActions; });
            session.close();
            QObject::disconnect(guard);
            if (protectedActions != 1 || !session.ready() || !session.dirty()
                || session.documentEpoch() != epoch || session.engineProcessId() != helper) return 26;
            state("close guarded");
        } else if (!direction) {
            state("before Tab");
            session.key(LOK_KEYEVENT_KEYINPUT, 0, 1282);
            session.key(LOK_KEYEVENT_KEYUP, 0, 1282);
            session.paste(QStringLiteral("B1 value"));
        }
    }
    // No event dispatch, target check or delay before this save.
    session.save(url("result.odt"));
    state("save requested");
    const int expected = mode == "typing" ? 2 : 1;
    if (!QTest::qWaitFor([&] { return replies >= expected; }, 20000)) return 9;
    state("save replied");
    if (replies != expected || !saved || session.dirty() || session.recoveryRequired()
        || session.savePending() || session.documentEpoch() != epoch
        || session.engineProcessId() != helper) return 10;
    session.close();
    if (!QTest::qWaitFor([&] {
            return !session.ready() && session.lifecycle() == lm::DocumentSession::Ready;
        }, 10000)) return 11;
    state("closed");
    session.stop();
    if (!QTest::qWaitFor([&] {
            return session.lifecycle() == lm::DocumentSession::Stopped && !session.engineProcessId();
        }, 16000)) {
        state("shutdown failed");
        return 12;
    }
    state("stopped");
    if (direction && history.size() != (parts[2] == "redo" ? 2 : parts[2] == "undo" ? 1 : 0))
        return 28;
    if ((mode == "history" || mode == "typing") && history.size() != 2) return 17;
    if (menu && history.size() != 2) return 36;
    if (replies != expected) return 27;
    return 0;
}
