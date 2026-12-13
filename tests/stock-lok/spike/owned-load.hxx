// Disposable experiment. No event pumping on the caller, no Qt-owned state accessed by notify.
#pragma once
#include <atomic>
#include <future>
#include <string>
namespace stock_probe {
class Load final : public cppu::WeakImplHelper1<css::awt::XCallback> {
    const sal_Int64 epoch;
    LibreOfficeKit *const office;
    const std::string url;
    const LibreOfficeKitCallback observer;
    void *const data;
    std::promise<LibreOfficeKitDocument *> done;
    std::atomic<bool> entered{false};
public:
    Load(sal_Int64 ticket, LibreOfficeKit *o, const char *u, LibreOfficeKitCallback cb, void *ctx)
        :epoch(ticket),office(o),url(u),observer(cb),data(ctx) {}
    void SAL_CALL notify(const css::uno::Any &value) override {
        sal_Int64 token=0;
        if (!(value >>= token) || epoch != token || entered.exchange(true)) std::_Exit(74);
        LibreOfficeKitDocument *doc=office->pClass->documentLoad(office, url.c_str());
        if(doc && doc->pClass && doc->pClass->nSize==sizeof(LibreOfficeKitDocumentClass))
            doc->pClass->registerCallback(doc,observer,data);
        done.set_value(doc);
    }
    LibreOfficeKitDocument *run(css::uno::Reference<css::awt::XRequestCallback> queue) {
        auto result=done.get_future();
        css::uno::Reference<css::awt::XCallback> keep(this);
        try {
            queue->addCallback(keep,css::uno::Any(epoch));
            if(result.wait_for(std::chrono::seconds(15)) != std::future_status::ready) std::_Exit(75);
            return result.get();
        } catch(...) { std::_Exit(76); }
    }
};
}
