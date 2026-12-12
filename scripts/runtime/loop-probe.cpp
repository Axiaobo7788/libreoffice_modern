// Minimal diagnostic only: no document load or unstable document API calls.
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QUrl>
#include <cstdio>
#include <cstdlib>
#include <thread>
int poll(void *data, int) {
  ++*static_cast<int *>(data);
  return -1;
}
void wake(void *) {}
int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  const auto root = qEnvironmentVariable("LM_PROBE_RUNTIME");
  if (root.isEmpty() || argc != 1) return 2;
  QTemporaryDir profile;
  qputenv("SAL_USE_VCLPLUGIN", "svp");
  qputenv("SAL_DISABLE_OPENCL", "1");
  qputenv("OOO_DISABLE_RECOVERY", "1");
  qputenv("SAL_LOK_OPTIONS", "unipoll:compact_fonts");
  qputenv("URE_BOOTSTRAP", QUrl::fromLocalFile(root + "/program/fundamentalrc").toEncoded());
  int polls = 0;
  std::thread worker([&] {
    // Internal arguments are environment-only: soffice also parses argv.
    auto *office = lok_init_2((root + "/program").toUtf8().constData(),
                             QUrl::fromLocalFile(profile.path()).toEncoded().constData());
    if (!office) return;
    auto *version = office->pClass->getVersionInfo(office);
    std::printf("version=%s\n", version);
    std::free(version);
    office->pClass->runLoop(office, poll, wake, &polls);
    // Diagnostic stops at loop return. Owned teardown is separately tested
    // by the production worker, whose known global-exit crash remains open.
  });
  worker.join();
  std::printf("polls=%d\n", polls);
  std::fflush(stdout);
  profile.remove();
  std::_Exit(polls ? 0 : 1);
}
