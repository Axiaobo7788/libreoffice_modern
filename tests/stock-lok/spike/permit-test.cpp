// No Kit, Qt, user document or clock delay. Retain checks under NDEBUG.
#include "PastePermit.hxx"
#include <cstdio>
using stock_probe::PastePermit;

int main() {
    PastePermit p;
    constexpr auto now = PastePermit::Clock::time_point{};
    constexpr auto end = now + std::chrono::seconds(3);
    auto start = [&] { return p.begin(42, end); };
    if (p.begin(0, end) || p.bind(0, 0, 13) || p.consume(0, 0, 13, now)) return 1;
    auto t = start();
    if (!t || p.bind(t, 41, 13) || p.bind(t, 42, 0) || p.consume(t, 42, 13, now)) return 2;
    t = start();
    if (!p.bind(t, 42, 13) || p.bind(t, 42, 14) || p.consume(t, 42, 14, now)
        || p.consume(t, 42, 13, now)) return 3;
    t = start();
    if (!p.bind(t, 42, 13) || p.consume(t, 43, 13, now)) return 4;
    t = start();
    if (!p.bind(t, 42, 13) || p.consume(t, 42, 13, end)
        || p.consume(t, 42, 13, now)) return 5;
    t = start();
    if (!p.bind(t, 42, 13)) return 6;
    p.invalidate();
    if (p.consume(t, 42, 13, now)) return 7;
    auto older = start();
    if (!p.bind(older, 42, 13)) return 8;
    t = start();
    if (t == older || !p.bind(t, 42, 14) || p.consume(older, 42, 13, now)
        || !p.consume(t, 42, 14, now) || p.consume(t, 42, 14, now)) return 9;
    std::puts("Checked paste intent binding, epoch, cancellation, expiry and one-shot delivery.");
}
