#pragma once

#include <QVariantMap>

namespace stock_probe {
// Disposable table experiment only. Neither a missing field nor QVariant's
// conversion of it to false establishes that the worker made no change.
struct CellReceipt {
    enum class Effect { Unknown, Applied, NotStarted };
    quint64 intent = 0;
    Effect effect = Effect::Unknown;

    static CellReceipt read(quint64 current, quint64 epoch, const QVariantMap &p) {
        const auto number = [](const QVariant &v) -> quint64 {
            return v.metaType() == QMetaType::fromType<quint64>() ? v.toULongLong() : 0;
        };
        const auto id = number(p.value("intent"));
        if (!current || current != epoch || !id) return {};
        const auto accepted = p.value("accepted");
        const auto pending = p.value("unconfirmed");
        const auto error = p.value("error");
        if (accepted.metaType() != QMetaType::fromType<bool>() ||
            pending.metaType() != QMetaType::fromType<bool>() || pending.toBool() ||
            error.metaType() != QMetaType::fromType<QString>())
            return {id};
        if (accepted.toBool() && error.toString().isEmpty() &&
            !p.contains("refusedIntent") && number(p.value("readbackIntent")) == id)
            return {id, Effect::Applied};
        if (!accepted.toBool() && !error.toString().isEmpty() &&
            !p.contains("readbackIntent") && number(p.value("refusedIntent")) == id)
            return {id, Effect::NotStarted};
        return {id};
    }
};
}
