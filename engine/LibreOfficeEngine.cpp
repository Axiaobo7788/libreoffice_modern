#include "LibreOfficeEngine.h"
#include "writer/SaveCopyFormat.h"
#include "writer/formatting/TableLayoutCellContext.h"
#include "engine/writer/DocumentProperties.h"
#include "writer/formatting/TableLayoutState.h"
#include "writer/formatting/PageColumnsState.h"
#include "writer/proofreading/ThesaurusWorkerState.h"
#include "BookmarkActions.h"
#include "ImageActions.h"
#include "SectionActions.h"
#include "writer/formatting/ParagraphIndentState.h"
#include "writer/formatting/CharacterFormatState.h"
#include "KitCharacterState.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QProcessEnvironment>
#include <QScopedValueRollback>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTimer>
#include <QUuid>
#include <cstring>
#include "TableActions.h"
namespace lm {
bool splitTableResultPayloadValid(const QVariantMap &payload) {
  return payload.value("intent").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("mode").metaType() == QMetaType::fromType<int>() &&
      isValidSplitTableMode(payload.value("mode").toInt()) &&
      payload.value("applied").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
             QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>() &&
      payload.value("error").toString().size() <= 4096;
}
bool tableDistributeRowsResultPayloadValid(const QVariantMap &payload) {
  if (payload.value("intent").metaType() != QMetaType::fromType<quint64>() ||
      payload.value("generation").metaType() !=
          QMetaType::fromType<quint64>() ||
      payload.value("applied").metaType() != QMetaType::fromType<bool>() ||
      payload.value("unchanged").metaType() != QMetaType::fromType<bool>() ||
      payload.value("mutationStarted").metaType() !=
          QMetaType::fromType<bool>() ||
      payload.value("error").metaType() != QMetaType::fromType<QString>())
    return false;
  const quint64 intent = payload.value("intent").toULongLong();
  const quint64 generation = payload.value("generation").toULongLong();
  const bool applied = payload.value("applied").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const QString error = payload.value("error").toString();
  return intent != 0 && generation != 0 && error.size() <= 4096 &&
      !(applied && unchanged) && (unchanged != mutationStarted) &&
      ((applied && error.isEmpty()) || (!applied && !error.isEmpty()));
}
bool tableToTextResultPayloadValid(const QVariantMap &payload) {
  return payload.value("intent").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("delimiter").metaType() ==
             QMetaType::fromType<QString>() &&
      payload.value("converted").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
             QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
}
bool textSelectionIdentityResultPayloadValid(const QVariantMap &payload) {
  const bool types = payload.value("ticket").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("sha256").metaType() == QMetaType::fromType<QByteArray>() &&
      payload.value("utf8Bytes").metaType() == QMetaType::fromType<int>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types)
    return false;
  const auto hash = payload.value("sha256").toByteArray();
  const int bytes = payload.value("utf8Bytes").toInt();
  const bool failed = !payload.value("error").toString().isEmpty();
  return failed
      ? hash.isEmpty() && bytes == 0
      : hash.size() ==
            QCryptographicHash::hashLength(QCryptographicHash::Sha256) &&
            bytes >= 1 && bytes <= 65536;
}
bool textToTableResultPayloadValid(const QVariantMap &payload) {
  const bool types = payload.value("intent").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("converted").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
             QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types)
    return false;
  const bool converted = payload.value("converted").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const bool hasError = !payload.value("error").toString().isEmpty();
  return !(converted && unchanged) &&
      (!converted || (mutationStarted && !hasError)) &&
      (!unchanged || (!mutationStarted && hasError)) &&
      (converted || unchanged || (mutationStarted && hasError));
}
bool sortSelectionIdentityResultPayloadValid(const QVariantMap &payload) {
  if (!textSelectionIdentityResultPayloadValid(payload) ||
      payload.value("mode").metaType() != QMetaType::fromType<QString>())
    return false;
  const auto mode = payload.value("mode").toString();
  return mode == QStringLiteral("text") || mode == QStringLiteral("table");
}
bool sortSelectionResultPayloadValid(const QVariantMap &payload) {
  const bool types = payload.value("intent").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
             QMetaType::fromType<quint64>() &&
      payload.value("mode").metaType() == QMetaType::fromType<QString>() &&
      payload.value("descending").metaType() == QMetaType::fromType<bool>() &&
      payload.value("sorted").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
             QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types)
    return false;
  const auto mode = payload.value("mode").toString();
  const bool sorted = payload.value("sorted").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const bool hasError = !payload.value("error").toString().isEmpty();
  return (mode == QStringLiteral("text") ||
          mode == QStringLiteral("table")) &&
      !(sorted && unchanged) &&
      (!sorted || (mutationStarted && !hasError)) &&
      (!unchanged || (!mutationStarted && hasError)) &&
      (sorted || unchanged || (mutationStarted && hasError));
}
static bool wordCountDataValid(const QVariantMap &data) {
  const QStringList requiredStrings = {
      "title", "selectionLabel", "documentLabel", "wordsLabel",
      "charactersIncludingSpacesLabel", "charactersExcludingSpacesLabel",
      "cjkLabel", "standardizedPagesLabel", "commentsLabel", "closeLabel"};
  for (const auto &key : requiredStrings) {
    if (data.value(key).metaType() != QMetaType::fromType<QString>() ||
        data.value(key).toString().isEmpty() ||
        data.value(key).toString().size() > 512)
      return false;
  }
  const QStringList requiredCounts = {
      "selectionWords", "documentWords", "selectionCharacters",
      "documentCharacters", "selectionCharactersNoSpaces",
      "documentCharactersNoSpaces", "selectionCjk", "documentCjk",
      "comments"};
  for (const auto &key : requiredCounts)
    if (data.value(key).metaType() != QMetaType::fromType<QString>() ||
        data.value(key).toString().isEmpty() ||
        data.value(key).toString().size() > 128)
      return false;
  for (const auto &key : {"selectionStandardizedPages",
                          "documentStandardizedPages"})
    if (data.value(key).metaType() != QMetaType::fromType<QString>() ||
        data.value(key).toString().size() > 128)
      return false;
  return data.size() == 23 && data.value("cjkVisible").metaType() ==
             QMetaType::fromType<bool>() &&
      data.value("standardizedPagesVisible").metaType() ==
          QMetaType::fromType<bool>();
}
bool wordCountResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationObserved").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const bool mutationObserved = payload.value("mutationObserved").toBool();
  const auto error = payload.value("error").toString();
  const auto data = payload.value("data").toMap();
  if (!success)
    return data.isEmpty() && !error.isEmpty();
  if (mutationObserved || !error.isEmpty())
    return false;
  if (!data.contains("live"))
    return wordCountDataValid(data);
  auto snapshot = data;
  const auto live = snapshot.take("live");
  return live.metaType() == QMetaType::fromType<bool>() && live.toBool() &&
      !snapshot.value("standardizedPagesVisible").toBool() &&
      wordCountDataValid(snapshot);
}
bool wordCountLiveResultPayloadValid(const QVariantMap &payload) {
  if (payload.value("ticket").metaType() != QMetaType::fromType<quint64>() ||
      !payload.value("ticket").toULongLong() ||
      payload.value("data").metaType() != QMetaType::fromType<QVariantMap>() ||
      payload.value("error").metaType() != QMetaType::fromType<QString>() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const auto data = payload.value("data").toMap();
  return data.isEmpty() ||
      (payload.value("error").toString().isEmpty() &&
       !data.value("standardizedPagesVisible").toBool() &&
       wordCountDataValid(data));
}
namespace {
bool spellingDialogDataValid(const QVariantMap &data) {
  if (data.size() != 7 ||
      data.value("title").metaType() != QMetaType::fromType<QString>() ||
      data.value("language").metaType() != QMetaType::fromType<QString>() ||
      data.value("suggestions").metaType() !=
          QMetaType::fromType<QVariantList>() ||
      data.value("errorImage").metaType() != QMetaType::fromType<QString>() ||
      data.value("identity").metaType() != QMetaType::fromType<QByteArray>() ||
      data.value("changeLabel").metaType() != QMetaType::fromType<QString>() ||
      data.value("closeLabel").metaType() != QMetaType::fromType<QString>())
    return false;
  if (data.value("title").toString().isEmpty() ||
      data.value("title").toString().size() > 512 ||
      data.value("language").toString().isEmpty() ||
      data.value("language").toString().size() > 256 ||
      data.value("changeLabel").toString().isEmpty() ||
      data.value("changeLabel").toString().size() > 256 ||
      data.value("closeLabel").toString().isEmpty() ||
      data.value("closeLabel").toString().size() > 256 ||
      data.value("identity").toByteArray().size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256))
    return false;
  const auto image = data.value("errorImage").toString();
  if (!image.startsWith(QStringLiteral("data:image/png;base64,")) ||
      image.size() > 4 * 1024 * 1024)
    return false;
  const auto suggestions = data.value("suggestions").toList();
  if (suggestions.isEmpty() || suggestions.size() > 256)
    return false;
  for (const auto &suggestion : suggestions)
    if (suggestion.metaType() != QMetaType::fromType<QString>() ||
        suggestion.toString().isEmpty() || suggestion.toString().size() > 512)
      return false;
  return true;
}
}
bool spellingDialogResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationObserved").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const bool mutationObserved = payload.value("mutationObserved").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  return success ? !mutationObserved && error.isEmpty() &&
                       spellingDialogDataValid(data)
                 : data.isEmpty() && !error.isEmpty();
}
bool spellingSuggestionResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("intent").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("changed").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("intent").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool changed = payload.value("changed").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  if (changed)
    return !unchanged && mutationStarted && error.isEmpty() &&
        spellingDialogDataValid(data);
  if (unchanged)
    return !changed && !mutationStarted && data.isEmpty() && !error.isEmpty();
  return mutationStarted && !error.isEmpty() && data.isEmpty();
}
bool thesaurusDialogResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationObserved").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const bool mutationObserved = payload.value("mutationObserved").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  return success ? !mutationObserved && error.isEmpty() &&
                       thesaurusDialogDataValid(data)
                 : data.isEmpty() && !error.isEmpty();
}
bool thesaurusAlternativeResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("intent").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("changed").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("intent").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool changed = payload.value("changed").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  if (changed)
    return !unchanged && mutationStarted && error.isEmpty() &&
        thesaurusDialogDataValid(data);
  if (unchanged)
    return !changed && !mutationStarted && data.isEmpty() && !error.isEmpty();
  return mutationStarted && !error.isEmpty() && data.isEmpty();
}
bool documentPropertiesResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationObserved").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const bool mutationObserved = payload.value("mutationObserved").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  return success
      ? !mutationObserved && error.isEmpty() &&
            validDocumentProperties(data)
      : data.isEmpty() && !error.isEmpty();
}
bool documentPropertiesUpdateResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("intent").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("updated").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("intent").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool updated = payload.value("updated").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  if (updated)
    return !unchanged && mutationStarted && error.isEmpty() &&
        validDocumentProperties(data);
  if (unchanged)
    return !mutationStarted && !error.isEmpty() &&
        (data.isEmpty() || validDocumentProperties(data));
  return data.isEmpty() && mutationStarted && !error.isEmpty();
}
bool paragraphIndentsResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationObserved").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const bool mutationObserved = payload.value("mutationObserved").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  return success
      ? !mutationObserved && error.isEmpty() && paragraphIndentDataValid(data)
      : data.isEmpty() && !error.isEmpty();
}
bool paragraphIndentsUpdateResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("intent").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("updated").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("intent").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool updated = payload.value("updated").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  if (updated)
    return !unchanged && mutationStarted && error.isEmpty() &&
        paragraphIndentDataValid(data);
  if (unchanged)
    return !mutationStarted && !error.isEmpty() && data.isEmpty();
  return mutationStarted && !error.isEmpty() && data.isEmpty();
}
bool pageColumnsResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationObserved").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const bool mutationObserved = payload.value("mutationObserved").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  return success
      ? !mutationObserved && error.isEmpty() && pageColumnsDataValid(data)
      : data.isEmpty() && !error.isEmpty();
}
bool pageColumnsUpdateResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("intent").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("updated").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() ==
          QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("intent").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool updated = payload.value("updated").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  if (updated)
    return !unchanged && mutationStarted && error.isEmpty() &&
        pageColumnsDataValid(data);
  if (unchanged)
    return !mutationStarted && !error.isEmpty() && data.isEmpty();
  return mutationStarted && !error.isEmpty() && data.isEmpty();
}
bool characterFormatResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationObserved").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const bool mutationObserved = payload.value("mutationObserved").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  return success
      ? !mutationObserved && error.isEmpty() && characterFormatDataValid(data)
      : data.isEmpty() && !error.isEmpty();
}
bool characterSelectionStateResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("success").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool success = payload.value("success").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  return success ? error.isEmpty() &&
                       KitCharacterState::fromPayload(data).has_value()
                 : data.isEmpty() && !error.isEmpty();
}
bool characterFormatUpdateResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("intent").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("data").metaType() == QMetaType::fromType<QVariantMap>() &&
      payload.value("updated").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("mutationStarted").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || !payload.value("intent").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool updated = payload.value("updated").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const bool mutationStarted = payload.value("mutationStarted").toBool();
  const auto data = payload.value("data").toMap();
  const auto error = payload.value("error").toString();
  if (updated)
    return !unchanged && mutationStarted && error.isEmpty() &&
        characterFormatDataValid(data);
  if (unchanged)
    return !mutationStarted && !error.isEmpty() && data.isEmpty();
  return mutationStarted && !error.isEmpty() && data.isEmpty();
}
bool currentFieldUpdateResultPayloadValid(const QVariantMap &payload) {
  const bool types =
      payload.value("ticket").metaType() == QMetaType::fromType<quint64>() &&
      payload.value("generation").metaType() ==
          QMetaType::fromType<quint64>() &&
      payload.value("updated").metaType() == QMetaType::fromType<bool>() &&
      payload.value("unchanged").metaType() == QMetaType::fromType<bool>() &&
      payload.value("error").metaType() == QMetaType::fromType<QString>();
  if (!types || payload.size() != 6 ||
      !payload.value("ticket").toULongLong() ||
      !payload.value("generation").toULongLong() ||
      payload.value("error").toString().size() > 4096)
    return false;
  const bool updated = payload.value("updated").toBool();
  const bool unchanged = payload.value("unchanged").toBool();
  const auto error = payload.value("error").toString();
  return (updated != unchanged && error.isEmpty()) ||
      (!updated && !unchanged && !error.isEmpty());
}
LibreOfficeEngine::LibreOfficeEngine(
    RuntimeConfig c, std::shared_ptr<std::atomic<quint64>> latest)
    : m_config(std::move(c)), m_latest(std::move(latest)) {}
