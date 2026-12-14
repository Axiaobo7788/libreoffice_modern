#pragma once

#include "KitCountLabels.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QVariantMap>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace lm {
// The staged en-US profile uses the Writer defaults. Do not present
// standardized pages without an authoritative configured page length.
inline QVariantMap kitCountData(const QJsonObject &root, int view) {
    if (view < 0 || root.size() != 4 || root.value("viewId").toInteger(-1) != view)
        return {};
    auto data = kitCountLabels();
    const QLocale locale(QLocale::English, QLocale::UnitedStates);
    auto number = [](const QJsonValue &v) {
        const qint64 value = v.toInteger(-1);
        return value >= 0 && value <= 0xffffffffLL ? value : qint64(-1);
    };
    const auto comments = number(root.value("comments"));
    if (comments < 0)
        return {};
    data.insert("comments", locale.toString(comments));
    for (const QString &scope : {QStringLiteral("selection"), QStringLiteral("document")}) {
        const auto counts = root.value(scope).toObject();
        const auto words = number(counts.value("words"));
        const auto chars = number(counts.value("characters"));
        const auto compact = number(counts.value("charactersNoSpaces"));
        const auto asian = number(counts.value("asianWords"));
        if (counts.size() != 4 || words < 0 || chars < 0 || compact < 0 ||
            compact > chars || asian < 0)
            return {};
        data.insert(scope + "Words", locale.toString(words));
        data.insert(scope + "Characters", locale.toString(chars));
        data.insert(scope + "CharactersNoSpaces", locale.toString(compact));
        data.insert(scope + "Cjk", locale.toString(asian));
        data.insert(scope + "StandardizedPages", QString());
        if (scope == "document")
            data.insert("cjkVisible", asian > 0);
    }
    data.insert("standardizedPagesVisible", false);
    return data;
}

inline QVariantMap kitCountSnapshot(LibreOfficeKitDocument *doc, int view) {
    if (!doc || view < 0 || doc->pClass->getView(doc) != view)
        return {};
    std::unique_ptr<char, decltype(&std::free)> raw(
        doc->pClass->getCommandValues(doc, ".uno:WriterWordCount"), &std::free);
    if (!raw || doc->pClass->getView(doc) != view)
        return {};
    const auto body = QByteArray::fromRawData(raw.get(), int(::strnlen(raw.get(), 4097)));
    if (body.size() > 4096)
        return {};
    return kitCountData(QJsonDocument::fromJson(body).object(), view);
}
} // namespace lm
