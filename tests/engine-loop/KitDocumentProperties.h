#pragma once

#include "engine/writer/DocumentProperties.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace lm {
// The existing Description editor exposes a comma-space list. Never
// flatten a keyword sequence that cannot round-trip through that field.
inline QVariantMap kitPropertyData(const QJsonObject &root, int view) {
    if (view < 0 || root.size() != 5 || root.value("viewId").toInteger(-1) != view ||
        !root.value("Keywords").isArray())
        return {};
    QStringList keys;
    for (const auto &value : root.value("Keywords").toArray()) {
        const auto text = value.toString();
        if (text.isEmpty() || text.contains(u',') || text.trimmed() != text)
            return {};
        keys.append(text);
    }
    const QVariantMap fields{{"title", root.value("Title").toVariant()},
                             {"subject", root.value("Subject").toVariant()},
                             {"keywords", keys.join(", ")},
                             {"comments", root.value("Description").toVariant()}};
    return validDocumentProperties(fields) ? fields : QVariantMap{};
}

inline QVariantMap kitPropertySnapshot(LibreOfficeKitDocument *doc, int view) {
    if (!doc || view < 0 || doc->pClass->getView(doc) != view)
        return {};
    std::unique_ptr<char, decltype(&std::free)> raw(
        doc->pClass->getCommandValues(doc, ".uno:WriterDocumentProperties"), &std::free);
    if (!raw || doc->pClass->getView(doc) != view)
        return {};
    constexpr int limit = 1024 * 1024;
    const auto n = ::strnlen(raw.get(), limit + 1);
    if (n > limit)
        return {};
    return kitPropertyData(QJsonDocument::fromJson(
        QByteArray::fromRawData(raw.get(), n)).object(), view);
}

inline QByteArray kitPropertyEdits(const QVariantMap &before, const QVariantMap &after) {
    if (!validDocumentPropertiesUpdate(before, after))
        return {};
    QJsonObject edits;
    for (const auto *key : documentPropertyFields) {
        if (before.value(key) == after.value(key))
            continue;
        const auto value = after.value(key).toString();
        if (!value.isValidUtf16())
            return {};
        for (const auto c : value)
            if ((c.unicode() < 32 && c != u'\n' && c != u'\t') ||
                c.unicode() >= 0xfffe)
                return {};
        if (qstrcmp(key, "keywords") == 0) {
            QJsonArray list;
            if (!value.isEmpty()) {
                for (const auto &text : value.split(", ")) {
                    if (text.isEmpty() || text.contains(u',') || text.trimmed() != text)
                        return {};
                    list.append(text);
                }
            }
            edits.insert("Keywords", list);
        } else if (qstrcmp(key, "title") == 0)
            edits.insert("Title", value);
        else if (qstrcmp(key, "subject") == 0)
            edits.insert("Subject", value);
        else if (qstrcmp(key, "comments") == 0)
            edits.insert("Description", value);
        else
            return {};
    }
    // Writer decodes DataJson as a URI before parsing the JSON (including
    // any literal percent escapes). Only send changed description fields.
    const QJsonDocument body(QJsonObject{
        {"Transforms", QJsonObject{{"DocumentProperties", edits}}}});
    const auto encoded = QUrl::toPercentEncoding(
        QString::fromUtf8(body.toJson(QJsonDocument::Compact)));
    return QJsonDocument(QJsonObject{
        {"DataJson", QJsonObject{{"type", "string"}, {"value", QString::fromLatin1(encoded)}}},
        {"SynchronMode", QJsonObject{{"type", "boolean"}, {"value", true}}}
    }).toJson(QJsonDocument::Compact);
}
} // namespace lm