LibreOfficeEngine::~LibreOfficeEngine() { shutdown(); }
void LibreOfficeEngine::start() {
  if (m_process && m_process->state() != QProcess::NotRunning)
    return;
  if (m_process)
    shutdown();
  m_stopping = false;
  m_stopped = false;
  if (!QDir().mkpath(m_config.profile)) {
    emit failed(m_epoch, "Cannot create isolated profile parent");
    return;
  }
  // A crashed peer can leave a Writer lock tied to its installation URL.
  // Never borrow a parent, another session's URL or any old profile data.
  if (!m_profile)
    m_profile = std::make_unique<QTemporaryDir>(m_config.profile + "/helper-XXXXXX");
  if (!m_profile->isValid() || QFileInfo(m_profile->path()).isSymLink() ||
      !QDir(m_profile->path()).isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot |
                                      QDir::Hidden | QDir::System) ||
      !QDir(m_profile->path()).mkdir("installation")) {
    emit failed(m_epoch, "Cannot create unique helper profile");
    return;
  }
  m_server = new QLocalServer(this);
  m_server->setSocketOptions(QLocalServer::UserAccessOption);
  const auto path =
      QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) +
      "/lm-lok-" + QUuid::createUuid().toString(QUuid::Id128);
  if (!m_server->listen(path)) {
    emit failed(m_epoch, m_server->errorString());
    return;
  }
  connect(m_server, &QLocalServer::newConnection, this, [this] {
    if (m_socket)
      return;
    m_socket = m_server->nextPendingConnection();
    m_socket->setParent(this);
    m_socket->setReadBufferSize(EngineChannel::MaximumQueuedBytes);
    connect(m_socket, &QLocalSocket::disconnected, this, [this] {
      if (!m_stopping) {
        m_pending.clear();
        emit failed(m_epoch, "LOK helper transport disconnected");
      }
    });
    m_server->close();
    m_channel = new EngineChannel(m_socket, this);
    connect(m_channel, &EngineChannel::received, this,
            &LibreOfficeEngine::receive);
    connect(m_channel, &EngineChannel::protocolError, this,
            [this](const QString &e) {
              emit failed(m_epoch, "LOK helper protocol: " + e);
              m_process->kill();
            });
    for (const auto &p : m_pending)
      m_channel->send(p.first, p.second);
    m_pending.clear();
  });
  m_process = new QProcess(this);
  auto env = QProcessEnvironment::systemEnvironment();
  // The loader reads this before exec. Never inherit a second LO build or
  // an injected preload into the helper; Qt deployment libraries are separate.
#ifdef Q_OS_LINUX
  env.insert("LD_LIBRARY_PATH",
             m_config.root +
                 "/program:" + QCoreApplication::applicationDirPath() + "/lib");
  env.remove("LD_PRELOAD");
  env.remove("LD_AUDIT");
#endif
  env.remove("UNO_PATH");
  env.remove("URE_BOOTSTRAP");
  env.insert("LM_ENGINE_ENDPOINT", path);
  env.insert("LM_LO_RUNTIME", m_config.root);
  env.insert("LM_LO_PROFILE", m_profile->filePath("installation"));
  env.insert("LM_RUNTIME_REQUIRE_MANIFEST",
             m_config.requireManifest ? "1" : "0");
  env.remove("LM_LO_DICTIONARY_EXTENSION");
  if (!m_config.dictionaryExtension.isEmpty())
    env.insert("LM_LO_DICTIONARY_EXTENSION", m_config.dictionaryExtension);
  m_process->setProcessEnvironment(env);
  connect(m_process, &QProcess::started, this,
          [this] { emit processStarted(m_process->processId()); });
  connect(
      m_process, &QProcess::readyReadStandardError, this, [this] {
        qWarning().noquote()
            << "LOK helper:"
            << QString::fromUtf8(m_process->readAllStandardError()).trimmed();
      });
  connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
    qInfo().noquote()
        << "LOK helper output:"
        << QString::fromUtf8(m_process->readAllStandardOutput()).left(4000);
  });
  connect(m_process, &QProcess::errorOccurred, this,
          [this](QProcess::ProcessError) {
            if (!m_stopping)
              emit failed(m_epoch, "LOK helper: " + m_process->errorString());
          });
  connect(m_process, &QProcess::finished, this,
          [this](int code, QProcess::ExitStatus status) {
            if (!m_stopping || code != 0 || status != QProcess::NormalExit)
              emit failed(
                  m_epoch,
                  QString("LOK helper exited (%1, %2)")
                      .arg(code)
                      .arg(status == QProcess::CrashExit ? "crash" : "normal"));
          });
  auto workerPath = QCoreApplication::applicationDirPath() + "/lm-lok-worker";
#ifdef Q_OS_WIN
  workerPath += ".exe";
