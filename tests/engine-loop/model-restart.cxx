// Linux-only lock ownership control. The launcher supplies a private directory
// and one synthetic document. Never read, delete or manufacture a Writer lock.
#include "commands/CommandRegistry.h"
#include "document/DocumentSession.h"
#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QtCore/qtestsupport_core.h>
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
extern "C" {
#include <sys/pidfd.h>
}

using lm::DocumentSession;

static bool openModel(DocumentSession &doc, lm::CommandRegistry &commands,
                      const QUrl &input, bool locked) {
    QObject observer;
    QString edit;
    bool first = false, bad = false;
    QObject::connect(&doc, &DocumentSession::commandState, &observer,
                     [&](QString id, QString value) {
        if (id == ".uno:EditDoc") edit = value;
    });
    QObject::connect(&doc, &DocumentSession::changed, &observer, [&] {
        if (!doc.ready()) return;
        if (!first) {
            first = true;
            std::printf("ready readonly=%d paste=%d\n", doc.readOnly(),
                        commands.get("edit.paste")->enabled);
        }
        bad |= doc.readOnly() != locked || doc.dirty()
            || (locked && commands.get("edit.paste")->enabled);
    });
    doc.open(input);
    if (!QTest::qWaitFor([&] {
            return doc.ready() && !edit.isEmpty() && doc.undoRedoHistoryKnown();
        }, 30000)) return false;
    std::printf("EditDoc=%s readonly=%d paste=%d\n", qPrintable(edit), doc.readOnly(),
                commands.get("edit.paste")->enabled);
    return first && !bad && doc.documentUrl() == input && !doc.recoveryRequired()
        && edit == (locked ? "false" : "true") && doc.readOnly() == locked
        && commands.get("edit.paste")->enabled != locked && !doc.dirty()
        && doc.undoHistory().isEmpty() && doc.redoHistory().isEmpty();
}

static bool stopped(DocumentSession &doc) {
    doc.stop(true);
    return QTest::qWaitFor([&] {
        return doc.lifecycle() == DocumentSession::Stopped && !doc.engineProcessId();
    }, 16000);
}

int main(int argc, char **argv) {
    if (argc != 1 || qgetenv("QT_QPA_PLATFORM") != "offscreen"
        || qEnvironmentVariableIsEmpty("LM_GUI_TEST_ISOLATION_MANIFEST")
        || qEnvironmentVariableIsSet("DISPLAY") || qEnvironmentVariableIsSet("WAYLAND_DISPLAY")
        || qgetenv("LM_RUNTIME_REQUIRE_MANIFEST") != "1") return 2;
    QGuiApplication app(argc, argv);
    std::setbuf(stdout, nullptr);
    const auto config = lm::RuntimeConfig::discover();
    const QDir parent(config.profile);
    const auto cwd = QDir::current();
    if (parent.exists() || config.profile != cwd.filePath("profile")
        || !cwd.canonicalPath().startsWith(QDir::temp().canonicalPath() + "/")
        || !QFileInfo("input1.odt").isFile() || QFileInfo("input1.odt").isSymLink()
        || QFileInfo::exists("copy1.odt")) return 3;
    const auto input = QUrl::fromLocalFile(cwd.filePath("input1.odt"));
    const auto target = QUrl::fromLocalFile(cwd.filePath("copy1.odt"));
    QGuiApplication::clipboard()->setText("Initial paste");
    DocumentSession owner(config);
    lm::CommandRegistry commands(&owner);
    if (!openModel(owner, commands, input, false)) return 4;
    auto roots = [&] { return parent.entryList({"helper-*"}, QDir::Dirs | QDir::NoSymLinks); };
    const auto original = roots();
    if (original.size() != 1) return 5;
    const auto install = parent.filePath(original.first() + "/installation");
    QFile marker(install + "/synthetic-session-marker");
    if (!marker.open(QIODevice::WriteOnly | QIODevice::NewOnly)) return 6;
    marker.close();
    const auto epoch = owner.documentEpoch();
    const auto pid = owner.engineProcessId();
    if (pid <= 0) return 7;
    const int child = pidfd_open(pid, 0);
    if (child < 0) return 8;
    // A pidfd pins the target even if the helper exits during the check.
    const auto exe = QFileInfo(QString("/proc/%1/exe").arg(pid)).canonicalFilePath();
    siginfo_t status{};
    const bool sent = exe == app.applicationDirPath() + "/lm-lok-worker"
        && waitid(P_PIDFD, child, &status, WEXITED | WNOHANG | WNOWAIT) == 0 && !status.si_pid
        && pidfd_send_signal(child, SIGKILL, nullptr, 0) == 0;
    ::close(child);
    if (!sent || !QTest::qWaitFor([&] {
            return !owner.ready() && !commands.get("edit.paste")->enabled
                && !owner.error().isEmpty();
        }, 10000) || owner.dirty() || !QFileInfo::exists(".~lock.input1.odt#")) return 9;
    std::puts("owner lost, lock present");
    {
        DocumentSession other(config);
        lm::CommandRegistry foreign(&other);
        if (!openModel(other, foreign, input, true) || roots().size() != 2
            || foreign.trigger("edit.paste") || other.dirty() || !stopped(other)
            || roots() != original || !QFileInfo::exists(".~lock.input1.odt#")) return 10;
        std::puts("foreign session denied");
    }
    if (!openModel(owner, commands, input, false) || roots() != original
        || !QFileInfo(install).isDir() || marker.exists() || owner.documentEpoch() <= epoch
        || owner.engineProcessId() <= 0 || owner.engineProcessId() == pid) return 11;
    std::puts("new process, same namespace, old marker absent");
    if (!commands.trigger("edit.paste") || !QTest::qWaitFor([&] {
            return owner.surroundingText().startsWith("Initial paste") && owner.dirty()
                && owner.undoHistory().size() == 1;
        }, 12000)) return 12;
    int copies = 0;
    bool copied = false;
    QObject observer;
    QObject::connect(&owner, &DocumentSession::savedCopy, &observer, [&](bool ok, QUrl url) {
        ++copies;
        copied = ok && url == target;
    });
    owner.saveCopy(target, owner.documentEpoch());
    if (!QTest::qWaitFor([&] { return copies; }, 30000) || !copied || copies != 1
        || !owner.dirty() || owner.readOnly() || owner.documentUrl() != input
        || owner.undoHistory().size() != 1 || !stopped(owner) || !roots().isEmpty()
        || QFileInfo::exists(".~lock.input1.odt#")) return 13;
    std::puts("copy acknowledged, clean shutdown");
    return 0;
}
