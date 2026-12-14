// Disposable 3faa1a8 session probe. No application build target, real clipboard or user file.
#include <QBitArray>
#include "document/DocumentSession.h"
#include "engine/LibreOfficeEngine.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <chrono>
#include <stdexcept>

using Session = lm::DocumentSession;

namespace lm::test {
struct SessionTestAccess {
    static LibreOfficeEngine *engine(const Session &s) { return s.m_engine; }
    static bool cell(const Session &s, int column) {
        return s.m_tableContextValid && s.m_tableRow == 0 && s.m_tableColumn == column;
    }
};
}

static void require(bool ok, const char *step) {
    if (!ok) throw std::runtime_error(step);
}

// Only inside run-isolated-gui-tests.py --offscreen. Check before Qt platform startup.
static bool isolated() {
    QFile file(qEnvironmentVariable("LM_GUI_TEST_ISOLATION_MANIFEST"));
    if (!file.open(QIODevice::ReadOnly)) return false;
    const auto m = QJsonDocument::fromJson(file.readAll()).object();
    const auto root = QFileInfo(file).canonicalPath();
    const auto token = qEnvironmentVariable("LM_GUI_TEST_ISOLATION_TOKEN");
    const auto bus = qEnvironmentVariable("DBUS_SESSION_BUS_ADDRESS");
    if (root.isEmpty() || root != m["ownedRoot"].toString() || token.isEmpty() ||
        token != m["token"].toString() || m["mode"].toString() != "offscreen" ||
        !m["fcitxPid"].isNull() || !m["compositorPid"].isNull() ||
        qgetenv("QT_QPA_PLATFORM") != "offscreen" || qgetenv("LM_RUNTIME_REQUIRE_MANIFEST") != "1" ||
        !qgetenv("WAYLAND_DISPLAY").isEmpty() || !qgetenv("DISPLAY").isEmpty() ||
        !bus.startsWith("unix:path=" + root + "/") || bus != m["DBUS_SESSION_BUS_ADDRESS"].toString())
        return false;
    for (auto k : {"HOME", "TMPDIR", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_RUNTIME_DIR",
                   "XDG_CACHE_HOME", "LM_LO_PROFILE"})
        if (!QDir::cleanPath(qEnvironmentVariable(k)).startsWith(root + "/")) return false;
    return !qgetenv("LM_TEST_EVIDENCE").isEmpty();
}

static void input(Session &s, const QByteArray &action, const QString &value) {
    if (action == "paste") s.paste(value);
    else if (action == "key") {
        s.key(LOK_KEYEVENT_KEYINPUT, 'z', 537);
        s.key(LOK_KEYEVENT_KEYUP, 'z', 537);
    } else {
        s.composition(LOK_EXT_TEXTINPUT, value);
        s.composition(LOK_EXT_TEXTINPUT_END, {});
    }
}

