// Linux SVP startup probe. A matching LibreOfficeKit include tree is required.
// No document, Qt, SDK or access to Kit after runLoop returns.
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unistd.h>

namespace {
struct Probe {
    std::atomic<int> polls{}, wakes{};
} probe; // Must outlive wakeups on other threads.

Probe &context(void *data) {
    if (data != &probe) std::_Exit(5);
    return *static_cast<Probe *>(data);
}

int pollOnce(void *data, int) {
    if (++context(data).polls == 1) std::printf("poll=%d\n", gettid());
    return -1;
}

void wake(void *data) { ++context(data).wakes; }

void run(bool withClosure) {
    std::printf("pid=%d caller=%d context=%s\n", getpid(), gettid(),
                withClosure ? "owned" : "null");
    auto *office = lok_init_2(std::getenv("PROGRAM"), std::getenv("PROFILE"));
    if (!office || !office->pClass || office->pClass->nSize != sizeof(LibreOfficeKitClass)
        || !office->pClass->runLoop) std::_Exit(2);
    char *v = office->pClass->getVersionInfo(office);
    if (!v || !std::strstr(v, std::getenv("BUILD"))) std::_Exit(3);
    std::printf("version=%s\n", v);
    office->pClass->freeError(v);
    std::puts("enter");
    office->pClass->runLoop(office, pollOnce, wake, withClosure ? &probe : nullptr);
    std::printf("returned polls=%d wakes=%d\n", probe.polls.load(), probe.wakes.load());
}
}

int main(int argc, char **) {
    std::setbuf(stdout, nullptr);
    const auto *role = std::getenv("THREAD");
    const auto *closure = std::getenv("CLOSURE");
    const auto *plugin = std::getenv("SAL_USE_VCLPLUGIN");
    const auto *options = std::getenv("SAL_LOK_OPTIONS");
    if (argc != 1 || !std::getenv("PROGRAM") || !std::getenv("PROFILE")
        || !std::getenv("BUILD") || !std::getenv("TMPDIR") || !role || !closure
        || !plugin || std::strcmp(plugin, "svp") || !options || std::strcmp(options, "unipoll")
        || (std::strcmp(closure, "owned") && std::strcmp(closure, "null"))) return 4;
    const bool owned = std::strcmp(closure, "owned") == 0;
    if (!std::strcmp(role, "worker")) std::thread(run, owned).join();
    else if (!std::strcmp(role, "main")) run(owned);
    else return 4;
    std::_Exit(probe.polls ? 0 : 1);
}
