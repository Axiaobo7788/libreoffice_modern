#pragma once
#include <QVariantMap>
namespace lm {
inline QVariantMap kitCountLabels() { return {
    {"title", QStringLiteral("Word Count")},
    {"selectionLabel", QStringLiteral("Selection")},
    {"documentLabel", QStringLiteral("Document")},
    {"wordsLabel", QStringLiteral("Words")},
    {"charactersIncludingSpacesLabel", QStringLiteral("Characters including spaces")},
    {"charactersExcludingSpacesLabel", QStringLiteral("Characters excluding spaces")},
    {"cjkLabel", QStringLiteral("Asian characters and Korean words")},
    {"standardizedPagesLabel", QStringLiteral("Standardized pages")},
    {"commentsLabel", QStringLiteral("Comments")},
    {"closeLabel", QStringLiteral("Close")},
}; }
}