#endif
  m_process->start(workerPath, {});
  QTimer::singleShot(10000, m_process, [this] {
    if (m_process && !m_channel && !m_stopping) {
      emit failed(m_epoch, "LOK helper connection timed out");
      m_process->kill();
    }
  });
}
void LibreOfficeEngine::send(Message type, QVariantMap payload) {
  payload.insert("epoch", QVariant::fromValue(m_epoch));
  if (m_channel)
    m_channel->send(type, payload);
  else if (m_pending.size() < 128)
    m_pending.append({type, payload});
  else {
    m_pending.clear();
    emit failed(m_epoch, "LOK helper pending control queue exceeds limit");
    if (m_process)
      m_process->kill();
  }
}
void LibreOfficeEngine::open(const QString &path, quint64 epoch) {
  m_epoch = epoch;
  m_wholeWordSearchEpoch = 0;
  m_diacriticSearchEpoch = 0;
  m_regularExpressionSearchEpoch = 0;
  m_regularExpressionReplaceEpoch = 0;
  m_scopedReplaceEpoch = 0;
  m_scopedFindAllEpoch = 0;
  m_scopedRegularExpressionEpoch = 0;
  if (const auto error = m_config.validate(); !error.isEmpty()) {
    emit failed(epoch, error);
    return;
  }
  start();
  if (!m_process)
    return;
  m_openPending = true;
  QTimer::singleShot(30000, m_process, [this, epoch] {
    if (m_openPending && epoch == m_epoch && !m_stopping) {
      emit failed(epoch, "LOK document open timed out");
      m_process->kill();
    }
  });
  send(Message::Open, {{"path", path}});
}
void LibreOfficeEngine::createWriter(quint64 epoch) {
  m_epoch = epoch;
  m_wholeWordSearchEpoch = 0;
  m_diacriticSearchEpoch = 0;
  m_regularExpressionSearchEpoch = 0;
  m_regularExpressionReplaceEpoch = 0;
  m_scopedReplaceEpoch = 0;
  m_scopedFindAllEpoch = 0;
  m_scopedRegularExpressionEpoch = 0;
  if (const auto error = m_config.validate(); !error.isEmpty()) {
    emit failed(epoch, error);
    return;
  }
  start();
  if (!m_process)
    return;
  m_openPending = true;
  QTimer::singleShot(30000, m_process, [this, epoch] {
    if (m_openPending && epoch == m_epoch && !m_stopping) {
      emit failed(epoch, "LOK Writer creation timed out");
      m_process->kill();
    }
  });
  send(Message::Open, {{"createWriter", true}});
}
void LibreOfficeEngine::close(quint64 epoch) {
  m_epoch = epoch;
  m_wholeWordSearchEpoch = 0;
  m_diacriticSearchEpoch = 0;
  m_regularExpressionSearchEpoch = 0;
  m_regularExpressionReplaceEpoch = 0;
  m_scopedReplaceEpoch = 0;
  m_scopedFindAllEpoch = 0;
  m_scopedRegularExpressionEpoch = 0;
  m_openPending = false;
  if (m_process && m_process->state() != QProcess::NotRunning)
    send(Message::Close);
  else
    emit closed(epoch);
}
void LibreOfficeEngine::shutdown(bool cleanRestart) {
  // A bounded exit wait processes MetaCalls. A destructor or repeated stop
  // may reach this function while that wait is active; only its outer owner
  // may delete the process/channel/profile and report completion.
  if (m_shutdownInProgress)
    return;
  QScopedValueRollback<bool> shuttingDown(m_shutdownInProgress, true);
  // Cold/repeated stop and failed startup still need a completion signal.
  // Otherwise Session's pending restart waits forever for an absent process.
  if (!m_process)
    m_stopped = true;
  m_stopping = true;
  if (m_process && m_process->state() != QProcess::NotRunning) {
    send(Message::Shutdown);
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot(true);
    connect(m_process, &QProcess::finished, &loop, &QEventLoop::quit);
    connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    timeout.start(10000);
    if (m_process->state() != QProcess::NotRunning)
      loop.exec();
    if (m_process->state() != QProcess::NotRunning) {
      qWarning() << "LOK shutdown deadline exceeded";
      m_process->kill();
      m_process->waitForFinished(2000);
    }
  }
  if (!m_stopped)
    qWarning() << "LOK helper did not acknowledge resource shutdown";
  const bool crashed = !m_stopped && m_process &&
      m_process->state() == QProcess::NotRunning &&
      m_process->exitStatus() == QProcess::CrashExit;
  delete m_channel;
  m_channel = nullptr;
  delete m_socket;
  m_socket = nullptr;
  delete m_server;
  m_server = nullptr;
  delete m_process;
  m_process = nullptr;
  m_pending.clear();
  m_imageReplacementSnapshot.reset();
  // Retire the dead child's installation inside this session's private
  // directory. Only its empty namespace can survive an abnormal exit.
  bool retired = false;
  if (cleanRestart && crashed && m_profile && m_profile->isValid() &&
      !QFileInfo(m_profile->path()).isSymLink()) {
    const QFileInfo previous(m_profile->filePath("installation"));
    if (previous.isDir() && !previous.isSymLink()) {
      QTemporaryDir disposal(m_profile->filePath("retired-XXXXXX"));
      retired = disposal.isValid() &&
          QDir().rename(previous.filePath(), disposal.filePath("old"));
    }
  }
  if (!retired)
    m_profile.reset();
  emit shutdownComplete(m_stopped);
}
void LibreOfficeEngine::paint(const QList<TileRequest> &requests, quint64 epoch,
                              quint64 ticket, quint64 revision) {
  if (epoch != m_epoch || ticket != m_latest->load())
    return emit tiles(epoch, ticket, revision, {}, 0);
  QVariantList values;
  for (const auto &r : requests)
    values.append(
        QVariantMap{{"key", r.key}, {"twips", r.twips}, {"pixels", r.pixels}});
  send(Message::Paint, {{"requests", values},
                        {"ticket", QVariant::fromValue(ticket)},
                        {"revision", QVariant::fromValue(revision)}});
}
void LibreOfficeEngine::cancelPaint(quint64 ticket) {
  if (m_channel)
    send(Message::CancelPaint, {{"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::command(const QString &uno, const QByteArray &args,
                                quint64 intent) {
  send(Message::Command,
       {{"uno", uno}, {"args", args}, {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::tableStructure(const QString &uno, const QString &expectedText,
                                      int cursor, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent, "Table structure rejected before mutation: stale document");
    emit tableStructureRejected(epoch, intent, "The document changed before the table action");
    return;
  }
  send(Message::TableStructure, {{"uno", uno}, {"text", expectedText},
                                {"cursor", cursor}, {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::splitTableCell(
    int amount, bool horizontal, bool proportional,
    const QString &expectedText, int cursor, int row, int column, int rows,
    int columns, quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Split Cells rejected before mutation: stale document");
    emit splitTableCellResult(
        epoch, intent, contextGeneration, amount, horizontal, proportional,
        false, "The document changed before Split Cells");
    return;
  }
  send(Message::SplitTableCell,
       {{"amount", amount}, {"horizontal", horizontal},
        {"proportional", proportional}, {"text", expectedText},
        {"cursor", cursor}, {"row", row}, {"column", column},
        {"rows", rows}, {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::setTableBorder(
    const QString &preset, const QString &expectedText, int cursor, int row,
    int column, int rows, int columns, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Table Borders rejected before mutation: stale document");
    emit tableBorderResult(epoch, intent, contextGeneration, preset, false,
                           "The document changed before Table Borders");
    return;
  }
  send(Message::SetTableBorder,
       {{"preset", preset}, {"text", expectedText}, {"cursor", cursor},
        {"row", row}, {"column", column}, {"rows", rows},
        {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::setTableCellBackground(
    const QString &color, const QString &expectedText, int cursor, int row,
    int column, int rows, int columns, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Cell background rejected before mutation: stale document");
    emit tableCellBackgroundResult(
        epoch, intent, contextGeneration, color, false,
        "The document changed before Cell Background");
    return;
  }
  send(Message::SetTableCellBackground,
       {{"color", color}, {"text", expectedText}, {"cursor", cursor},
        {"row", row}, {"column", column}, {"rows", rows},
        {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::setTableCellVerticalAlignment(
    const QString &alignment, const QString &expectedText, int cursor,
    int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Cell vertical alignment rejected before mutation: stale document");
    emit tableCellVerticalAlignmentResult(
        epoch, intent, contextGeneration, alignment, false,
        "The document changed before cell vertical alignment");
    return;
  }
  send(Message::SetTableCellVerticalAlignment,
       {{"alignment", alignment}, {"text", expectedText},
        {"cursor", cursor}, {"row", row}, {"column", column},
        {"rows", rows}, {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::convertTableToText(
    const QString &delimiter, const QString &expectedText, int cursor,
    int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Table to Text rejected before mutation: stale document");
    emit tableToTextResult(
        epoch, intent, contextGeneration, delimiter, false, false,
        "The document changed before Table to Text");
    return;
  }
  send(Message::ConvertTableToText,
       {{"delimiter", delimiter}, {"text", expectedText},
        {"cursor", cursor}, {"row", row}, {"column", column},
        {"rows", rows}, {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::splitTable(
    int mode, const QString &expectedText, int cursor, int row, int column,
    int rows, int columns, quint64 contextGeneration, quint64 epoch,
    quint64 intent) {
  if (epoch != m_epoch || !isValidSplitTableMode(mode)) {
    emit editUnchanged(
        epoch, intent,
        "Split Table rejected before mutation: stale or invalid request");
    emit splitTableResult(
        epoch, intent, contextGeneration, mode, false, false,
        epoch != m_epoch
            ? QStringLiteral("The document changed before Split Table")
            : QStringLiteral("Split Table requires a valid split mode"));
    return;
  }
  send(Message::SplitTable,
       {{"mode", mode}, {"text", expectedText}, {"cursor", cursor},
        {"row", row}, {"column", column}, {"rows", rows},
        {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::distributeTableRows(
    const QString &expectedText, int cursor, int row, int column, int rows,
    int columns, quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !intent || !contextGeneration ||
      expectedText.size() > 65536 || cursor < 0 ||
      cursor > expectedText.size() || rows < 2 || rows > 65535 ||
      columns < 1 || columns > 65535 || row < 0 || row >= rows ||
      column < 0 || column >= columns) {
    emit editUnchanged(
        epoch, intent,
        "Distribute Rows Evenly rejected before mutation: stale or invalid request");
    emit tableDistributeRowsResult(
        epoch, intent, contextGeneration, false, true, false,
        epoch != m_epoch
            ? QStringLiteral("The document changed before Distribute Rows Evenly")
            : QStringLiteral(
                  "Distribute Rows Evenly requires a writable single-level table with at least two selected rows"));
    return;
  }
  send(Message::DistributeTableRows,
       {{"text", expectedText}, {"cursor", cursor}, {"row", row},
        {"column", column}, {"rows", rows}, {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::captureTextSelectionIdentity(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket || !contextGeneration ||
      expectedText.size() > 65536 || cursor < 0 || anchor < -1 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      (anchor >= 0 && cursor == anchor)) {
    emit textSelectionIdentityResult(
        epoch, ticket, contextGeneration, {}, 0,
        "Text-to-Table selection capture rejected: stale or invalid text context");
    return;
  }
  send(Message::CaptureTextSelectionIdentity,
       {{"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::convertTextToTable(
    const QByteArray &selectionSha256, int selectionUtf8Bytes,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !intent || !contextGeneration ||
      selectionSha256.size() != QCryptographicHash::hashLength(
                                      QCryptographicHash::Sha256) ||
      selectionUtf8Bytes < 1 || selectionUtf8Bytes > 65536 ||
      expectedText.size() > 65536 || cursor < 0 || anchor < -1 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      (anchor >= 0 && cursor == anchor)) {
    emit editUnchanged(
        epoch, intent,
        "Text to Table rejected before mutation: stale or invalid selection identity");
    emit textToTableResult(
        epoch, intent, contextGeneration, false, true, false,
        "Text to Table requires a current bounded native text selection");
    return;
  }
  send(Message::ConvertTextToTable,
       {{"sha256", selectionSha256}, {"utf8Bytes", selectionUtf8Bytes},
        {"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::captureSortSelectionIdentity(
    const QString &mode, const QString &expectedText, int cursor, int anchor,
    int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 tableContextGeneration,
    quint64 epoch, quint64 ticket) {
  const bool table = mode == QStringLiteral("table");
  if (epoch != m_epoch || !ticket || !contextGeneration ||
      (mode != QStringLiteral("text") && !table) ||
      expectedText.size() > 65536 || cursor < 0 || anchor < -1 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      (anchor >= 0 && cursor == anchor) ||
      (table && (!tableContextGeneration || row < 0 || column < 0 ||
                 rows < 1 || columns < 1 || row >= rows ||
                 column >= columns))) {
    emit sortSelectionIdentityResult(
        epoch, ticket, contextGeneration, mode, {}, 0,
        "Sort selection capture rejected: stale or invalid native context");
    return;
  }
  send(Message::CaptureSortSelectionIdentity,
       {{"mode", mode}, {"text", expectedText}, {"cursor", cursor},
        {"anchor", anchor}, {"row", row}, {"column", column},
        {"rows", rows}, {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"tableGeneration", QVariant::fromValue(tableContextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::sortSelection(
    const QString &mode, bool descending,
    const QByteArray &selectionSha256, int selectionUtf8Bytes,
    const QString &expectedText, int cursor, int anchor,
    int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 tableContextGeneration,
    quint64 epoch, quint64 intent) {
  const bool table = mode == QStringLiteral("table");
  if (epoch != m_epoch || !intent || !contextGeneration ||
      (mode != QStringLiteral("text") && !table) ||
      selectionSha256.size() != QCryptographicHash::hashLength(
                                      QCryptographicHash::Sha256) ||
      selectionUtf8Bytes < 1 || selectionUtf8Bytes > 65536 ||
      expectedText.size() > 65536 || cursor < 0 || anchor < -1 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      (anchor >= 0 && cursor == anchor) ||
      (table && (!tableContextGeneration || row < 0 || column < 0 ||
                 rows < 1 || columns < 1 || row >= rows ||
                 column >= columns))) {
    emit editUnchanged(
        epoch, intent,
        "Sort rejected before mutation: stale or invalid selection identity");
    emit sortSelectionResult(
        epoch, intent, contextGeneration, mode, descending, false, true,
        false, "Sort requires a current bounded native selection");
    return;
  }
  send(Message::SortSelection,
       {{"mode", mode}, {"descending", descending},
        {"sha256", selectionSha256}, {"utf8Bytes", selectionUtf8Bytes},
        {"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"row", row}, {"column", column}, {"rows", rows},
        {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"tableGeneration", QVariant::fromValue(tableContextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::requestWordCount(quint64 contextGeneration,
                                         quint64 epoch, quint64 ticket, bool live) {
  if (epoch != m_epoch || !ticket) {
    emit wordCountResult(
        epoch, ticket, contextGeneration, {}, false, false,
        "Word Count rejected: stale or invalid document context");
    return;
  }
  QVariantMap payload{{"generation", QVariant::fromValue(contextGeneration)},
                      {"ticket", QVariant::fromValue(ticket)}};
  if (live)
    payload.insert("live", true);
  send(Message::RequestWordCount, payload);
}
void LibreOfficeEngine::closeLiveWordCount(quint64 epoch, quint64 ticket) {
  if (epoch == m_epoch && ticket)
    send(Message::CloseLiveWordCount,
         {{"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::requestSpellingDialog(quint64 contextGeneration,
                                              quint64 epoch,
                                              quint64 ticket) {
  if (epoch != m_epoch || !contextGeneration || !ticket) {
    emit spellingDialogResult(
        epoch, ticket, contextGeneration, {}, false, false,
        "Spelling rejected: stale or invalid document context");
    return;
  }
  send(Message::RequestSpellingDialog,
       {{"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::applySpellingSuggestion(
    const QByteArray &identity, const QString &suggestion, int suggestionIndex,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !contextGeneration || !intent ||
      identity.size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      suggestion.isEmpty() || suggestion.size() > 512 ||
      suggestionIndex < 0 || suggestionIndex >= 256) {
    emit editUnchanged(epoch, intent,
                       "Spelling rejected before mutation");
    emit spellingSuggestionResult(
        epoch, intent, contextGeneration, {}, false, true, false,
        "Spelling requires the current prepared suggestion");
    return;
  }
  send(Message::ApplySpellingSuggestion,
       {{"identity", identity}, {"suggestion", suggestion},
        {"suggestionIndex", suggestionIndex},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::requestThesaurusDialog(quint64 contextGeneration,
                                               quint64 epoch,
                                               quint64 ticket) {
  if (epoch != m_epoch || !contextGeneration || !ticket) {
    emit thesaurusDialogResult(
        epoch, ticket, contextGeneration, {}, false, false,
        "Thesaurus rejected: stale or invalid document context");
    return;
  }
  send(Message::RequestThesaurusDialog,
       {{"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::applyThesaurusAlternative(
    const QByteArray &identity, const QString &alternative, int nativeRow,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !contextGeneration || !intent ||
      identity.size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      alternative.isEmpty() || alternative.size() > 512 || nativeRow < 0 ||
      nativeRow >= 512) {
    emit editUnchanged(epoch, intent,
                       "Thesaurus rejected before mutation");
    emit thesaurusAlternativeResult(
        epoch, intent, contextGeneration, {}, false, true, false,
        "Thesaurus requires the current prepared alternative");
    return;
  }
  send(Message::ApplyThesaurusAlternative,
       {{"identity", identity}, {"alternative", alternative},
        {"nativeRow", nativeRow},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::requestDocumentProperties(
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !contextGeneration || !ticket) {
    emit documentPropertiesResult(
        epoch, ticket, contextGeneration, {}, false, false,
        "Document Properties rejected: stale or invalid document context");
    return;
  }
  send(Message::RequestDocumentProperties,
       {{"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::updateDocumentProperties(
    const QVariantMap &expected, const QVariantMap &values,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !contextGeneration || !intent ||
      !validDocumentPropertiesUpdate(expected, values)) {
    emit editUnchanged(epoch, intent,
                       "Document Properties rejected before mutation");
    emit documentPropertiesUpdateResult(
        epoch, intent, contextGeneration, {}, false, true, false,
        "Document Properties rejected: stale, invalid, or unchanged values");
    return;
  }
  send(Message::UpdateDocumentProperties,
       {{"expected", expected}, {"values", values},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::requestParagraphIndents(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket || !contextGeneration ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size()) {
    emit paragraphIndentsResult(
        epoch, ticket, contextGeneration, {}, false, false,
        "Paragraph indents rejected: stale or invalid document context");
    return;
  }
  send(Message::RequestParagraphIndents,
       {{"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::updateParagraphIndents(
    const QVariantMap &expected, const QVariantMap &target,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !intent || !contextGeneration ||
      !paragraphIndentDataValid(expected) ||
      !paragraphIndentDataValid(target) ||
      paragraphIndentDialogActions(expected, target).isEmpty() ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size()) {
    emit editUnchanged(epoch, intent,
                       "Paragraph indents rejected before mutation");
    emit paragraphIndentsUpdateResult(
        epoch, intent, contextGeneration, {}, false, true, false,
        "Paragraph indents rejected: stale, invalid, or unchanged values");
    return;
  }
  send(Message::UpdateParagraphIndents,
       {{"expected", expected}, {"target", target},
        {"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::requestTableLayout(
    const TableLayoutCellContext &cell, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket) {
    emit tableLayoutResult(epoch, ticket, cell.generation, {}, false, false,
                           tr("The current table cell has changed"));
    return;
  }
  send(Message::RequestTableLayout, {{"cell", cell.payload()},
                                     {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::updateTableLayout(
    const TableLayoutCellContext &cell, const TableLayoutSnapshot &expected,
    TableHorizontalAlignment alignment, int widthHundredths,
    int column, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !intent || (column != -1 && cell.columns != 2) ||
      tableLayoutActions(expected, alignment, widthHundredths, column).isEmpty()) {
    emit tableLayoutUpdateResult(
        epoch, intent, cell.generation, {}, false, true, false,
        tr("Table layout needs current writable table values"));
    return;
  }
  send(Message::UpdateTableLayout,
       {{"cell", cell.payload()}, {"expected", expected.payload()},
        {"alignment", static_cast<int>(alignment)},
        {"widthHundredths", widthHundredths}, {"column", column},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::requestPageColumns(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket || !contextGeneration ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size()) {
    emit pageColumnsResult(
        epoch, ticket, contextGeneration, {}, false, false,
        "Page columns rejected: stale or invalid document context");
    return;
  }
  send(Message::RequestPageColumns,
       {{"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::updatePageColumns(
    const QVariantMap &expected, int count, const QString &expectedText,
    int cursor, int anchor, quint64 contextGeneration, quint64 epoch,
    quint64 intent) {
  if (epoch != m_epoch || !intent || !contextGeneration ||
      !pageColumnsDataValid(expected) || count < 1 || count > 3 ||
      count == expected.value("count").toInt() || expectedText.size() > 65536 ||
      cursor < 0 || anchor < 0 || cursor > expectedText.size() ||
      anchor > expectedText.size()) {
    emit editUnchanged(epoch, intent,
                       "Page columns rejected before mutation");
    emit pageColumnsUpdateResult(
        epoch, intent, contextGeneration, {}, false, true, false,
        "Page columns rejected: stale, invalid, or unchanged values");
    return;
  }
  send(Message::UpdatePageColumns,
       {{"expected", expected}, {"count", count}, {"text", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::selectTable(const QString &uno, const QString &expectedText, int cursor,
                                    int row, int column, int rows, int columns,
                                    quint64 contextGeneration, quint64 epoch,
                                    quint64 ticket) {
  if (epoch != m_epoch) {
    emit tableSelectionResult(epoch, ticket, false,
                              "The document changed before table selection");
    return;
  }
  send(Message::SelectTable,
       {{"uno", uno}, {"text", expectedText}, {"cursor", cursor}, {"row", row},
        {"column", column}, {"rows", rows}, {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::goToPage(int page, const QString &text, int cursor, QRectF caret,
                                 quint64 epoch, quint64 ticket, int anchor) {
  if (epoch != m_epoch) {
    emit pageNavigationResult(epoch, ticket, page, 0, {}, {}, "The document changed before navigation"); return;
  }
  send(Message::GoToPage, {{"page", page}, {"text", text}, {"cursor", cursor}, {"caret", caret}, {"anchor", anchor},
                          {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::findLiteral(const QString &text, bool backward,
                                     bool matchCase, quint64 epoch,
                                     quint64 ticket, bool wholeWords,
                                     bool matchDiacritics, bool regularExpression) {
  if (epoch != m_epoch) {
    emit literalSearchResult(epoch, ticket, false, {}, {}, "The document changed before Find"); return;
  }
  if (regularExpression && (!m_regularExpressionSearchEpoch || m_regularExpressionSearchEpoch != epoch)) {
    emit literalSearchResult(epoch, ticket, false, {}, {},
                             tr("The active helper does not support regular expressions"));
    return;
  }
  if (matchDiacritics && (!m_diacriticSearchEpoch || m_diacriticSearchEpoch != epoch)) {
    const auto error = tr("The active helper does not support matching diacritics");
    emit literalSearchResult(epoch, ticket, false, {}, {}, error);
    return;
  }
  if (wholeWords && (!m_wholeWordSearchEpoch || m_wholeWordSearchEpoch != epoch)) {
    emit literalSearchResult(epoch, ticket, false, {}, {},
                             tr("The active helper does not support whole-word search"));
    return;
  }
  send(Message::LiteralSearch, {{"text", text}, {"backward", backward}, {"matchCase", matchCase}, {"wholeWords", wholeWords}, {"matchDiacritics", matchDiacritics},
                               {"regularExpression", regularExpression},
                               {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::findAllLiteral(
    const QString &text, bool matchCase, quint64 epoch, quint64 ticket,
    bool wholeWords, std::optional<LiteralSearchRange> range, bool matchDiacritics,
    bool regularExpression) {
  if (epoch != m_epoch) {
    emit literalFindAllResult(epoch, ticket, 0, {},
                              "The document changed before Find All");
    return;
  }
  if (matchDiacritics && (!m_diacriticSearchEpoch || m_diacriticSearchEpoch != epoch)) {
    const auto error = tr("The active helper does not support matching diacritics");
    emit literalFindAllResult(epoch, ticket, 0, {}, error);
    return;
  }
  if (regularExpression && (!m_regularExpressionSearchEpoch || m_regularExpressionSearchEpoch != epoch)) {
    emit literalFindAllResult(epoch, ticket, 0, {},
                              tr("The active helper does not support regular expressions"));
    return;
  }
  if (wholeWords && (!m_wholeWordSearchEpoch || m_wholeWordSearchEpoch != epoch)) {
    emit literalFindAllResult(epoch, ticket, 0, {},
                              tr("The active helper does not support whole-word search"));
    return;
  }
  if (range && (!m_scopedFindAllEpoch || m_scopedFindAllEpoch != epoch)) {
    emit literalFindAllResult(epoch, ticket, 0, {},
                              tr("The active helper does not support finding all matches in a selection"));
    return;
  }
  if (regularExpression && range &&
      (!m_scopedRegularExpressionEpoch || m_scopedRegularExpressionEpoch != epoch)) {
    emit literalFindAllResult(
        epoch, ticket, 0, {},
        tr("The active helper does not support regular expressions in a selection"));
    return;
  }
  QVariantMap payload{{"text", text}, {"matchCase", matchCase},
                      {"wholeWords", wholeWords}, {"matchDiacritics", matchDiacritics},
                      {"regularExpression", regularExpression}, {"ticket", QVariant::fromValue(ticket)}};
  if (range) {
    payload["selectionScope"] = QVariantMap{
        {"paragraph", range->paragraph}, {"cursor", range->cursor},
        {"anchor", range->anchor}, {"caret", range->caret}};
  }
  send(Message::LiteralFindAll, payload);
}
void LibreOfficeEngine::replaceCurrentLiteral(
    const QString &text, const QString &replacement, bool backward,
    bool matchCase, const QString &expectedText, int cursor, int anchor,
    const QString &expectedSelection, quint64 epoch, quint64 intent,
    quint64 matchTicket, bool wholeWords, bool matchDiacritics,
    bool regularExpression) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Literal replacement rejected before mutation: stale document");
    emit literalReplaceResult(epoch, intent, matchTicket, false, false, {}, {},
                              "The document changed before literal replacement");
    return;
  }
  if (regularExpression && (!m_regularExpressionReplaceEpoch || m_regularExpressionReplaceEpoch != epoch)) {
    const QString error = tr("The active helper does not support regular expression replacement");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, matchTicket, false, false, {}, {}, error);
    return;
  }
  if (regularExpression && wholeWords) {
    const QString error = tr("Regular expression replacement cannot be combined with whole-word search");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, matchTicket, false, false, {}, {}, error);
    return;
  }
  if (matchDiacritics && (!m_diacriticSearchEpoch || m_diacriticSearchEpoch != epoch)) {
    const auto error = tr("The active helper does not support matching diacritics");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, matchTicket, false, false, {}, {}, error);
    return;
  }
  if (wholeWords && (!m_wholeWordSearchEpoch || m_wholeWordSearchEpoch != epoch)) {
    const QString error = tr("The active helper does not support whole-word replacement");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, matchTicket, false, false, {}, {}, error);
    return;
  }
  send(Message::LiteralReplace,
       {{"text", text}, {"replacement", replacement},
        {"backward", backward}, {"matchCase", matchCase}, {"wholeWords", wholeWords},
        {"matchDiacritics", matchDiacritics}, {"regularExpression", regularExpression},
        {"expectedText", expectedText}, {"cursor", cursor},
        {"anchor", anchor}, {"expectedSelection", expectedSelection},
        {"intent", QVariant::fromValue(intent)},
        {"matchTicket", QVariant::fromValue(matchTicket)}});
}
void LibreOfficeEngine::replaceAllLiteral(
    const QString &text, const QString &replacement, bool matchCase,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent, bool wholeWords,
    bool selectionOnly, QRectF scopeCaret, bool matchDiacritics,
    bool regularExpression) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Literal Replace All rejected before mutation: stale document");
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {},
                              "The document changed before Replace All");
    return;
  }
  if (regularExpression && (!m_regularExpressionReplaceEpoch || m_regularExpressionReplaceEpoch != epoch)) {
    const QString error = tr("The active helper does not support regular expression replacement");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {}, error);
    return;
  }
  if (regularExpression && wholeWords) {
    const QString error = tr("Regular expression replacement cannot be combined with whole-word search");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {}, error);
    return;
  }
  if (matchDiacritics && (!m_diacriticSearchEpoch || m_diacriticSearchEpoch != epoch)) {
    const auto error = tr("The active helper does not support matching diacritics");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {}, error);
    return;
  }
  if (wholeWords && (!m_wholeWordSearchEpoch || m_wholeWordSearchEpoch != epoch)) {
    const QString error = tr("The active helper does not support whole-word replacement");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {}, error);
    return;
  }
  // A legacy helper would ignore the scope field and replace across the file.
  if (selectionOnly && (!m_scopedReplaceEpoch || m_scopedReplaceEpoch != epoch)) {
    const QString error = tr("The active helper does not support replacement in a selection");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {}, error);
    return;
  }
  if (regularExpression && selectionOnly &&
      (!m_scopedRegularExpressionEpoch || m_scopedRegularExpressionEpoch != epoch)) {
    const QString error =
        tr("The active helper does not support regular expressions in a selection");
    emit editUnchanged(epoch, intent, error);
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {}, error);
    return;
  }
  send(Message::LiteralReplace,
       {{"all", true}, {"text", text}, {"replacement", replacement},
        {"matchCase", matchCase}, {"wholeWords", wholeWords},
        {"matchDiacritics", matchDiacritics}, {"regularExpression", regularExpression},
        {"selectionOnly", selectionOnly}, {"scopeCaret", scopeCaret},
        {"expectedText", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertPageBreak(const QString &text, int cursor, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) { emit editUnchanged(epoch, intent, "Page break rejected before mutation: stale document"); return; }
  send(Message::Command, {{"uno", ".uno:InsertPagebreak"}, {"args", QByteArray()},
       {"validatedPageBreak", true}, {"text", text}, {"cursor", cursor}, {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertAutomaticContent(const QString &uno,
                                               const QString &text, int cursor,
                                               quint64 epoch, quint64 intent) {
  if (uno != ".uno:InsertLinebreak" &&
      uno != ".uno:InsertColumnBreak" &&
      uno != ".uno:InsertNonBreakingSpace" &&
      uno != ".uno:InsertHardHyphen" &&
      uno != ".uno:InsertSoftHyphen" &&
      uno != ".uno:InsertPageNumberField" &&
      uno != ".uno:InsertPageCountField" && uno != ".uno:InsertDateField" &&
      uno != ".uno:InsertTitleField" &&
      uno != ".uno:InsertFootnote" &&
      uno != ".uno:InsertEndnote") {
    emit editUnchanged(epoch, intent,
                       "Automatic content insertion rejected before mutation: unsupported command");
    return;
  }
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Automatic content insertion rejected before mutation: stale document");
    return;
  }
  send(Message::Command, {{"uno", uno}, {"args", QByteArray()},
       {"validatedAutomaticContent", true}, {"text", text}, {"cursor", cursor},
       {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::requestCharacterFormat(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket || !contextGeneration ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size()) {
    emit characterFormatResult(
        epoch, ticket, contextGeneration, {}, false, false,
        "Character format rejected: stale or invalid document context");
    return;
  }
  send(Message::RequestCharacterFormat,
       {{"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::requestCharacterSelectionState(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket || !contextGeneration ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size()) {
    emit characterSelectionStateResult(
        epoch, ticket, contextGeneration, {}, false,
        "Character selection state rejected: stale or invalid context");
    return;
  }
  send(Message::RequestCharacterSelectionState,
       {{"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::updateCharacterFormat(
    const QVariantMap &expected, const QVariantMap &target,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch || !intent || !contextGeneration ||
      !characterFormatDataValid(expected) ||
      !characterFormatDataValid(target) ||
      !characterFormatCataloguesEqual(expected, target) ||
      characterFormatValuesEqual(expected, target) ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size()) {
    emit editUnchanged(epoch, intent,
                       "Character format rejected before mutation");
    emit characterFormatUpdateResult(
        epoch, intent, contextGeneration, {}, false, true, false,
        "Character format rejected: stale, invalid, or unchanged values");
    return;
  }
  send(Message::UpdateCharacterFormat,
       {{"expected", expected}, {"target", target},
        {"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::updateCurrentField(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket || !contextGeneration ||
      expectedText.size() > 65536 || cursor < 0 || anchor != cursor ||
      cursor > expectedText.size()) {
    emit currentFieldUpdateResult(
        epoch, ticket, contextGeneration, false, false,
        "Update Selected Field rejected: stale or invalid document context");
    return;
  }
  send(Message::UpdateCurrentField,
       {{"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::insertPlainTextContentControl(
    const QString &text, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Plain Text Content Control rejected before mutation: stale document");
    return;
  }
  send(Message::Command,
       {{"uno", ".uno:InsertPlainTextContentControl"},
        {"args", QByteArray()},
        {"validatedPlainTextContentControl", true},
        {"text", text},
        {"cursor", cursor},
        {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertBookmark(const QString &name, const QString &text,
                                       int cursor, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Bookmark insertion rejected before mutation: stale document");
    emit bookmarkInsertionResult(epoch, intent, name, false,
                                 "The document changed before bookmark insertion");
    return;
  }
  send(Message::InsertBookmark,
       {{"name", name}, {"text", text}, {"cursor", cursor},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::goToBookmark(const QString &name,
                                     quint64 catalogueGeneration,
                                     quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch) {
    emit bookmarkNavigationResult(
        epoch, ticket, name, catalogueGeneration, {}, 0, {},
        "The document changed before bookmark navigation");
    return;
  }
  send(Message::GoToBookmark,
       {{"name", name},
        {"generation", QVariant::fromValue(catalogueGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::deleteBookmark(const QString &name,
                                       quint64 catalogueGeneration,
                                       quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Bookmark deletion rejected before mutation: stale document");
    emit bookmarkDeletionResult(
        epoch, intent, name, catalogueGeneration, false, false,
        "The document changed before bookmark deletion");
    return;
  }
  send(Message::DeleteBookmark,
       {{"name", name},
        {"generation", QVariant::fromValue(catalogueGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertSection(const QString &name, const QString &text,
                                      int cursor, quint64 epoch,
                                      quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Section insertion rejected before mutation: stale document");
    emit sectionInsertionResult(epoch, intent, name, {}, false,
                                "The document changed before section insertion");
    return;
  }
  send(Message::InsertSection,
       {{"name", name}, {"text", text}, {"cursor", cursor},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::renameOnlySection(const QString &name, quint64 epoch,
                                          quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Section rename rejected before mutation: stale document");
    emit sectionRenameResult(epoch, intent, {}, name, false,
                             "The document changed before the section was renamed");
    return;
  }
  send(Message::RenameOnlySection,
       {{"name", name}, {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::removeOnlySection(quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Section removal rejected before mutation: stale document");
    emit sectionRemovalResult(
        epoch, intent, {}, false, false,
        "The document changed before the section was removed");
    return;
  }
  send(Message::RemoveOnlySection,
       {{"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertHyperlink(const QString &text, const QString &url,
                                        const QString &expectedText, int cursor,
                                        int anchor, quint64 contextGeneration,
                                        quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Hyperlink insertion rejected before mutation: stale document");
    emit hyperlinkInsertionResult(epoch, intent, contextGeneration, text, url,
                                  false,
                                  "The document changed before hyperlink insertion");
    return;
  }
  send(Message::InsertHyperlink,
       {{"displayText", text}, {"url", url}, {"text", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::changeTextCase(
    const QString &uno, const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Text-case conversion rejected before mutation: stale document");
    emit textCaseResult(epoch, intent, contextGeneration, uno, false,
                        "The document changed before text-case conversion");
    return;
  }
  send(Message::ChangeTextCase,
       {{"uno", uno}, {"text", expectedText}, {"cursor", cursor},
        {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::updateTableOfContents(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Table-of-contents update rejected before mutation: stale document");
    emit tableOfContentsUpdateResult(
        epoch, intent, contextGeneration, false,
        "The document changed before the table of contents was updated");
    return;
  }
  send(Message::UpdateTableOfContents,
       {{"text", expectedText},
        {"cursor", cursor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::updateFields(quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Field update rejected before mutation: stale document");
    emit fieldsUpdateResult(
        epoch, intent, false,
        "The document changed before its fields were updated");
    return;
  }
  send(Message::Command,
       {{"uno", QStringLiteral(".uno:UpdateFields")},
        {"args", QByteArray()},
        {"validatedFieldsUpdate", true},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::removeTableOfContents(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Table-of-contents removal rejected before mutation: stale document");
    emit tableOfContentsRemovalResult(
        epoch, intent, contextGeneration, false,
        "The document changed before the table of contents was removed");
    return;
  }
  send(Message::RemoveTableOfContents,
       {{"text", expectedText},
        {"cursor", cursor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::editTableOfContents(
    const QString &title, const QString &expectedText, int cursor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Table-of-contents edit rejected before mutation: stale document");
    emit tableOfContentsEditResult(
        epoch, intent, contextGeneration, title, false,
        "The document changed before the table of contents was edited");
    return;
  }
  send(Message::EditTableOfContents,
       {{"title", title},
        {"text", expectedText},
        {"cursor", cursor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::applyListAction(
    const QString &uno, const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "List action rejected before mutation: stale document");
    emit listActionResult(epoch, intent, contextGeneration, uno, false,
                          "The document changed before the list action");
    return;
  }
  send(Message::ApplyListAction,
       {{"uno", uno}, {"text", expectedText}, {"cursor", cursor},
        {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::applyListStructure(
    const QString &uno, const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "List structure action rejected before mutation: stale document");
    emit listStructureResult(
        epoch, intent, contextGeneration, uno, false, false,
        "The document changed before the list structure action");
    return;
  }
  send(Message::ApplyListStructure,
       {{"uno", uno}, {"text", expectedText}, {"cursor", cursor},
        {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::updateParagraphStyle(
    const QString &styleName, const QString &expectedText, int cursor,
    int anchor, quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Paragraph-style update rejected before mutation: stale document");
    emit paragraphStyleUpdateResult(
        epoch, intent, contextGeneration, styleName, false,
        "The document changed before the paragraph style was updated");
    return;
  }
  send(Message::UpdateParagraphStyle,
       {{"styleName", styleName}, {"text", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::createParagraphStyle(
    const QString &styleName, const QString &expectedText, int cursor,
    int anchor, quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Paragraph-style creation rejected before mutation: stale document");
    emit paragraphStyleCreationResult(
        epoch, intent, contextGeneration, styleName, false, {},
        "The document changed before the paragraph style was created");
    return;
  }
  send(Message::CreateParagraphStyle,
       {{"styleName", styleName}, {"text", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::deleteParagraphStyle(
    const QString &styleName, quint64 catalogueGeneration, quint64 epoch,
    quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Paragraph-style deletion rejected before mutation: stale document");
    emit paragraphStyleDeletionResult(
        epoch, intent, catalogueGeneration, styleName, false, {},
        "The document changed before the paragraph style was deleted");
    return;
  }
  send(Message::DeleteParagraphStyle,
       {{"styleName", styleName},
        {"catalogueGeneration", QVariant::fromValue(catalogueGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::setLanguage(
    const QString &scope, const QString &language, const QString &expectedText,
    int cursor, int anchor, quint64 contextGeneration, quint64 epoch,
    quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Language selection rejected before mutation: stale document");
    emit languageSelectionResult(
        epoch, intent, contextGeneration, scope, language, false,
        "The document changed before language selection");
    return;
  }
  send(Message::SetLanguage,
       {{"scope", scope}, {"language", language}, {"text", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertSpecialCharacter(
    const QString &symbols, const QString &fontName,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Special-character insertion rejected before mutation: stale document");
    emit specialCharacterResult(
        epoch, intent, contextGeneration, symbols, fontName, false,
        "The document changed before special-character insertion");
    return;
  }
  send(Message::InsertSpecialCharacter,
       {{"symbols", symbols}, {"fontName", fontName},
        {"text", expectedText}, {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertTableOfContents(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Table-of-contents insertion rejected before mutation: stale document");
    emit tableOfContentsResult(
        epoch, intent, contextGeneration, false,
        "The document changed before table-of-contents insertion");
    return;
  }
  send(Message::InsertTableOfContents,
       {{"text", expectedText}, {"cursor", cursor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertTableCaption(
    const QString &caption, const QString &expectedText, int cursor, int row,
    int column, int rows, int columns, quint64 contextGeneration,
    quint64 tableContextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Table-caption insertion rejected before mutation: stale document");
    emit tableCaptionResult(epoch, intent, contextGeneration,
                            tableContextGeneration, caption, false,
                            "The document changed before caption insertion");
    return;
  }
  send(Message::InsertTableCaption,
       {{"caption", caption}, {"text", expectedText}, {"cursor", cursor},
        {"row", row}, {"column", column}, {"rows", rows},
        {"columns", columns},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"tableGeneration", QVariant::fromValue(tableContextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertIndexEntry(
    const QString &selectedText, const QString &expectedText, int cursor,
    int anchor, quint64 contextGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Index Entry insertion rejected before mutation: stale document");
    emit indexEntryResult(epoch, intent, contextGeneration, selectedText,
                          false,
                          "The document changed before Index Entry insertion");
    return;
  }
  send(Message::InsertIndexEntry,
       {{"selectedText", selectedText}, {"text", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertImageCaption(
    const QString &caption, const QString &graphicId,
    quint64 graphicGeneration, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Image-caption insertion rejected before mutation: stale document");
    emit imageCaptionResult(epoch, intent, graphicGeneration, graphicId,
                            caption, false,
                            "The document changed before caption insertion");
    return;
  }
  send(Message::InsertImageCaption,
       {{"caption", caption}, {"graphicId", graphicId},
        {"graphicGeneration", QVariant::fromValue(graphicGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertFormulaObject(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Formula Object insertion rejected before mutation: stale document");
    emit formulaObjectResult(
        epoch, intent, contextGeneration, false,
        "The document changed before Formula Object insertion");
    return;
  }
  send(Message::InsertFormulaObject,
       {{"text", expectedText}, {"cursor", cursor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertReference(const QString &target,
                                        const QString &expectedText, int cursor,
                                        quint64 contextGeneration,
                                        quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Cross-reference insertion rejected before mutation: stale document");
    emit referenceInsertionResult(epoch, intent, contextGeneration, target,
                                  false,
                                  "The document changed before cross-reference insertion");
    return;
  }
  send(Message::InsertReference,
       {{"target", target}, {"text", expectedText}, {"cursor", cursor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertComment(const QString &text, const QString &author,
                                      const QString &expectedText, int cursor,
                                      int anchor, quint64 contextGeneration,
                                      quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Comment insertion rejected before mutation: stale document");
    emit commentInsertionResult(epoch, intent, contextGeneration, text, author,
                                false, "The document changed before comment insertion");
    return;
  }
  send(Message::InsertComment,
       {{"commentText", text}, {"author", author}, {"text", expectedText},
        {"cursor", cursor}, {"anchor", anchor},
        {"generation", QVariant::fromValue(contextGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::goToComment(const QString &id,
                                    quint64 catalogueGeneration,
                                    quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch) {
    emit commentNavigationResult(
        epoch, ticket, id, catalogueGeneration, {},
        "The document changed before comment navigation");
    return;
  }
  send(Message::GoToComment,
       {{"id", id},
        {"generation", QVariant::fromValue(catalogueGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::deleteComment(const QString &id,
                                      quint64 catalogueGeneration,
                                      quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Comment deletion rejected before mutation: stale document");
    emit commentDeletionResult(epoch, intent, id, catalogueGeneration, false,
                               "The document changed before comment deletion");
    return;
  }
  send(Message::DeleteComment,
       {{"id", id},
        {"generation", QVariant::fromValue(catalogueGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::goToRedline(const QString &id,
                                    quint64 catalogueGeneration,
                                    quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch) {
    emit redlineNavigationResult(
        epoch, ticket, id, catalogueGeneration, {},
        "The document changed before tracked-change navigation");
    return;
  }
  send(Message::GoToRedline,
       {{"id", id},
        {"generation", QVariant::fromValue(catalogueGeneration)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::decideRedline(const QString &id,
                                      quint64 catalogueGeneration,
                                      RedlineDecisionAction action, bool bulk,
                                      bool moveToNext, quint64 epoch,
                                      quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Tracked-change decision rejected before mutation: stale document");
    emit redlineDecisionResult(
        epoch, intent, id, catalogueGeneration, action, false,
        "The document changed before the tracked-change decision", {}, {});
    return;
  }
  send(Message::DecideRedline,
       {{"id", id},
        {"generation", QVariant::fromValue(catalogueGeneration)},
        {"action", int(action)},
        {"accept", action == RedlineDecisionAction::Accept},
        {"bulk", bulk},
        {"moveToNext", moveToNext},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::setTrackedChangesVisible(bool visible, quint64 epoch,
                                                 quint64 ticket) {
  if (epoch != m_epoch) {
    emit trackedChangesVisibilityResult(
        epoch, ticket, visible,
        "The document changed before tracked-change visibility was applied");
    return;
  }
  send(Message::SetTrackedChangesVisibility,
       {{"visible", visible}, {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::setFormattingMarks(bool visible, quint64 epoch,
                                           quint64 ticket) {
  if (epoch != m_epoch) {
    emit formattingMarksResult(
        epoch, ticket, visible,
        "The document changed before formatting marks were applied");
    return;
  }
  send(Message::SetFormattingMarks,
       {{"visible", visible}, {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::setViewLayout(const QString &mode, quint64 epoch,
                                      quint64 ticket) {
  if (epoch != m_epoch || !ticket ||
      (mode != QStringLiteral("single") &&
       mode != QStringLiteral("automatic") &&
       mode != QStringLiteral("book"))) {
    emit viewLayoutResult(
        epoch, ticket, mode, {},
        "The document changed before the page view layout was applied");
    return;
  }
  send(Message::SetViewLayout,
       {{"mode", mode}, {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::setSelectionMode(int mode, quint64 epoch,
                                         quint64 ticket) {
  if (epoch != m_epoch || !ticket || mode < 0 || mode > 3) {
    emit selectionModeResult(
        epoch, ticket, mode,
        "The document changed before the selection mode was applied");
    return;
  }
  send(Message::SetSelectionMode,
       {{"mode", mode}, {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::setSpellOnline(bool enabled, quint64 epoch,
                                       quint64 ticket) {
  if (epoch != m_epoch) {
    emit spellOnlineResult(
        epoch, ticket, enabled,
        "The document changed before automatic spellcheck was applied");
    return;
  }
  send(Message::SetSpellOnline,
       {{"enabled", enabled}, {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::setOnlineAutoFormat(bool enabled, quint64 epoch,
                                            quint64 ticket) {
  if (epoch != m_epoch || !ticket) {
    emit onlineAutoFormatResult(
        epoch, ticket, enabled,
        "The document changed before automatic formatting while typing was applied");
    return;
  }
  send(Message::SetOnlineAutoFormat,
       {{"enabled", enabled}, {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::setFormatPaintbrush(bool active, bool persistent,
                                             quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch) {
    emit formatPaintbrushStateResult(
        epoch, ticket, active,
        "The document changed before Clone Formatting was updated");
    return;
  }
  send(Message::SetFormatPaintbrush,
       {{"active", active},
        {"persistent", persistent},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::insertTable(int rows, int columns, const QString &expectedText,
                                   int cursor, quint64 epoch, quint64 intent,
                                   bool heading, bool dontSplit) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent, "Table request rejected before mutation: stale document");
    emit tableInsertionRejected(epoch, "The document changed before table insertion");
    return;
  }
  send(Message::InsertTable, {{"rows", rows}, {"columns", columns},
                             {"heading", heading}, {"dontSplit", dontSplit},
                             {"text", expectedText}, {"cursor", cursor},
                             {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertImage(const QString &path, const QString &expectedText,
                                   int cursor, quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent, "Image request rejected before mutation: stale document");
    emit imageInsertionRejected(epoch, "The document changed before image insertion");
    return;
  }
  send(Message::InsertImage, {{"path", path}, {"text", expectedText}, {"cursor", cursor},
                             {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::replaceImage(const QByteArray &bytes,
                                     const QByteArray &format,
                                     const QString &graphicId,
                                     quint64 graphicGeneration,
                                     quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Image replacement rejected before mutation: stale document");
    emit imageReplacementResult(
        epoch, intent, graphicGeneration, graphicId, false,
        "The document changed before image replacement");
    return;
  }
  if (!m_profile || bytes.isEmpty() || bytes.size() > embeddedImageFileLimit ||
      format.isEmpty() || embeddedImageFormat(QString::fromLatin1(format)) != format) {
    emit editUnchanged(epoch, intent,
                       "Image replacement rejected before mutation");
    emit imageReplacementResult(epoch, intent, graphicGeneration, graphicId,
                                false, QString::fromLatin1(invalidEmbeddedImage));
    return;
  }
  auto snapshot = std::make_unique<QTemporaryFile>(
      QDir(m_profile->path()).filePath(
          QStringLiteral("replace-image-client-XXXXXX.") + QString::fromLatin1(format)));
  if (!snapshot->open() || snapshot->write(bytes) != bytes.size() ||
      !snapshot->flush()) {
    emit editUnchanged(epoch, intent,
                       "Image replacement rejected before mutation");
    emit imageReplacementResult(
        epoch, intent, graphicGeneration, graphicId, false,
        QString::fromLatin1(embeddedImageSnapshotFailed));
    return;
  }
  snapshot->close();
  m_imageReplacementSnapshot = std::move(snapshot);
  send(Message::ReplaceImage,
       {{"path", m_imageReplacementSnapshot->fileName()}, {"id", graphicId},
        {"generation", QVariant::fromValue(graphicGeneration)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::insertDocument(
    const QString &path, const QString &sourceName,
    const QByteArray &expectedSha256, const QString &expectedText, int cursor,
    quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Document insertion rejected before mutation: stale document");
    emit documentInsertionResult(epoch, intent, sourceName, false,
                                 "stale-context");
    return;
  }
  send(Message::InsertDocument,
       {{"path", path}, {"sourceName", sourceName},
        {"sha256", expectedSha256},
        {"text", expectedText}, {"cursor", cursor},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::imageWrap(const QString &uno, const QString &id, quint64 generation,
                                 quint64 epoch, quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent, "Image wrap rejected before mutation: stale document");
    emit imageWrapRejected(epoch, intent, "The document changed before image wrapping"); return;
  }
  send(Message::ImageWrap, {{"uno", uno}, {"id", id}, {"generation", QVariant::fromValue(generation)},
                          {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::imageAnchor(const QString &uno, const QString &id,
                                    quint64 generation, quint64 epoch,
                                    quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent,
                       "Image anchor rejected before mutation: stale document");
    emit imageAnchorResult(epoch, intent, generation, id, uno, false,
                           "The document changed before image anchoring");
    return;
  }
  send(Message::ImageAnchor,
       {{"uno", uno}, {"id", id},
        {"generation", QVariant::fromValue(generation)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::imageArrange(const QString &uno, const QString &id,
                                     quint64 generation, quint64 epoch,
                                     quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Image arrange rejected before mutation: stale document");
    emit imageArrangeResult(epoch, intent, generation, id, uno, false, false,
                            "The document changed before image arrangement");
    return;
  }
  send(Message::ImageArrange,
       {{"uno", uno}, {"id", id},
        {"generation", QVariant::fromValue(generation)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::imageAlign(const QString &uno, const QString &id,
                                   quint64 generation, quint64 epoch,
                                   quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Image align rejected before mutation: stale document");
    emit imageAlignResult(epoch, intent, generation, id, uno, false, false,
                          "The document changed before image alignment");
    return;
  }
  send(Message::ImageAlign,
       {{"uno", uno}, {"id", id},
        {"generation", QVariant::fromValue(generation)},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::resizeImage(const QString &id,
                                    quint64 graphicGeneration, int handle,
                                    QPoint start, QPoint end, quint64 epoch,
                                    quint64 intent) {
  if (epoch != m_epoch) {
    emit editUnchanged(
        epoch, intent,
        "Image resize rejected before mutation: stale document");
    emit imageResizeResult(epoch, intent, graphicGeneration, id, {}, false,
                           "The document changed before image resizing");
    return;
  }
  send(Message::ResizeImage,
       {{"id", id},
        {"generation", QVariant::fromValue(graphicGeneration)},
        {"handle", handle}, {"start", start}, {"end", end},
        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::key(int t, int c, int k, quint64 intent,
                            quint64 navigationTicket, quint64 expectedEpoch) {
  if (navigationTicket && expectedEpoch != m_epoch) return;
  send(Message::Key, {{"type", t},
                      {"character", c},
                      {"code", k},
                      {"intent", QVariant::fromValue(intent)},
                      {"navigationTicket", QVariant::fromValue(navigationTicket)}});
}
void LibreOfficeEngine::mouse(int t, int x, int y, int n, int b, int m,
                              quint64 expectedEpoch,
                              quint64 formatPaintbrushIntent) {
  if (formatPaintbrushIntent && expectedEpoch != m_epoch) {
    emit formatPaintbrushApplyResult(
        expectedEpoch, formatPaintbrushIntent, false, true,
        "Clone Formatting target rejected before mutation: stale document");
    return;
  }
  send(Message::Mouse, {{"type", t},
                        {"x", x},
                        {"y", y},
                        {"count", n},
                        {"buttons", b},
                        {"modifiers", m},
                        {"formatPaintbrushIntent",
                         QVariant::fromValue(formatPaintbrushIntent)}});
}
void LibreOfficeEngine::requestPointerMenu(QPoint position, quint64 epoch,
                                           quint64 ticket) {
  if (epoch == m_epoch && ticket)
    send(Message::RequestPointerMenu,
         {{"position", position}, {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::composition(int type, const QString &text) {
  send(Message::Composition, {{"type", type}, {"text", text}});
}
void LibreOfficeEngine::paste(const QByteArray &bytes, const QByteArray &mime,
                              quint64 expectedEpoch, quint64 intent) {
  if (expectedEpoch != m_epoch) {
    if (intent)
      emit editUnchanged(expectedEpoch, intent,
                         "Paste rejected before mutation: stale document");
    return;
  }
  send(Message::Paste, {{"bytes", bytes}, {"mime", mime},
                        {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::pasteImage(const QByteArray &png, const QString &paragraph,
                                  int cursor, const QRectF &caret, quint64 epoch,
                                  quint64 intent, bool useWriterDefaultAnchor) {
  if (epoch != m_epoch) {
    emit editUnchanged(epoch, intent, "Image paste rejected before mutation: stale document");
    return;
  }
  send(Message::Paste, {{"bytes", png}, {"mime", QByteArray("image/png")},
                        {"paragraph", paragraph}, {"cursor", cursor},
                        {"caret", caret}, {"intent", QVariant::fromValue(intent)},
                        {"useWriterDefaultAnchor", useWriterDefaultAnchor}});
}
void LibreOfficeEngine::copy(bool cut, quint64 intent) {
  send(Message::Copy, {{"cut", cut}, {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::copyImage(const QString &id, quint64 generation,
                                 quint64 epoch, quint64 ticket) {
  if (epoch == m_epoch && ticket)
    send(Message::CopyImage, {{"id", id},
        {"generation", QVariant::fromValue(generation)},
        {"ticket", QVariant::fromValue(ticket)}});
}
void LibreOfficeEngine::cutImage(const QString &id, quint64 generation,
                                 quint64 epoch, quint64 intent) {
  if (!intent)
    return;
  if (epoch != m_epoch) {
    emit imageCutResult(epoch, intent, false, false);
    return;
  }
  send(Message::CutImage, {{"id", id},
      {"generation", QVariant::fromValue(generation)},
      {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::selection() { send(Message::Selection); }
void LibreOfficeEngine::save(const QString &path, quint64 request) {
  send(Message::Save,
       {{"path", path}, {"request", QVariant::fromValue(request)}});
}
void LibreOfficeEngine::exportPdf(
    const QString &path, quint64 epoch, quint64 request,
    const PdfExportOptions &options) {
  if (epoch != m_epoch) {
    emit exportedPdf(epoch, request, false);
    return;
  }
  QVariantMap message{{"path", path}, {"request", QVariant::fromValue(request)}};
  if (const auto &pages = options.pages; pages) {
    message.insert("pageRange", pages->range);
    message.insert("observedPageCount", pages->observedPageCount);
  }
  if (options.losslessImages.has_value())
    message.insert("losslessImages", *options.losslessImages);
  if (options.jpegQuality)
    message.insert("jpegQuality", *options.jpegQuality);
  if (options.imageResolutionDpi)
    message.insert("imageResolutionDpi", *options.imageResolutionDpi);
  send(Message::ExportPdf, message);
}
void LibreOfficeEngine::exportEpub(const QString &path, quint64 epoch,
                                   quint64 request) {
  if (epoch != m_epoch) {
    emit exportedEpub(epoch, request, false);
    return;
  }
  send(Message::ExportEpub,
       {{"path", path}, {"request", QVariant::fromValue(request)}});
}
void LibreOfficeEngine::exportHtml(const QString &path, quint64 epoch,
                                   quint64 request) {
  if (epoch != m_epoch) {
    emit exportedHtml(epoch, request, false);
    return;
  }
  send(Message::ExportHtml,
       {{"path", path}, {"request", QVariant::fromValue(request)}});
}
void LibreOfficeEngine::saveCopy(const QString &path, quint64 epoch,
                                 quint64 request, const QString &format) {
  const QFileInfo target(path);
  const QFileInfo parent(target.absolutePath());
  if (epoch != m_epoch || !request || !target.isAbsolute() || target.isDir() ||
      !parent.exists() || !parent.isDir() ||
      !saveCopyFormatMatches(format, target.suffix())) {
    emit savedCopy(epoch, request, false);
    return;
  }
  send(Message::SaveCopy,
       {{"path", path}, {"format", format},
        {"request", QVariant::fromValue(request)}});
}
void LibreOfficeEngine::viewport(QRect twips, QSize pixels, QSize tileTwips,
                                 quint64 epoch, quint64 generation) {
  if (epoch != m_epoch || !generation || twips.width() <= 0 ||
      twips.height() <= 0 || pixels.width() <= 0 ||
      pixels.height() <= 0 || tileTwips.width() <= 0 ||
      tileTwips.height() <= 0) {
    emit visiblePageGeometry(
        epoch, generation, -1, 0, {}, {}, {},
        QStringLiteral("The visible-page request has stale or invalid context"));
    return;
  }
  send(Message::Viewport,
       {{"twips", twips}, {"pixels", pixels}, {"tileTwips", tileTwips},
        {"generation", QVariant::fromValue(generation)}});
}
void LibreOfficeEngine::replaceTextContext(const QString &expected, int cursor,
                                           int from, int length,
                                           const QString &commit,
                                           quint64 intent) {
  send(Message::ReplaceContext, {{"text", expected},
                                 {"cursor", cursor},
                                 {"from", from},
                                 {"length", length},
                                 {"commit", commit},
                                 {"intent", QVariant::fromValue(intent)}});
}
void LibreOfficeEngine::setSelectionHandle(bool start, QPoint twips) {
  send(Message::SelectionHandle, {{"start", start}, {"point", twips}});
}
void LibreOfficeEngine::receive(Message type, const QVariantMap &p) {
  const auto epoch = p.value("epoch").toULongLong();
  switch (type) {
  case Message::Opened: {
    const bool wholeWordSearchSupported =
        p.value("wholeWordSearchSupported").typeId() == QMetaType::Bool &&
        p.value("wholeWordSearchSupported").toBool();
    const auto diacriticCapability = p.value("diacriticSearchSupported");
    const bool diacriticSearchSupported =
        diacriticCapability.typeId() == QMetaType::Bool && diacriticCapability.toBool();
    const auto regularExpressionCapability = p.value("regularExpressionSearchSupported");
    const bool regularExpressionSearchSupported = regularExpressionCapability.typeId() == QMetaType::Bool &&
                                                  regularExpressionCapability.toBool();
    const auto regularExpressionReplaceCapability = p.value("regularExpressionReplaceSupported");
    const bool regularExpressionReplaceSupported =
        regularExpressionReplaceCapability.typeId() == QMetaType::Bool &&
        regularExpressionReplaceCapability.toBool();
    const bool scopedReplaceSupported =
        p.value("scopedReplaceSupported").typeId() == QMetaType::Bool &&
        p.value("scopedReplaceSupported").toBool();
    const auto findAllCapability = p.value("scopedFindAllSupported");
    const bool scopedFindAllSupported =
        findAllCapability.typeId() == QMetaType::Bool && findAllCapability.toBool();
    const auto scopedRegexCapability = p.value("scopedRegularExpressionSupported");
    const bool scopedRegularExpressionSupported =
        scopedRegexCapability.typeId() == QMetaType::Bool &&
        scopedRegexCapability.toBool();
    if (epoch == m_epoch) {
      m_openPending = false;
      m_wholeWordSearchEpoch = wholeWordSearchSupported ? epoch : 0;
      m_diacriticSearchEpoch = diacriticSearchSupported ? epoch : 0;
      m_regularExpressionSearchEpoch = regularExpressionSearchSupported ? epoch : 0;
      m_regularExpressionReplaceEpoch = regularExpressionReplaceSupported ? epoch : 0;
      m_scopedReplaceEpoch = scopedReplaceSupported ? epoch : 0;
      m_scopedFindAllEpoch = scopedFindAllSupported ? epoch : 0;
      m_scopedRegularExpressionEpoch =
          scopedRegularExpressionSupported ? epoch : 0;
    }
    emit literalSearchCapabilities(epoch, wholeWordSearchSupported,
                                   scopedReplaceSupported, scopedFindAllSupported,
                                   diacriticSearchSupported, regularExpressionSearchSupported,
                                   regularExpressionReplaceSupported,
                                   scopedRegularExpressionSupported);
    emit opened(epoch, p.value("size").toSize(), p.value("parts").toInt(),
                p.value("ms").toDouble(), p.value("version").toString(),
                p.value("readOnly").toBool(),
                p.value("fontFamilies").toStringList(),
                p.value("fontCatalogueError").toString(),
                p.value("paragraphStyles").toStringList(),
                p.value("styleCatalogueError").toString(),
                p.value("characterStyles").toStringList(),
                p.value("characterStyleCatalogueError").toString(),
                p.value("dictionaryAvailable").toBool());
    break;
  }
  case Message::Failed:
    if (epoch == m_epoch)
      m_openPending = false;
    emit failed(epoch, p.value("error").toString());
    break;
  case Message::Callback:
    emit callback(epoch, p.value("type").toInt(),
                  p.value("payload").toByteArray());
    break;
  case Message::PointerMenuResult:
    emit pointerMenuResult(epoch, p.value("ticket").toULongLong(),
                           p.value("graphicGeneration").toULongLong());
    break;
  case Message::SelectionReady:
    emit selectionReady(epoch, p.value("text").toString());
    break;
  case Message::ClipboardReady:
    emit clipboardReady(epoch, p.value("plain").toByteArray(),
                        p.value("html").toByteArray());
    break;
  case Message::ImageClipboardReady:
    emit imageClipboardReady(epoch, p.value("ticket").toULongLong(),
                             p.value("png").toByteArray());
    break;
  case Message::ImageCutResult:
    emit imageCutResult(epoch, p.value("intent").toULongLong(),
                        p.value("cut").toBool(), p.value("unconfirmed").toBool());
    break;
  case Message::PasteResult:
    emit pasteResult(epoch, p.value("intent").toULongLong(),
                     p.value("accepted").toBool(), p.value("error").toString(),
                     p.value("unconfirmed").toBool());
    break;
  case Message::Saved:
    emit saved(epoch, p.value("request").toULongLong(), p.value("ok").toBool());
    break;
  case Message::ExportedPdf:
    emit exportedPdf(epoch, p.value("request").toULongLong(), p.value("ok").toBool());
    break;
  case Message::ExportedEpub:
    emit exportedEpub(epoch, p.value("request").toULongLong(),
                      p.value("ok").toBool());
    break;
  case Message::ExportedHtml:
    emit exportedHtml(epoch, p.value("request").toULongLong(),
                      p.value("ok").toBool());
    break;
  case Message::SavedCopy:
    emit savedCopy(epoch, p.value("request").toULongLong(),
                   p.value("ok").toBool());
    break;
  case Message::GraphicContext:
    emit graphicContext(epoch, p.value("generation").toULongLong(),
                        p.value("id").toString(), p.value("bounds").toRectF(),
                        p.value("handles").toList(),
                        p.value("rotation").toInt(),
                        p.value("asChar").toBool());
    break;
  case Message::PhysicalPageCount:
    emit physicalPageCountChanged(epoch, p.value("count").toInt(),
                                  p.value("current").toInt(),
                                  p.value("extent").toRectF());
    break;
  case Message::VisiblePageGeometry:
    emit visiblePageGeometry(epoch, p.value("generation").toULongLong(),
                             p.value("viewId").toInt(),
                             p.value("count").toInt(),
                             p.value("pageStatus").toString(),
                             p.value("visible").toRectF(),
                             p.value("pages").toList(),
                             p.value("error").toString());
    break;
  case Message::PageNavigationResult:
    emit pageNavigationResult(epoch, p.value("ticket").toULongLong(), p.value("page").toInt(),
         p.value("count").toInt(), p.value("caret").toRectF(), p.value("extent").toRectF(), p.value("error").toString()); break;
  case Message::LiteralSearchResult:
    emit literalSearchResult(epoch, p.value("ticket").toULongLong(), p.value("found").toBool(),
         p.value("selected").toString(), p.value("rectangle").toRectF(), p.value("error").toString());
    break;
  case Message::LiteralFindAllResult: {
    const auto rejection = p.value("rejectedBeforeSearch");
    emit literalFindAllResult(epoch, p.value("ticket").toULongLong(),
                              p.value("count").toInt(),
                              p.value("bounds").toRectF(),
                              p.value("error").toString(),
                              rejection.typeId() == QMetaType::Bool && rejection.toBool());
    break;
  }
  case Message::LiteralReplaceResult:
    emit literalReplaceResult(
        epoch, p.value("intent").toULongLong(),
        p.value("matchTicket").toULongLong(),
        p.value("replaced").toBool(), p.value("foundNext").toBool(),
        p.value("selected").toString(), p.value("rectangle").toRectF(),
        p.value("error").toString());
    break;
  case Message::NavigationKeyHandled:
    emit navigationKeyHandled(epoch, p.value("ticket").toULongLong());
    break;
  case Message::ImageWrapRejected:
    emit imageWrapRejected(epoch, p.value("intent").toULongLong(), p.value("reason").toString());
    break;
  case Message::ImageWrapResult:
    emit imageWrapResult(epoch, p.value("intent").toULongLong(),
                         p.value("uno").toString(),
                         p.value("applied").toBool(),
                         p.value("unchanged").toBool(),
                         p.value("error").toString());
    break;
  case Message::ImageAnchorResult:
    emit imageAnchorResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("id").toString(),
        p.value("uno").toString(), p.value("applied").toBool(),
        p.value("error").toString());
    break;
  case Message::ImageArrangeResult:
    emit imageArrangeResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("id").toString(),
        p.value("uno").toString(), p.value("applied").toBool(),
        p.value("unchanged").toBool(), p.value("error").toString());
    break;
  case Message::ImageAlignResult:
    emit imageAlignResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("id").toString(),
        p.value("uno").toString(), p.value("applied").toBool(),
        p.value("unchanged").toBool(), p.value("error").toString());
    break;
  case Message::ImageReplacementResult:
    emit imageReplacementResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("id").toString(),
        p.value("replaced").toBool(), p.value("error").toString());
    m_imageReplacementSnapshot.reset();
    break;
  case Message::ImageResizeResult:
    emit imageResizeResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("id").toString(),
        p.value("bounds").toRectF(), p.value("resized").toBool(),
        p.value("error").toString());
    break;
  case Message::TableStructureRejected:
    emit tableStructureRejected(epoch, p.value("intent").toULongLong(), p.value("reason").toString());
    break;
  case Message::SplitTableCellResult:
    emit splitTableCellResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("amount").toInt(),
        p.value("horizontal").toBool(), p.value("proportional").toBool(),
        p.value("applied").toBool(), p.value("error").toString());
    break;
  case Message::SetTableBorderResult:
    emit tableBorderResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("preset").toString(),
        p.value("applied").toBool(), p.value("error").toString());
    break;
  case Message::SetTableCellBackgroundResult:
    emit tableCellBackgroundResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("color").toString(),
        p.value("applied").toBool(), p.value("error").toString());
    break;
  case Message::SetTableCellVerticalAlignmentResult:
    emit tableCellVerticalAlignmentResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(),
        p.value("alignment").toString(), p.value("applied").toBool(),
        p.value("error").toString());
    break;
  case Message::TableToTextResult:
    if (!tableToTextResultPayloadValid(p)) {
      emit tableToTextResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), QStringLiteral("\t"), false,
          true,
          "Malformed Table to Text result; unsaved state remains protected");
      break;
    }
    emit tableToTextResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(),
        p.value("delimiter").toString(), p.value("converted").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::SplitTableResult:
    if (!splitTableResultPayloadValid(p)) {
      const int rawMode = p.value("mode").metaType() == QMetaType::fromType<int>()
          ? p.value("mode").toInt()
          : 0;
      emit splitTableResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), rawMode, false, true,
          "Malformed Split Table result; unsaved state remains protected");
      break;
    }
    emit splitTableResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("mode").toInt(),
        p.value("applied").toBool(), p.value("mutationStarted").toBool(),
        p.value("error").toString());
    break;
  case Message::TableDistributeRowsResult:
    if (!tableDistributeRowsResultPayloadValid(p)) {
      emit tableDistributeRowsResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), false, false, true,
          "Malformed Distribute Rows Evenly result; unsaved state remains protected");
      break;
    }
    emit tableDistributeRowsResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("applied").toBool(),
        p.value("unchanged").toBool(), p.value("mutationStarted").toBool(),
        p.value("error").toString());
    break;
  case Message::TextSelectionIdentityResult:
    if (!textSelectionIdentityResultPayloadValid(p)) {
      emit textSelectionIdentityResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, 0,
          "Malformed Text-to-Table selection identity result");
      break;
    }
    emit textSelectionIdentityResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("sha256").toByteArray(),
        p.value("utf8Bytes").toInt(), p.value("error").toString());
    break;
  case Message::TextToTableResult:
    if (!textToTableResultPayloadValid(p)) {
      emit textToTableResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), false, false, true,
          "Malformed Text to Table result; unsaved state remains protected");
      break;
    }
    emit textToTableResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(),
        p.value("converted").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::SortSelectionIdentityResult:
    if (!sortSelectionIdentityResultPayloadValid(p)) {
      emit sortSelectionIdentityResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), p.value("mode").toString(),
          {}, 0, "Malformed Sort selection identity result");
      break;
    }
    emit sortSelectionIdentityResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("mode").toString(),
        p.value("sha256").toByteArray(), p.value("utf8Bytes").toInt(),
        p.value("error").toString());
    break;
  case Message::SortSelectionResult:
    if (!sortSelectionResultPayloadValid(p)) {
      emit sortSelectionResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), p.value("mode").toString(),
          p.value("descending").toBool(), false, false, true,
          "Malformed Sort result; unsaved state remains protected");
      break;
    }
    emit sortSelectionResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("mode").toString(),
        p.value("descending").toBool(), p.value("sorted").toBool(),
        p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::WordCountResult:
    if (!wordCountResultPayloadValid(p)) {
      emit wordCountResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          p.value("mutationObserved").toBool(),
          "Malformed Word Count result");
      break;
    }
    emit wordCountResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(),
        p.value("mutationObserved").toBool(), p.value("error").toString());
    break;
  case Message::WordCountLiveResult:
    if (wordCountLiveResultPayloadValid(p))
      emit wordCountLiveResult(epoch, p.value("ticket").toULongLong(),
                               p.value("data").toMap(),
                               p.value("error").toString());
    break;
  case Message::SpellingDialogResult:
    if (!spellingDialogResultPayloadValid(p)) {
      emit spellingDialogResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          p.value("mutationObserved").toBool(),
          "Malformed Spelling dialog result");
      break;
    }
    emit spellingDialogResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(),
        p.value("mutationObserved").toBool(), p.value("error").toString());
    break;
  case Message::SpellingSuggestionResult:
    if (!spellingSuggestionResultPayloadValid(p)) {
      emit spellingSuggestionResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), {}, false, false, true,
          "Malformed Spelling result; unsaved state remains protected");
      break;
    }
    emit spellingSuggestionResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("changed").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::ThesaurusDialogResult:
    if (!thesaurusDialogResultPayloadValid(p)) {
      emit thesaurusDialogResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          p.value("mutationObserved").toBool(),
          "Malformed Thesaurus dialog result");
      break;
    }
    emit thesaurusDialogResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(), p.value("mutationObserved").toBool(),
        p.value("error").toString());
    break;
  case Message::ThesaurusAlternativeResult:
    if (!thesaurusAlternativeResultPayloadValid(p)) {
      emit thesaurusAlternativeResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), {}, false, false, true,
          "Malformed Thesaurus result; unsaved state remains protected");
      break;
    }
    emit thesaurusAlternativeResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("changed").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::DocumentPropertiesResult:
    if (!documentPropertiesResultPayloadValid(p)) {
      emit documentPropertiesResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          p.value("mutationObserved").toBool(),
          "Malformed Document Properties result");
      break;
    }
    emit documentPropertiesResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(),
        p.value("mutationObserved").toBool(), p.value("error").toString());
    break;
  case Message::DocumentPropertiesUpdateResult:
    if (!documentPropertiesUpdateResultPayloadValid(p)) {
      emit documentPropertiesUpdateResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), {}, false, false, true,
          "Malformed Document Properties update; unsaved state remains protected");
      break;
    }
    emit documentPropertiesUpdateResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("updated").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::ParagraphIndentsResult:
    if (!paragraphIndentsResultPayloadValid(p)) {
      emit paragraphIndentsResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          p.value("mutationObserved").toBool(),
          "Malformed Paragraph indents result");
      break;
    }
    emit paragraphIndentsResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(),
        p.value("mutationObserved").toBool(), p.value("error").toString());
    break;
  case Message::ParagraphIndentsUpdateResult:
    if (!paragraphIndentsUpdateResultPayloadValid(p)) {
      emit paragraphIndentsUpdateResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), {}, false, false, true,
          "Malformed Paragraph indents update; unsaved state remains protected");
      break;
    }
    emit paragraphIndentsUpdateResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("updated").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::TableLayoutResult: {
    const auto ticket = p.value("ticket").toULongLong();
    const auto generation = p.value("generation").toULongLong();
    if (!tableLayoutReplyValid(p, false)) {
      emit tableLayoutResult(epoch, ticket, generation, {}, false, true,
                             tr("Malformed Table Properties result"));
      break;
    }
    emit tableLayoutResult(epoch, ticket, generation, p.value("data").toMap(),
        p.value("success").toBool(), p.value("mutationObserved").toBool(),
        p.value("error").toString());
    break;
  }
  case Message::TableLayoutUpdateResult: {
    const auto intent = p.value("intent").toULongLong();
    const auto generation = p.value("generation").toULongLong();
    if (!tableLayoutReplyValid(p, true)) {
      emit tableLayoutUpdateResult(epoch, intent, generation, {}, false, false,
          true, tr("Malformed Table Properties update; unsaved state remains protected"));
      break;
    }
    emit tableLayoutUpdateResult(epoch, intent, generation, p.value("data").toMap(),
        p.value("updated").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  }
  case Message::PageColumnsResult:
    if (!pageColumnsResultPayloadValid(p)) {
      emit pageColumnsResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          p.value("mutationObserved").toBool(),
          "Malformed Page columns result");
      break;
    }
    emit pageColumnsResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(), p.value("mutationObserved").toBool(),
        p.value("error").toString());
    break;
  case Message::PageColumnsUpdateResult:
    if (!pageColumnsUpdateResultPayloadValid(p)) {
      emit pageColumnsUpdateResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), {}, false, false, true,
          "Malformed Page columns update; unsaved state remains protected");
      break;
    }
    emit pageColumnsUpdateResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("updated").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::CharacterFormatResult:
    if (!characterFormatResultPayloadValid(p)) {
      emit characterFormatResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          p.value("mutationObserved").toBool(),
          "Malformed Character format result");
      break;
    }
    emit characterFormatResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(), p.value("mutationObserved").toBool(),
        p.value("error").toString());
    break;
  case Message::CharacterSelectionStateResult:
    if (!characterSelectionStateResultPayloadValid(p)) {
      emit characterSelectionStateResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), {}, false,
          "Malformed Writer character-state result");
      break;
    }
    emit characterSelectionStateResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("success").toBool(), p.value("error").toString());
    break;
  case Message::CharacterFormatUpdateResult:
    if (!characterFormatUpdateResultPayloadValid(p)) {
      emit characterFormatUpdateResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), {}, false, false, true,
          "Malformed Character format update; unsaved state remains protected");
      break;
    }
    emit characterFormatUpdateResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("data").toMap(),
        p.value("updated").toBool(), p.value("unchanged").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::CurrentFieldUpdateResult:
    if (!currentFieldUpdateResultPayloadValid(p)) {
      emit currentFieldUpdateResult(
          epoch, p.value("ticket").toULongLong(),
          p.value("generation").toULongLong(), false, false,
          "Malformed Writer current-field update result");
      break;
    }
    emit currentFieldUpdateResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("generation").toULongLong(), p.value("updated").toBool(),
        p.value("unchanged").toBool(), p.value("error").toString());
    break;
  case Message::TableSelectionResult:
    emit tableSelectionResult(epoch, p.value("ticket").toULongLong(),
                              p.value("selected").toBool(),
                              p.value("error").toString());
    break;
  case Message::BookmarkInsertionResult:
    emit bookmarkInsertionResult(epoch, p.value("intent").toULongLong(),
                                 p.value("name").toString(),
                                 p.value("inserted").toBool(),
                                 p.value("error").toString());
    break;
  case Message::BookmarkCatalogue:
    emit bookmarkCatalogue(epoch, p.value("generation").toULongLong(),
                           p.value("names").toStringList(),
                           p.value("error").toString());
    break;
  case Message::UndoRedoHistory:
    emit undoRedoHistory(epoch, p.value("generation").toULongLong(),
                         p.value("undo").toStringList(),
                         p.value("redo").toStringList(),
                         p.value("error").toString(),
                         p.value("afterInput").toULongLong());
    break;
  case Message::BookmarkNavigationResult:
    emit bookmarkNavigationResult(
        epoch, p.value("ticket").toULongLong(), p.value("name").toString(),
        p.value("generation").toULongLong(),
        p.value("confirmation").toString(), p.value("physicalPage").toInt(),
        p.value("caret").toRectF(), p.value("error").toString());
    break;
  case Message::BookmarkDeletionResult:
    if (!bookmarkDeletionResultPayloadValid(p)) {
      emit bookmarkDeletionResult(
          epoch, p.value("intent").toULongLong(), {},
          p.value("generation").toULongLong(), false, true,
          "LibreOffice did not confirm bookmark deletion; unsaved state remains protected");
      break;
    }
    emit bookmarkDeletionResult(
        epoch, p.value("intent").toULongLong(), p.value("name").toString(),
        p.value("generation").toULongLong(), p.value("deleted").toBool(),
        p.value("mutationStarted").toBool(), p.value("error").toString());
    break;
  case Message::SectionInsertionResult:
    emit sectionInsertionResult(epoch, p.value("intent").toULongLong(),
                                p.value("requestedName").toString(),
                                p.value("actualName").toString(),
                                p.value("inserted").toBool(),
                                p.value("error").toString());
    break;
  case Message::SectionRenameResult:
    emit sectionRenameResult(epoch, p.value("intent").toULongLong(),
                             p.value("previousName").toString(),
                             p.value("requestedName").toString(),
                             p.value("renamed").toBool(),
                             p.value("error").toString());
    break;
  case Message::SectionRemovalResult:
    if (!sectionRemovalResultPayloadValid(p)) {
      emit sectionRemovalResult(
          epoch, p.value("intent").toULongLong(), {}, false, true,
          "LibreOffice did not confirm section removal; unsaved state remains protected");
      break;
    }
    emit sectionRemovalResult(epoch, p.value("intent").toULongLong(),
                              p.value("previousName").toString(),
                              p.value("removed").toBool(),
                              p.value("mutationStarted").toBool(),
                              p.value("error").toString());
    break;
  case Message::HyperlinkInsertionResult:
    emit hyperlinkInsertionResult(epoch, p.value("intent").toULongLong(),
                                  p.value("generation").toULongLong(),
                                  p.value("displayText").toString(),
                                  p.value("url").toString(),
                                  p.value("inserted").toBool(),
                                  p.value("error").toString());
    break;
  case Message::TextCaseResult:
    emit textCaseResult(epoch, p.value("intent").toULongLong(),
                        p.value("generation").toULongLong(),
                        p.value("uno").toString(),
                        p.value("applied").toBool(),
                        p.value("error").toString());
    break;
  case Message::TableOfContentsUpdateResult:
    emit tableOfContentsUpdateResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("updated").toBool(),
        p.value("error").toString());
    break;
  case Message::FieldsUpdateResult:
    emit fieldsUpdateResult(epoch, p.value("intent").toULongLong(),
                            p.value("refreshed").toBool(),
                            p.value("error").toString());
    break;
  case Message::TableOfContentsRemovalResult:
    emit tableOfContentsRemovalResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("removed").toBool(),
        p.value("error").toString());
    break;
  case Message::TableOfContentsEditResult:
    emit tableOfContentsEditResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("title").toString(),
        p.value("edited").toBool(), p.value("error").toString());
    break;
  case Message::ListActionResult:
    emit listActionResult(epoch, p.value("intent").toULongLong(),
                          p.value("generation").toULongLong(),
                          p.value("uno").toString(),
                          p.value("applied").toBool(),
                          p.value("error").toString());
    break;
  case Message::ListStructureResult: {
    const auto appliedVal = p.value("applied");
    const auto unchangedVal = p.value("unchanged");
    const auto errorVal = p.value("error");
    const bool payloadValid =
        p.value("epoch").metaType().id() == QMetaType::ULongLong &&
        p.value("intent").metaType().id() == QMetaType::ULongLong &&
        p.value("generation").metaType().id() == QMetaType::ULongLong &&
        p.value("uno").metaType().id() == QMetaType::QString &&
        appliedVal.metaType().id() == QMetaType::Bool &&
        unchangedVal.metaType().id() == QMetaType::Bool &&
        errorVal.metaType().id() == QMetaType::QString;
    if (!payloadValid) {
      emit listStructureResult(
          epoch, p.value("intent").toULongLong(),
          p.value("generation").toULongLong(), p.value("uno").toString(), false,
          false,
          QStringLiteral(
              "Malformed list-structure result; unsaved state remains protected"));
      break;
    }
    emit listStructureResult(epoch, p.value("intent").toULongLong(),
                             p.value("generation").toULongLong(),
                             p.value("uno").toString(), appliedVal.toBool(),
                             unchangedVal.toBool(), errorVal.toString());
    break;
  }
  case Message::ParagraphStyleUpdateResult:
    emit paragraphStyleUpdateResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(),
        p.value("styleName").toString(), p.value("applied").toBool(),
        p.value("error").toString());
    break;
  case Message::ParagraphStyleCreationResult:
    emit paragraphStyleCreationResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(),
        p.value("styleName").toString(), p.value("created").toBool(),
        p.value("paragraphStyles").toStringList(),
        p.value("error").toString());
    break;
  case Message::ParagraphStyleDeletionResult:
    emit paragraphStyleDeletionResult(
        epoch, p.value("intent").toULongLong(),
        p.value("catalogueGeneration").toULongLong(),
        p.value("styleName").toString(), p.value("deleted").toBool(),
        p.value("paragraphStyles").toStringList(),
        p.value("error").toString());
    break;
  case Message::ParagraphStyleCatalogue:
    emit paragraphStyleCatalogueChanged(
        epoch, p.value("paragraphStyles").toStringList(),
        p.value("error").toString());
    break;
  case Message::LanguageSelectionResult:
    emit languageSelectionResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(), p.value("scope").toString(),
        p.value("language").toString(), p.value("applied").toBool(),
        p.value("error").toString());
    break;
  case Message::SpecialCharacterResult:
    emit specialCharacterResult(epoch, p.value("intent").toULongLong(),
                                p.value("generation").toULongLong(),
                                p.value("symbols").toString(),
                                p.value("fontName").toString(),
                                p.value("inserted").toBool(),
                                p.value("error").toString());
    break;
  case Message::TableOfContentsResult:
    emit tableOfContentsResult(epoch, p.value("intent").toULongLong(),
                               p.value("generation").toULongLong(),
                               p.value("inserted").toBool(),
                               p.value("error").toString());
    break;
  case Message::TableCaptionResult:
    emit tableCaptionResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(),
        p.value("tableGeneration").toULongLong(),
        p.value("caption").toString(), p.value("inserted").toBool(),
        p.value("error").toString());
    break;
  case Message::IndexEntryResult:
    emit indexEntryResult(
        epoch, p.value("intent").toULongLong(),
        p.value("generation").toULongLong(),
        p.value("selectedText").toString(), p.value("inserted").toBool(),
        p.value("error").toString());
    break;
  case Message::ImageCaptionResult:
    emit imageCaptionResult(
        epoch, p.value("intent").toULongLong(),
        p.value("graphicGeneration").toULongLong(),
        p.value("graphicId").toString(), p.value("caption").toString(),
        p.value("inserted").toBool(), p.value("error").toString());
    break;
  case Message::FormulaObjectResult:
    emit formulaObjectResult(epoch, p.value("intent").toULongLong(),
                             p.value("generation").toULongLong(),
                             p.value("inserted").toBool(),
                             p.value("error").toString());
    break;
  case Message::ReferenceInsertionResult:
    emit referenceInsertionResult(epoch, p.value("intent").toULongLong(),
                                  p.value("generation").toULongLong(),
                                  p.value("target").toString(),
                                  p.value("inserted").toBool(),
                                  p.value("error").toString());
    break;
  case Message::CommentInsertionResult:
    emit commentInsertionResult(epoch, p.value("intent").toULongLong(),
                                p.value("generation").toULongLong(),
                                p.value("commentText").toString(),
                                p.value("author").toString(),
                                p.value("inserted").toBool(),
                                p.value("error").toString());
    break;
  case Message::CommentCatalogue:
    emit commentCatalogue(epoch, p.value("generation").toULongLong(),
                          p.value("comments").toList(),
                          p.value("error").toString());
    break;
  case Message::CommentNavigationResult:
    emit commentNavigationResult(epoch, p.value("ticket").toULongLong(),
                                 p.value("id").toString(),
                                 p.value("generation").toULongLong(),
                                 p.value("target").toRectF(),
                                 p.value("error").toString());
    break;
  case Message::CommentDeletionResult:
    emit commentDeletionResult(epoch, p.value("intent").toULongLong(),
                               p.value("id").toString(),
                               p.value("generation").toULongLong(),
                               p.value("deleted").toBool(),
                               p.value("error").toString());
    break;
  case Message::RedlineCatalogue:
    emit redlineCatalogue(epoch, p.value("generation").toULongLong(),
                          p.value("redlines").toList(),
                          p.value("error").toString());
    break;
  case Message::RedlineNavigationResult:
    emit redlineNavigationResult(epoch, p.value("ticket").toULongLong(),
                                 p.value("id").toString(),
                                 p.value("generation").toULongLong(),
                                 p.value("target").toRectF(),
                                 p.value("error").toString());
    break;
  case Message::RedlineDecisionResult: {
    bool actionOk = false;
    const int actionInt = p.contains("action")
        ? p.value("action").toInt(&actionOk)
        : ((actionOk = true),
           p.value("accept").toBool() ? int(RedlineDecisionAction::Accept)
                                     : int(RedlineDecisionAction::Reject));
    const bool validAction =
        actionOk && isValidRedlineDecisionAction(actionInt);
    const auto action = validAction ? RedlineDecisionAction(actionInt)
                                    : RedlineDecisionAction::Reject;
    emit redlineDecisionResult(epoch, p.value("intent").toULongLong(),
                               p.value("id").toString(),
                               p.value("generation").toULongLong(),
                               action,
                               validAction && p.value("decided").toBool(),
                               validAction
                                   ? p.value("error").toString()
                                   : QStringLiteral("Malformed tracked-change decision result"),
                               p.value("nextId").toString(),
                               p.value("nextTarget").toRectF());
    break;
  }
  case Message::TrackedChangesVisibilityResult:
    emit trackedChangesVisibilityResult(
        epoch, p.value("ticket").toULongLong(),
        p.value("visible").toBool(), p.value("error").toString());
    break;
  case Message::FormattingMarksResult:
    emit formattingMarksResult(epoch, p.value("ticket").toULongLong(),
                               p.value("visible").toBool(),
                               p.value("error").toString());
    break;
  case Message::ViewLayoutResult:
    emit viewLayoutResult(epoch, p.value("ticket").toULongLong(),
                          p.value("mode").toString(),
                          p.value("documentSize").toSize(),
                          p.value("error").toString());
    break;
  case Message::SelectionModeResult:
    emit selectionModeResult(epoch, p.value("ticket").toULongLong(),
                             p.value("mode").toInt(),
                             p.value("error").toString());
    break;
  case Message::SpellOnlineResult:
    emit spellOnlineResult(epoch, p.value("ticket").toULongLong(),
                           p.value("enabled").toBool(),
                           p.value("error").toString());
    break;
  case Message::OnlineAutoFormatResult:
    emit onlineAutoFormatResult(epoch, p.value("ticket").toULongLong(),
                                p.value("enabled").toBool(),
                                p.value("error").toString());
    break;
  case Message::FormatPaintbrushStateResult:
    emit formatPaintbrushStateResult(
        epoch, p.value("ticket").toULongLong(), p.value("active").toBool(),
        p.value("error").toString());
    break;
  case Message::FormatPaintbrushApplyResult:
    emit formatPaintbrushApplyResult(
        epoch, p.value("intent").toULongLong(),
        p.value("applied").toBool(), p.value("unchanged").toBool(),
        p.value("error").toString());
    break;
  case Message::TableInsertionRejected:
    emit tableInsertionRejected(epoch, p.value("reason").toString());
    break;
  case Message::ImageInsertionRejected:
    emit imageInsertionRejected(epoch, p.value("reason").toString());
    break;
  case Message::InsertDocumentResult:
    emit documentInsertionResult(
        epoch, p.value("intent").toULongLong(),
        p.value("sourceName").toString(), p.value("inserted").toBool(),
        p.value("errorCode").toString());
    break;
  case Message::Closed:
    emit closed(epoch);
    break;
  case Message::TextContext:
    emit textContext(epoch, p.value("paragraph").toByteArray(),
                     p.value("cursor").toInt());
    break;
  case Message::ReplacementResult:
    emit replacementResult(epoch, p.value("error").toString());
    break;
  case Message::EditUnchanged:
    emit editUnchanged(epoch, p.value("intent").toULongLong(),
                       p.value("reason").toString());
    break;
  case Message::Initialized:
    emit initialized(epoch);
    break;
  case Message::Stopped:
    m_stopped = true;
    break;
  case Message::Tiles: {
    // Do not allocate/decode images for a cancelled viewport.
    const auto ticket = p.value("ticket").toULongLong();
    const auto revision = p.value("revision").toULongLong();
    if (epoch != m_epoch || ticket != m_latest->load()) {
      emit tiles(epoch, ticket, revision, {}, p.value("ms").toDouble());
      break;
    }
    TileBatch batch;
    qint64 total = 0;
    for (auto v : p.value("tiles").toList()) {
      auto t = v.toMap();
      auto size = t.value("size").toSize();
      auto bytes = t.value("bytes").toByteArray();
      const auto expected = tileBytes(size);
      total += qMax(qint64(0), expected);
      if (expected < 0 || bytes.size() != expected || total > TileBatchBytes) {
        emit failed(epoch, "LOK helper returned an invalid tile batch");
        m_process->kill();
        return;
      }
      // QImage keeps the implicitly shared QByteArray alive across GUI/render
      // threads; no second full pixel allocation or memcpy on reception.
      auto *storage = new QByteArray(std::move(bytes));
      QImage image(
          reinterpret_cast<const uchar *>(storage->constData()), size.width(),
          size.height(), size.width() * 4, QImage::Format_ARGB32_Premultiplied,
          [](void *p) { delete static_cast<QByteArray *>(p); }, storage);
      batch.append({t.value("key").toString(), image});
    }
    emit tiles(epoch, p.value("ticket").toULongLong(),
               p.value("revision").toULongLong(), batch,
               p.value("ms").toDouble());
    break;
  }
  default:
    break;
  }
}
} // namespace lm
