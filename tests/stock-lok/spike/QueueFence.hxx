// Experimental pinned SVP/LOK 26.8.3.1 only. A dispatch boundary, NOT an edit receipt.
#pragma once
#include <com/sun/star/awt/AsyncCallback.hpp>
#include <com/sun/star/awt/XCallback.hpp>
#include <com/sun/star/lang/XComponent.hpp>
#include <cppuhelper/bootstrap.hxx>
#include <cppuhelper/implbase1.hxx>
#include <chrono>
#include <condition_variable>
#include <limits>
#include <mutex>

namespace stock_probe {
// A distinct object per request. A delayed callback never dereferences a worker or a document.
class Receipt final : public cppu::WeakImplHelper1<css::awt::XCallback> {
    std::mutex mutex;
    std::condition_variable changed;
    enum State { Waiting, Matched, Invalid } state = Waiting;
    const sal_Int64 wanted;
public:
    explicit Receipt(sal_Int64 operation) : wanted(operation) {}
    void SAL_CALL notify(const css::uno::Any &arg) override {
        std::lock_guard guard(mutex);
        if (state != Waiting) return;
        sal_Int64 id = 0;
        state = (arg >>= id) && id == wanted ? Matched : Invalid;
        changed.notify_one();
    }
    bool wait(std::chrono::steady_clock::time_point deadline) {
        std::unique_lock guard(mutex);
        changed.wait_until(guard, deadline, [this]{ return state != Waiting; });
        bool matched = state == Matched && std::chrono::steady_clock::now() <= deadline;
        state = Invalid;
        return matched;
    }
};

class QueueFence {
    css::uno::Reference<css::uno::XComponentContext> context;
    css::uno::Reference<css::awt::XRequestCallback> queue;
    sal_Int64 serial = 0;
    bool usable = false;
public:
    auto requestQueue() const { return queue; }
    auto ctx() const { return context; }
    bool start() {
        if (context.is()) return false;
        try {
            context = cppu::defaultBootstrap_InitialComponentContext();
            queue = css::awt::AsyncCallback::create(context);
            usable = queue.is();
        } catch (const css::uno::Exception &) { usable = false; }
        return usable;
    }
    sal_Int64 reserve() {
        if (!usable || serial == std::numeric_limits<sal_Int64>::max()) return 0;
        return ++serial;
    }
    bool synchronize() {
        if (!reserve()) return false;
        usable = false;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        auto *receipt = new Receipt(serial);
        css::uno::Reference<css::awt::XCallback> callback(receipt);
        try {
            queue->addCallback(callback, css::uno::Any(serial));
            usable = receipt->wait(deadline);
        } catch (const css::uno::Exception &) { return false; }
        return usable;
    }
    void stop() {
        usable = false;
        queue.clear();
        if (context.is()) {
            css::uno::Reference<css::lang::XComponent>(context, css::uno::UNO_QUERY_THROW)->dispose();
            context.clear();
        }
    }
};
}
