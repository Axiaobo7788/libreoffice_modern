#pragma once
// Disposable 26.8 SDK control for single-view text paste. No state cached between requests.
#include <atomic>
#include <cppuhelper/bootstrap.hxx>
#include <cppuhelper/implbase1.hxx>
#include <com/sun/star/frame/Desktop.hpp>
#include <com/sun/star/frame/XDispatchProvider.hpp>
#include <com/sun/star/frame/XModel.hpp>
#include <com/sun/star/frame/XStatusListener.hpp>
#include <com/sun/star/frame/XStorable.hpp>
#include <com/sun/star/util/URLTransformer.hpp>

namespace stock_probe {
namespace access {
namespace api = com::sun::star;
using api::uno::Reference;
using api::uno::UNO_QUERY_THROW;
class Listener final : public cppu::WeakImplHelper1<api::frame::XStatusListener> {
    std::atomic<unsigned> reports{0};
    std::atomic<bool> writable{false};
public:
    void SAL_CALL statusChanged(const api::frame::FeatureStateEvent &e) override {
        bool enabled = false;
        writable.store(e.FeatureURL.Complete == rtl::OUString::createFromAscii(".uno:EditDoc") &&
                       !e.Requery && e.IsEnabled && (e.State >>= enabled) && enabled);
        reports.fetch_add(1);
    }
    void SAL_CALL disposing(const api::lang::EventObject &) override { reports.fetch_add(2); }
    bool confirmed() const { return reports.load() == 1 && writable.load(); }
};
class Access {
    Reference<api::uno::XComponentContext> context;
public:
    enum class Check { Medium, CurrentView };
    bool writable(const char *url, Check check) {
        try {
            if (!url || !*url)
                return false;
            if (!context.is())
                context = cppu::defaultBootstrap_InitialComponentContext();
            auto models = api::frame::Desktop::create(context)->getComponents()->createEnumeration();
            if (!models->hasMoreElements())
                return false;
            Reference<api::frame::XModel> model(models->nextElement(), UNO_QUERY_THROW);
            auto expected = rtl::OUString::fromUtf8(url);
            if (models->hasMoreElements() || model->getURL() != expected)
                return false;
            Reference<api::frame::XStorable> media(model, UNO_QUERY_THROW);
            auto controller = model->getCurrentController();
            if (!controller.is() || controller->getModel() != model ||
                !media->hasLocation() || media->getLocation() != expected || media->isReadonly())
                return false;
            if (check == Check::Medium)
                return true;
            Reference<api::frame::XDispatchProvider> frame(controller->getFrame(), UNO_QUERY_THROW);
            api::util::URL command;
            command.Complete = rtl::OUString::createFromAscii(".uno:EditDoc");
            if (!api::util::URLTransformer::create(context)->parseStrict(command))
                return false;
            auto dispatch = frame->queryDispatch(command, rtl::OUString(), 0);
            if (!dispatch.is())
                return false;
            auto *status = new Listener;
            Reference<api::frame::XStatusListener> listener(status);
            dispatch->addStatusListener(listener, command);
            const bool synchronous = status->confirmed();
            dispatch->removeStatusListener(listener, command);
            return synchronous && status->confirmed() &&
                   controller == model->getCurrentController() && model->getURL() == expected &&
                   !media->isReadonly();
        } catch (const api::uno::Exception &) {
            return false;
        }
    }
    void stop() {
        if (!context.is())
            return;
        Reference<api::lang::XComponent>(context, UNO_QUERY_THROW)->dispose();
        context.clear();
    }
};
} // namespace access
} // namespace stock_probe
