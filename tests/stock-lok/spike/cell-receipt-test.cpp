#include "CellReceipt.hxx"
#include "PairSave.hxx"
#include <cstdio>
#include <cstdlib>

using stock_probe::CellReceipt;
using stock_probe::PairSave;
using Effect = CellReceipt::Effect;

static void check(bool allowed, int line) {
    if (!allowed) {
        std::fprintf(stderr, "cell receipt failed at line %d\n", line);
        std::exit(1);
    }
}
#define CHECK(expr) check((expr), __LINE__)

int main() {
    const auto one = QVariant::fromValue(quint64{1});
    const auto two = QVariant::fromValue(quint64{2});
    const QVariantMap positive{{"intent", one}, {"readbackIntent", one},
                               {"accepted", true}, {"unconfirmed", false}, {"error", QString()}};
    const QVariantMap negative{{"intent", one}, {"refusedIntent", one},
                               {"accepted", false}, {"unconfirmed", false}, {"error", QStringLiteral("guard")}};
    for (bool applied : {true, false}) {
        const auto &valid = applied ? positive : negative;
        const QString proof = applied ? "readbackIntent" : "refusedIntent";
        const auto receipt = CellReceipt::read(7, 7, valid);
        CHECK(receipt.intent == 1 && receipt.effect == (applied ? Effect::Applied : Effect::NotStarted));
        CHECK(!CellReceipt::read(7, 6, valid).intent);
        CHECK(!CellReceipt::read(0, 0, valid).intent);

        auto unknown = [](const QVariantMap &p) {
            const auto observed = CellReceipt::read(7, 7, p);
            CHECK(observed.effect == Effect::Unknown);
            // The other edit's positive receipt cannot authorize storage.
            PairSave pair(7);
            const auto now = PairSave::Clock::now();
            CHECK(pair.issue(7, 1) && pair.issue(7, 2));
            CHECK(pair.reserve(7, PairSave::Storage::Current, 1, now + std::chrono::seconds(1)));
            pair.receipt(7, observed.intent, observed.effect == Effect::Applied);
            pair.receipt(7, 2, true);
            CHECK(pair.take(7, PairSave::Storage::Current, 1, now) == PairSave::Action::Refuse);
        };
        for (const auto &key : valid.keys()) {
            auto p = valid;
            p.remove(key);
            unknown(p);
            p[key] = QVariant();
            unknown(p);
        }
        auto change = [&](const QString &key, const QVariant &value) {
            auto p = valid;
            p[key] = value;
            unknown(p);
        };
        for (const auto &field : {proof, QStringLiteral("intent")}) {
            change(field, QStringLiteral("1"));
            change(field, 1);
            change(field, QVariant::fromValue(quint64{0}));
            change(field, two);
        }
        change("accepted", !applied);
        change("accepted", int(applied));
        change("unconfirmed", true);
        change("unconfirmed", 0);
        change("error", applied ? QStringLiteral("contradiction") : QString());
        change(applied ? "refusedIntent" : "readbackIntent", one);
    }
}
