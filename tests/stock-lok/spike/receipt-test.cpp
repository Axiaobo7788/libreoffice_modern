// Fault checks for the single-operation receipt. No office, GUI or user profile.
#include "QueueFence.hxx"
#include <cstdio>
using namespace std::chrono;
using stock_probe::Receipt;

int main() {
    // References keep the callback alive independently of the waiting caller.
    auto first = new Receipt(1);
    css::uno::Reference<css::awt::XCallback> keepFirst(first);
    first->notify(css::uno::Any(sal_Int64(1)));
    first->notify(css::uno::Any(sal_Int64(1)));
    if (!first->wait(steady_clock::now() + seconds(1))) return 1;
    if (first->wait(steady_clock::now() + seconds(1))) return 2;

    auto stale = new Receipt(2);
    css::uno::Reference<css::awt::XCallback> keepStale(stale);
    stale->notify(css::uno::Any(sal_Int64(1)));
    stale->notify(css::uno::Any(sal_Int64(2)));
    if (stale->wait(steady_clock::now() + seconds(1))) return 3;

    auto expired = new Receipt(3);
    css::uno::Reference<css::awt::XCallback> keepExpired(expired);
    if (expired->wait(steady_clock::now())) return 4;
    expired->notify(css::uno::Any(sal_Int64(3)));
    if (expired->wait(steady_clock::now() + seconds(1))) return 5;

    auto malformed = new Receipt(4);
    css::uno::Reference<css::awt::XCallback> keepMalformed(malformed);
    malformed->notify(css::uno::Any());
    if (malformed->wait(steady_clock::now() + seconds(1))) return 6;
    std::puts("valid, duplicate, stale, expired, late and malformed receipts checked");
}
