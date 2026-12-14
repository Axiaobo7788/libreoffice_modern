// Stand-ins for the inputs to ImplSVMain's already-initialized branch.
#include <cstdlib>

struct Data {
    struct {
        bool mbInAppMain;
        bool mbInAppExecute;
        bool mbAppQuit;
    } maAppData;
    bool mbDeInit;
    void* mpPollClosure;
    void* mpApp;
} data;

bool initialized, active, poll, mainThread;
struct Application {
    static bool IsMainThread() { return mainThread; }
};
int calls;
bool IsVCLInit() { return initialized; }
namespace comphelper::LibreOfficeKit { bool isActive() { return active; } }
namespace vcl::lok { bool isUnipoll() { return poll; } }

int enter();
struct Sal {
    int SVMainRun() {
        if (++calls != 1) std::abort();
        data.maAppData.mbInAppMain = true;
        if (enter() != EXIT_SUCCESS) std::abort();
        data.maAppData.mbInAppMain = false;
        return 23;
    }
};
Sal* GetSalInstance() {
    static Sal instance;
    return &instance;
}

int enter() {
    [[maybe_unused]] auto* pSVData = &data;
#include "decision.inc"
    return 17; // normal initialization path
}

int main() {
    for (unsigned mask = 0; mask < 1024; ++mask) {
        calls = 0;
        initialized = mask & 1;
        active = mask & 2;
        poll = mask & 4;
        data.mpPollClosure = mask & 8 ? &data : nullptr;
        data.maAppData.mbInAppMain = mask & 16;
        data.maAppData.mbInAppExecute = mask & 32;
        data.maAppData.mbAppQuit = mask & 64;
        data.mbDeInit = mask & 128;
        data.mpApp = mask & 256 ? &data : nullptr;
        mainThread = mask & 512;
        const bool run = EXPECT_ENTRY && mask == (15 | 256 | 512);
        if (enter() != (!initialized ? 17 : run ? 23 : EXIT_SUCCESS) || calls != int(run))
            return EXIT_FAILURE;
    }
}
