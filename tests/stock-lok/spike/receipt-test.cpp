// Fault checks for the single-operation receipt. No office, GUI or user profile.
#define LOK_USE_UNSTABLE_API
#include <LibreOfficeKit/LibreOfficeKit.h>
#include "QueueFence.hxx"
#include "GuardedPaste.hxx"
#include <cstdio>
using namespace std::chrono;
using stock_probe::Receipt;
using stock_probe::GuardedPaste;

constexpr auto single = GuardedPaste::Shape::SingleLine;
constexpr auto paired = GuardedPaste::Shape::UpToTwoParagraphs;
static_assert(GuardedPaste::admits("B1 value", single));
static_assert(!GuardedPaste::admits("first\nsecond", single));
static_assert(GuardedPaste::admits("first\nsecond", paired));
static_assert(!GuardedPaste::admits("", paired));
static_assert(!GuardedPaste::admits("\nsecond", paired));
static_assert(!GuardedPaste::admits("first\n", paired));
static_assert(!GuardedPaste::admits("a\nb\nc", paired));
static_assert(!GuardedPaste::admits("a\r\nb", paired));
static_assert(!GuardedPaste::admits("a\tb", paired));
static_assert(!GuardedPaste::admits(std::string_view("a\0b", 3), paired));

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
