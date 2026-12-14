#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
int main() {
    std::setbuf(stdout, nullptr);
    const char* program = std::getenv("PROGRAM");
    const char* profile = std::getenv("PROFILE");
    if (!program || !profile || !std::getenv("SAL_USE_VCLPLUGIN")
        || std::strcmp(std::getenv("SAL_USE_VCLPLUGIN"), "svp")
        || std::getenv("SAL_LOK_OPTIONS") || std::getenv("WAYLAND_DISPLAY")
        || std::getenv("DISPLAY")) return 2;
    auto *office = lok_init_2(program, profile);
    if (!office || office->pClass->nSize != sizeof(LibreOfficeKitClass)) return 3;
    auto *v = office->pClass->getVersionInfo(office);
    if (!v) return 4;
    std::printf("version=%s\n", v);
    office->pClass->freeError(v);
    office->pClass->destroy(office);
    std::puts("destroyed");
}
