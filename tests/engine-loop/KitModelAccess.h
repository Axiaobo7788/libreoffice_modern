#pragma once

#include <QJsonObject>
#include <optional>

namespace lm {
// The pinned Kit's property_tree serializer emits string booleans.
// This is a veto at open. It cannot grant access to a locked view.
inline std::optional<bool> initialReadOnly(const QJsonObject &reply) {
    if (reply.value("commandName") != QJsonValue(".uno:ReadOnly"))
        return std::nullopt;
    bool veto = false;
    for (const auto *key : {"success", "modelReadOnly"}) {
        const auto value = reply.value(key).toString();
        if (value == "true")
            veto = true;
        else if (value != "false")
            return std::nullopt;
    }
    return veto;
}
} // namespace lm
