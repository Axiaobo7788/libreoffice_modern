// Experimental admission control. Only the private offscreen launcher supplies inputs.
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include <QClipboard>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QtCore/qtestsupport_core.h>
#include <cstdio>

int main(int argc, char **argv) {
    if (argc != 1 || qgetenv("QT_QPA_PLATFORM") != "offscreen"
        || qEnvironmentVariableIsEmpty("LM_GUI_TEST_ISOLATION_MANIFEST")
        || qEnvironmentVariableIsSet("DISPLAY") || qEnvironmentVariableIsSet("WAYLAND_DISPLAY")
        || qgetenv("LM_RUNTIME_REQUIRE_MANIFEST") != "1")
        return 2;
    QGuiApplication app(argc, argv);
    std::setbuf(stdout, nullptr);
    QElapsedTimer clock;
    clock.start();
    QGuiApplication::clipboard()->setText("Initial paste");
    lm::DocumentSession session(lm::RuntimeConfig::discover());
    lm::CommandRegistry registry(&session);
    auto file = [](QString name) { return QUrl::fromLocalFile(QDir::current().absoluteFilePath(name)); };
    int failures = 0;
    qint64 helper = 0;
    for (int i = 0; i < 4; ++i) {
        const bool blank = i == 3, locked = i == 0 || i == 2;
        const auto input = blank ? QUrl() : file(QString("input%1.odt").arg(i));
        const auto target = file(QString("copy%1.odt").arg(i));
        if (QFileInfo::exists(target.toLocalFile())) return 3;
        if (!blank) {
            QFileInfo f(input.toLocalFile());
            if (!f.isFile() || f.isSymLink() || f.isWritable() == locked) return 4;
        }
        const auto epoch = session.documentEpoch() + 1;
        bool attempted = false, invoked = false, dirty = false, advertised = false;
        bool firstReadOnly = false, copied = false;
        int copies = 0;
        QObject observer;
        auto log = [&](const char *step) {
            const QJsonObject event{{"step", step}, {"ns", clock.nsecsElapsed()},
                {"epoch", qint64(session.documentEpoch())}, {"helper", session.engineProcessId()},
                {"readOnly", session.readOnly()}, {"enabled", registry.get("edit.paste")->enabled},
                {"invoked", invoked}, {"dirtySeen", dirty}, {"dirty", session.dirty()},
                {"undo", session.undoHistory().size()}, {"error", session.error()}};
            std::puts(QJsonDocument(event).toJson(QJsonDocument::Compact).constData());
        };
        QObject::connect(&session, &lm::DocumentSession::savedCopy, &observer, [&](bool ok, QUrl url) {
            ++copies;
            copied = ok && url == target;
        });
        QObject::connect(&session, &lm::DocumentSession::changed, &observer, [&] {
            if (!session.ready() || session.documentEpoch() != epoch) return;
            dirty |= session.dirty();
            if (attempted) return;
            attempted = true;
            firstReadOnly = session.readOnly();
            advertised = registry.get("edit.paste")->enabled;
            log("first ready");
            invoked = registry.trigger("edit.paste");
            log("dispatched");
        });
        if (blank) session.createWriter(true);
        else session.open(input, true);
        if (!QTest::qWaitFor([&] { return attempted; }, 20000)) {
            log("open failed");
            return 5;
        }
        if (!i) helper = session.engineProcessId();
        if (!QTest::qWaitFor([&] {
                return session.undoRedoHistoryKnown()
                    && (locked || (session.undoHistory().size() == 1
                        && session.surroundingText().startsWith("Initial paste")));
            }, 12000)) {
            log("history unavailable");
            return 6;
        }
        session.saveCopy(target, epoch);
        if (!QTest::qWaitFor([&] { return copies > 0; }, 30000) || copies != 1 || !copied) {
            log("copy failed");
            return 7;
        }
        log("copied");
        if (session.documentEpoch() != epoch || session.documentUrl() != input
            || !session.ready() || session.recoveryRequired() || helper <= 0
            || session.engineProcessId() != helper) return 8;
        if (firstReadOnly != locked || advertised == locked || invoked == locked
            || dirty == locked || session.dirty() == locked || session.readOnly() != locked
            || session.undoHistory().size() != (locked ? 0 : 1)) ++failures;
    }
    session.stop(true);
    if (!QTest::qWaitFor([&] {
            return session.lifecycle() == lm::DocumentSession::Stopped && !session.engineProcessId();
        }, 16000)) return 9;
    return failures ? 1 : 0;
}
