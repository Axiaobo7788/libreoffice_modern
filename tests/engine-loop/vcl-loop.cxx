// Internal regression at the Linux SVP boundary, independent of Writer and Qt.
#include <sal/config.h>
#include <sal/main.h>
#include <comphelper/lok.hxx>
#include <comphelper/processfactory.hxx>
#include <cppuhelper/bootstrap.hxx>
#include <com/sun/star/lang/XMultiServiceFactory.hpp>
#include <com/sun/star/uno/XComponentContext.hpp>
#include <vcl/lok.hxx>
#include <vcl/svapp.hxx>
#include <vcl/svmain.hxx>

#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <thread>

namespace {
struct Trace {
    std::thread::id owner;
    unsigned mains = 0, polls = 0, nested = 0;
} trace;

int pollOnce(void* closure, int) {
    if (closure != &trace || trace.owner != std::this_thread::get_id()
        || !Application::IsInMain() || !Application::IsInExecute()
        || ++trace.polls != 1)
        std::abort();
    std::puts("caller poll");
    return -1;
}
void wake(void* closure) {
    if (closure != &trace) std::abort();
}
class Client final : public Application {
    int Main() override {
        if (++trace.mains != 1 || !IsInMain() || !IsMainThread()) std::abort();
        if (SVMain() != EXIT_SUCCESS) std::abort();
        ++trace.nested;
        std::puts("nested entry suppressed");
        Execute();
        return 23;
    }
};
}

static int run(std::string_view mode)
{
    if (mode != "kit" && mode != "inactive" && mode != "no-poll" && mode != "null")
        return 2;
    trace.owner = std::this_thread::get_id();
    try {
        const auto* ini = std::getenv("URE_BOOTSTRAP");
        if (!ini) return 2;
        auto context = cppu::defaultBootstrap_InitialComponentContext(OUString::fromUtf8(ini));
        css::uno::Reference<css::lang::XMultiServiceFactory> factory(
            context->getServiceManager(), css::uno::UNO_QUERY_THROW);
        comphelper::setProcessServiceFactory(factory);
        Client app;
        comphelper::LibreOfficeKit::setActive(mode != "inactive");
        if (!InitVCL()) return 3;
        std::puts("initialized");
        if (mode != "no-poll")
            vcl::lok::registerPollCallbacks(pollOnce, wake, mode == "null" ? nullptr : &trace);
        Application::UpdateMainThread();
        const int result = SVMain();
        // Negative poll returned from Execute. A second SVMain must not
        // restart a quitting Kit even while callbacks are still registered.
        if (trace.polls && SVMain() != EXIT_SUCCESS) return 5;
        std::printf("return=%d main=%u nested=%u polls=%u\n",
                    result, trace.mains, trace.nested, trace.polls);
        if (mode == "inactive") {
            vcl::lok::unregisterPollCallbacks();
            DeInitVCL();
        }
        return 0;
    } catch (const css::uno::Exception& e) {
        std::fprintf(stderr, "UNO: %s\n", e.Message.toUtf8().getStr());
        return 4;
    }
}

SAL_IMPLEMENT_MAIN()
{
    std::setbuf(stdout, nullptr);
    const char* value = std::getenv("LOOP_CASE");
    const char* plugin = std::getenv("SAL_USE_VCLPLUGIN");
    if (!value || !plugin || std::string_view(plugin) != "svp") return 2;
    if (std::string_view(value) != "worker") return run(value);
    int result = 2;
    std::thread([&] { result = run("kit"); }).join();
    return result;
}