int main(int argc, char **argv) try {
    if (argc != 1 || !isolated()) return 80;
    const auto mode = qgetenv("LM_SAVE_PROBE").split('-');
    if (mode.size() != 3 || !QList<QByteArray>{"paste", "key", "text"}.contains(mode[1])) return 81;
    const bool history = mode[0] == "history" && mode[2] == "menu";
    const bool rapid = mode[0] == "rapid" && mode[1] == "paste" &&
                       (mode[2] == "accept" || mode[2] == "reject");
    if (!history && !rapid && (!QList<QByteArray>{"save", "copy"}.contains(mode[0]) ||
                     !QList<QByteArray>{"normal", "nested"}.contains(mode[2]))) return 81;
    const bool copy = mode[0] == "copy", nested = mode[2] == "nested";
    const QString value = mode[1] == "key" ? "z" : mode[1] == "text" ? "Z" : "paste";
    QGuiApplication app(argc, argv);
    const QDir out(qEnvironmentVariable("LM_TEST_EVIDENCE"));
    QTemporaryDir tmp;
    require(tmp.isValid(), "private storage");
    QFile seed(out.filePath("input.odt"));
    require(seed.open(QIODevice::ReadOnly) &&
            QCryptographicHash::hash(seed.readAll(), QCryptographicHash::Sha256).toHex() ==
            "24268cd5206c8e2bf4c2b33762a8c21e34b16a596fc2a1861b27e39ba47839fa", "generated 2x2 only");
    const auto original = QUrl::fromLocalFile(tmp.filePath("input.odt"));
    require(QFile::copy(seed.fileName(), original.toLocalFile()), "private input");
    QFile log(out.filePath("events.jsonl"));
    require(log.open(QIODevice::WriteOnly | QIODevice::NewOnly), "new trace");
    auto cfg = lm::RuntimeConfig::discover();
    cfg.profile = tmp.filePath("profile");
    Session s(cfg);
    QSignalSpy saved(&s, &Session::saved), copies(&s, &Session::savedCopy);
    QSignalSpy closeGuard(&s, &Session::protectedAction);
    int seq = 0;
    auto trace = [&](QString event) {
        using namespace std::chrono;
        QJsonObject row{{"event", event}, {"seq", ++seq},
                        {"ns", qint64(duration_cast<nanoseconds>(steady_clock::now().time_since_epoch()).count())},
                        {"dirty", s.dirty()}, {"uncertain", s.dirtyStateUnknown()},
                        {"ready", s.ready()}, {"epoch", qint64(s.documentEpoch())},
                        {"saved", int(saved.size())}, {"copies", int(copies.size())},
                        {"protected", int(closeGuard.size())}};
        if (history) {
            row["history"] = qint64(s.undoRedoHistoryGeneration());
            row["undo"] = int(s.undoHistory().size());
            row["redo"] = int(s.redoHistory().size());
            row["error"] = s.undoRedoHistoryError();
        }
        log.write(QJsonDocument(row).toJson(QJsonDocument::Compact) + "\n");
        log.flush();
    };
    s.open(original);
    require(QTest::qWaitFor([&]{ return s.ready(); }, 20000), "open");
    const auto epoch = s.documentEpoch();
    const auto pid = s.engineProcessId();
    s.command(".uno:JumpToNextTable");
    require(QTest::qWaitFor([&]{
        return s.tableContextGeneration() && s.surroundingText().isEmpty() &&
               s.undoRedoHistoryKnown() && s.undoHistory().isEmpty();
    }, 10000) && !s.dirty() && !s.readOnly(), "clean A1");

    const auto first = QUrl::fromLocalFile(tmp.filePath("first.odt"));
    const auto later = QUrl::fromLocalFile(tmp.filePath("later.odt"));
    if (rapid) {
        // No Save in flight, no storage interception. Try ordinary close at
        // the first point where the session has processed the second reply.
        using View = lm::test::SessionTestAccess;
        const bool accept = mode[2] == "accept";
        require(View::cell(s, 0), "initial A1");
        int replies = 0;
        bool ordered = true;
        QObject observer;
        QObject::connect(View::engine(s), &lm::LibreOfficeEngine::pasteResult, &observer,
            [&](quint64 e, quint64 id, bool ok, const QString &error, bool unknown) {
                ++replies;
                ordered &= e == epoch && id == quint64(replies) && !unknown &&
                           ok == (id == 1 || accept) &&
                           (ok ? error.isEmpty() : error == "Experimental target unconfirmed");
                trace(ok ? "paste-accepted" : "paste-rejected");
                if (replies == 2 && ordered) {
                    s.stop();
                    trace("inline-close");
                }
            });
        trace("initial");
        s.paste(QStringLiteral("A1 中文"));
        s.key(LOK_KEYEVENT_KEYINPUT, 0, 1282);
        s.key(LOK_KEYEVENT_KEYUP, 0, 1282);
        s.paste(accept ? QStringLiteral("B1 value") : QStringLiteral("one\ntwo\nthree"));
        trace("issued");
        require(!replies && s.dirty(), "both requests submitted before delivery");
        require(QTest::qWaitFor([&]{ return replies >= 2; }, 15000) && replies == 2 && ordered,
                "two ordered results");
        require(closeGuard.size() == 1 && s.ready() && s.dirty() && s.documentEpoch() == epoch &&
                s.engineProcessId() == pid && s.documentUrl() == original && !s.recoveryRequired(),
                "first edit protected on second reply");
        require(QTest::qWaitFor([&]{
            return View::cell(s, 1) && s.surroundingText() == (accept ? "B1 value" : "") &&
                   s.undoRedoHistoryKnown() && s.undoHistory().size() == (accept ? 2 : 1);
        }, 10000), "B1 and edit count");
        s.saveCopy(first, epoch);
        require(QTest::qWaitFor([&]{ return !copies.isEmpty(); }, 32000) &&
                copies.size() == 1 && copies.first()[0].toBool() && copies.first()[1].toUrl() == first &&
                saved.isEmpty() && s.dirty() && s.documentUrl() == original, "copy retains dirty");
        trace("copy");
        s.save(later);
        require(QTest::qWaitFor([&]{ return !saved.isEmpty(); }, 32000) &&
                saved.size() == 1 && saved.first()[0].toBool() && s.documentUrl() == later &&
                s.documentEpoch() == epoch && s.engineProcessId() == pid && !s.dirty() &&
                replies == 2 && !s.recoveryRequired(), "explicit save establishes baseline");
        trace("saved");
        require(QFile::copy(original.toLocalFile(), out.filePath("original.odt")) &&
                QFile::copy(first.toLocalFile(), out.filePath("first.odt")) &&
                QFile::copy(later.toLocalFile(), out.filePath("later.odt")), "snapshots");
        s.stop();
        require(QTest::qWaitFor([&]{ return s.lifecycle() == Session::Stopped; }, 10000) &&
                closeGuard.size() == 1, "clean stop without discard");
        trace("stopped");
        return 0;
    }
    if (history) {
        // A second edit can change the stack without changing Undo availability.
        auto counts = [&](int undo, int redo) {
            return s.undoRedoHistoryKnown() && s.undoHistory().size() == undo &&
                   s.redoHistory().size() == redo;
        };
        s.paste(QStringLiteral("A1 中文"));
        require(QTest::qWaitFor([&]{
            return s.surroundingText() == QStringLiteral("A1 中文") && counts(1, 0);
        }, 10000), "first edit");
        s.save(first);
        require(QTest::qWaitFor([&]{ return !saved.isEmpty(); }, 32000) &&
                saved.size() == 1 && saved.first()[0].toBool() && !s.dirty(), "first save");
        require(QFile::copy(first.toLocalFile(), out.filePath("first.odt")), "first snapshot");
        const auto cell = s.tableContextGeneration();
        s.key(LOK_KEYEVENT_KEYINPUT, 0, 1282);
        s.key(LOK_KEYEVENT_KEYUP, 0, 1282);
        // A diagnostic precondition in this generated table, never a key receipt.
        require(QTest::qWaitFor([&]{
            return s.tableContextGeneration() > cell && s.surroundingText().isEmpty() &&
                   s.cursorPosition() == 0 && counts(1, 0);
        }, 10000), "next empty cell");
        QObject observer;
        auto observed = s.undoRedoHistoryGeneration();
        QObject::connect(&s, &Session::changed, &observer, [&] {
            if (observed == s.undoRedoHistoryGeneration()) return;
            observed = s.undoRedoHistoryGeneration();
            trace("history");
        });
        auto snapshot = [&](const QString &name) {
            const auto target = QUrl::fromLocalFile(tmp.filePath(name + ".odt"));
            const auto before = copies.size();
            s.saveCopy(target, epoch);
            require(QTest::qWaitFor([&]{ return copies.size() > before; }, 32000) &&
                    copies.size() == before + 1 && copies.last()[0].toBool() &&
                    copies.last()[1].toUrl() == target && s.documentUrl() == first &&
                    s.documentEpoch() == epoch && s.engineProcessId() == pid &&
                    s.ready() && !s.recoveryRequired(), "copy identity");
            require(QFile::copy(target.toLocalFile(), out.filePath(name + ".odt")), "copy snapshot");
        };
        const auto prior = observed;
        trace("input");
        input(s, mode[1], value);
        const bool complete = QTest::qWaitFor([&]{
            return s.surroundingText() == value && observed > prior && counts(2, 0);
        }, 10000);
        trace(complete ? "populated" : "history-deadline");
        require(s.dirty(), "input remains protected");
        snapshot("later"); // Retain actual contents even on a missing menu update.
        if (complete) {
            for (bool redo : {false, true}) {
                const QString id = redo ? "edit.redo" : "edit.undo";
                const auto generation = observed;
                require(!s.applyUndoRedoHistory(id, 1, epoch, prior) &&
                        !s.applyUndoRedoHistory(id, 1, epoch + 1, generation), "stale rejection");
                require(s.applyUndoRedoHistory(id, 1, epoch, generation), "menu request");
                require(QTest::qWaitFor([&]{
                    return observed > generation && (redo ? counts(2, 0) : counts(1, 1));
                }, 10000), "history movement");
                snapshot(redo ? "redo" : "undo");
            }
        }
        require(QFile::copy(original.toLocalFile(), out.filePath("original.odt")), "original");
        require(s.dirty(), "unsaved edit");
        s.stop();
        require(closeGuard.size() == 1 && s.ready(), "protected stop");
        trace("protected");
        s.stop(true);
        require(QTest::qWaitFor([&]{ return s.lifecycle() == Session::Stopped; }, 10000), "stop");
        trace("stopped");
        return complete ? 0 : 1;
    }
    auto &replies = copy ? copies : saved;
    bool requested = false;
    auto request = [&] {
        requested = true;
        trace("request");
        if (copy) s.saveCopy(first, epoch);
        else s.save(first);
    };
    QObject observer;
    QObject::connect(&s, &Session::changed, &observer, [&] {
        if (nested && !requested && s.dirty() && s.dirtyStateUnknown()) request();
    });
    auto receipt = [&](bool ok) {
        trace(ok ? "accepted" : "refused");
        if (!ok) {
            s.stop();
            trace("close-request");
        }
    };
    QObject::connect(&s, &Session::saved, &observer, receipt);
    QObject::connect(&s, &Session::savedCopy, &observer, receipt);
    trace("issue");
    input(s, mode[1], value);
    trace("returned");
    if (!nested) request();
    require(requested && QTest::qWaitFor([&]{ return !replies.isEmpty(); }, 32000), "initial result");
    require(replies.size() == 1 && (!copy || copies.first()[1].toUrl() == first), "one matching reply");
    const bool ok = replies.first()[0].toBool();
    require(QFile::exists(first.toLocalFile()) == ok, "destination existence");
    if (ok) require(QFile::copy(first.toLocalFile(), out.filePath("first.odt")), "retain first");
    else require(nested && s.dirty() && closeGuard.size() == 1, "close protection");
    require(s.documentUrl() == (ok && !copy ? first : original) &&
            s.documentEpoch() == epoch && s.engineProcessId() == pid &&
            s.ready() && !s.recoveryRequired(), "identity after first decision");
    require(QTest::qWaitFor([&]{ return s.surroundingText() == value; }, 10000), "native observation");
    trace("observed");
    // A distinct destination and command after the input. Never repeat an edit.
    const auto prior = saved.size();
    s.save(later);
    require(QTest::qWaitFor([&]{ return saved.size() > prior; }, 32000) &&
            saved.size() == prior + 1 && saved.last()[0].toBool() &&
            s.documentUrl() == later && s.documentEpoch() == epoch && s.engineProcessId() == pid &&
            copies.size() == int(copy) && !s.recoveryRequired(), "separate later save");
    require(QFile::copy(later.toLocalFile(), out.filePath("later.odt")), "retain later");
    require(QFile::copy(original.toLocalFile(), out.filePath("original.odt")), "retain source");
    trace("later");
    s.stop();
    if (s.ready() && !closeGuard.isEmpty()) s.stop(true);
    require(QTest::qWaitFor([&]{ return s.lifecycle() == Session::Stopped; }, 10000), "stop");
    trace("stopped");
    return ok == nested ? 1 : 0;
} catch (const std::exception &error) {
    qCritical() << "incomplete" << error.what();
    return 3;
}
