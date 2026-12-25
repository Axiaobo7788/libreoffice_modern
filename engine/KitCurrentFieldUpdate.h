#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QString>

#include <optional>

namespace lm {

inline constexpr int WriterReferenceFieldTypeId = 12;

struct KitCurrentFieldState {
  int viewId = -1;
  QString identity;
  int typeId = -1;
  bool readOnly = true;
  bool available = false;
};

enum class KitCurrentFieldUpdateStatus {
  Applied,
  Unchanged,
  Rejected,
  Unsafe,
};

struct KitCurrentFieldUpdateReceipt {
  int viewId = -1;
  KitCurrentFieldUpdateStatus status = KitCurrentFieldUpdateStatus::Unsafe;
  QString nativeStatus;
  bool expandedChanged = false;
};

namespace current_field_update_detail {

inline bool canonicalIdentity(const QString &identity) {
  bool ok = false;
  const auto value = identity.toULongLong(&ok);
  return ok && value && QString::number(value) == identity;
}

inline std::optional<int> exactInteger(const QJsonValue &value) {
  if (!value.isDouble() || value.toDouble() != value.toInt())
    return std::nullopt;
  return value.toInt();
}

inline bool unchangedHistory(const QJsonObject &object) {
  if (object.size() != 4)
    return false;
  const auto undoBefore = exactInteger(object.value(QStringLiteral("undoBefore")));
  const auto undoAfter = exactInteger(object.value(QStringLiteral("undoAfter")));
  const auto redoBefore = exactInteger(object.value(QStringLiteral("redoBefore")));
  const auto redoAfter = exactInteger(object.value(QStringLiteral("redoAfter")));
  return undoBefore && undoAfter && redoBefore && redoAfter &&
         *undoBefore >= 0 && *redoBefore >= 0 &&
         *undoBefore == *undoAfter && *redoBefore == *redoAfter;
}

inline bool unchangedModified(const QJsonObject &object) {
  return object.size() == 2 &&
         object.value(QStringLiteral("before")).isBool() &&
         object.value(QStringLiteral("after")).isBool() &&
         object.value(QStringLiteral("before")).toBool() ==
             object.value(QStringLiteral("after")).toBool();
}

} // namespace current_field_update_detail

inline std::optional<KitCurrentFieldState>
parseKitCurrentFieldState(const QByteArray &bytes, int expectedView,
                          QString *error = nullptr) {
  const auto fail = [&](const QString &reason)
      -> std::optional<KitCurrentFieldState> {
    if (error)
      *error = reason;
    return std::nullopt;
  };
  if (bytes.isEmpty() || bytes.size() > 8192)
    return fail(QStringLiteral("Malformed Writer current-field state"));
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(bytes, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return fail(QStringLiteral("Malformed Writer current-field state"));
  const auto object = document.object();
  const auto schema = current_field_update_detail::exactInteger(
      object.value(QStringLiteral("schema")));
  const auto statusValue = object.value(QStringLiteral("status"));
  if (!schema || *schema != 1 || !statusValue.isString())
    return fail(QStringLiteral("Malformed Writer current-field state"));
  const auto status = statusValue.toString();
  if (status == QStringLiteral("unsupported") ||
      status == QStringLiteral("unavailable")) {
    if (object.size() != 2)
      return fail(QStringLiteral("Malformed Writer current-field state"));
    if (error)
      error->clear();
    return KitCurrentFieldState{};
  }
  const auto view = current_field_update_detail::exactInteger(
      object.value(QStringLiteral("viewId")));
  if (!view || *view != expectedView || expectedView < 0)
    return fail(QStringLiteral("Writer current-field view identity mismatch"));
  if (status == QStringLiteral("none")) {
    if (object.size() != 3)
      return fail(QStringLiteral("Malformed Writer current-field state"));
    if (error)
      error->clear();
    return KitCurrentFieldState{*view};
  }
  const auto identityValue = object.value(QStringLiteral("identity"));
  const auto type = current_field_update_detail::exactInteger(
      object.value(QStringLiteral("typeId")));
  const auto readOnly = object.value(QStringLiteral("readOnly"));
  if (status != QStringLiteral("available") || object.size() != 6 ||
      !identityValue.isString() ||
      !current_field_update_detail::canonicalIdentity(identityValue.toString()) ||
      !type || *type < 0 || !readOnly.isBool())
    return fail(QStringLiteral("Malformed Writer current-field state"));
  if (error)
    error->clear();
  return KitCurrentFieldState{
      *view, identityValue.toString(), *type, readOnly.toBool(),
      *type == WriterReferenceFieldTypeId && !readOnly.toBool()};
}

inline std::optional<KitCurrentFieldUpdateReceipt>
parseKitCurrentFieldUpdateReceipt(const QByteArray &bytes, int expectedView,
                                  const QString &expectedIdentity,
                                  QString *error = nullptr) {
  const auto fail = [&](const QString &reason)
      -> std::optional<KitCurrentFieldUpdateReceipt> {
    if (error)
      *error = reason;
    return std::nullopt;
  };
  if (bytes.isEmpty() || bytes.size() > 8192 || expectedView < 0 ||
      !current_field_update_detail::canonicalIdentity(expectedIdentity))
    return fail(QStringLiteral("Malformed Writer current-field update receipt"));
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(bytes, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return fail(QStringLiteral("Malformed Writer current-field update receipt"));
  const auto object = document.object();
  const auto schema = current_field_update_detail::exactInteger(
      object.value(QStringLiteral("schema")));
  const auto view = current_field_update_detail::exactInteger(
      object.value(QStringLiteral("viewId")));
  const auto statusValue = object.value(QStringLiteral("status"));
  if (!schema || *schema != 1 || !view || *view != expectedView ||
      !statusValue.isString() ||
      !current_field_update_detail::unchangedHistory(
          object.value(QStringLiteral("history")).toObject()) ||
      !current_field_update_detail::unchangedModified(
          object.value(QStringLiteral("modified")).toObject()))
    return fail(QStringLiteral(
        "Writer current-field update changed history or modified state"));

  KitCurrentFieldUpdateReceipt result;
  result.viewId = *view;
  result.nativeStatus = statusValue.toString();
  const auto status = result.nativeStatus;
  if (status == QStringLiteral("applied") ||
      status == QStringLiteral("unchanged")) {
    const auto identity = object.value(QStringLiteral("identity"));
    const auto identityAfter = object.value(QStringLiteral("identityAfter"));
    const auto type = current_field_update_detail::exactInteger(
        object.value(QStringLiteral("typeId")));
    const auto expanded = object.value(QStringLiteral("expandedChanged"));
    if (object.size() != 9 || !identity.isString() ||
        identity.toString() != expectedIdentity || !identityAfter.isString() ||
        identityAfter.toString() != expectedIdentity || !type ||
        *type != WriterReferenceFieldTypeId || !expanded.isBool() ||
        (status == QStringLiteral("applied")) != expanded.toBool())
      return fail(QStringLiteral(
          "Writer current-field update identity receipt mismatch"));
    result.expandedChanged = expanded.toBool();
    result.status = status == QStringLiteral("applied")
                        ? KitCurrentFieldUpdateStatus::Applied
                        : KitCurrentFieldUpdateStatus::Unchanged;
  } else if (status == QStringLiteral("invalid") ||
             status == QStringLiteral("none") ||
             status == QStringLiteral("readonly") ||
             status == QStringLiteral("stale") ||
             status == QStringLiteral("unavailable") ||
             status == QStringLiteral("unsupported-type")) {
    result.status = KitCurrentFieldUpdateStatus::Rejected;
  } else if (status == QStringLiteral("identity-changed") ||
             status == QStringLiteral("history-mismatch")) {
    result.status = KitCurrentFieldUpdateStatus::Unsafe;
  } else {
    return fail(QStringLiteral("Unknown Writer current-field update status"));
  }
  if (error)
    error->clear();
  return result;
}

} // namespace lm
