#pragma once

#include "KitCharacterState.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>
#include <QtMath>
#include <QVariantMap>

#include <limits>
#include <optional>

namespace lm {

enum class KitCharacterTransactionStatus {
  Applied,
  Unchanged,
  ReadOnly,
  Rejected,
};

struct KitCharacterTransactionReceipt {
  int viewId = -1;
  KitCharacterTransactionStatus status =
      KitCharacterTransactionStatus::Rejected;
  std::optional<KitCharacterState> readback;
  QString nativeStatus;
  int undoBefore = -1;
  int undoAfter = -1;
  int redoBefore = -1;
  int redoAfter = -1;
};

namespace character_transaction_detail {

inline bool safeText(const QString &value) {
  return character_state_detail::safeText(value);
}

inline QString pointText(int twips) {
  QString value = QString::number(twips / 20.0, 'f', 2);
  while (value.endsWith(QLatin1Char('0')))
    value.chop(1);
  if (value.endsWith(QLatin1Char('.')))
    value.chop(1);
  return value + QStringLiteral(" pt");
}

inline std::optional<int> pointTwips(const QString &value) {
  static const QRegularExpression expression(
      QStringLiteral(R"(\A([0-9]{1,3}(?:\.[0-9]{1,2})?) pt\z)"));
  const auto match = expression.match(value);
  if (!match.hasMatch())
    return std::nullopt;
  bool ok = false;
  const double points = match.captured(1).toDouble(&ok);
  const int twips = qRound(points * 20.0);
  if (!ok || twips < 40 || twips > 19998 ||
      qAbs(points * 20.0 - twips) > 0.0001)
    return std::nullopt;
  return twips;
}

inline QStringList fontSizes() {
  return {QStringLiteral("6 pt"),   QStringLiteral("7 pt"),
          QStringLiteral("8 pt"),   QStringLiteral("9 pt"),
          QStringLiteral("10 pt"),  QStringLiteral("10.5 pt"),
          QStringLiteral("11 pt"),  QStringLiteral("12 pt"),
          QStringLiteral("13 pt"),  QStringLiteral("14 pt"),
          QStringLiteral("15 pt"),  QStringLiteral("16 pt"),
          QStringLiteral("18 pt"),  QStringLiteral("20 pt"),
          QStringLiteral("21 pt"),  QStringLiteral("22 pt"),
          QStringLiteral("24 pt"),  QStringLiteral("26 pt"),
          QStringLiteral("28 pt"),  QStringLiteral("32 pt"),
          QStringLiteral("36 pt"),  QStringLiteral("40 pt"),
          QStringLiteral("42 pt"),  QStringLiteral("44 pt"),
          QStringLiteral("48 pt"),  QStringLiteral("54 pt"),
          QStringLiteral("60 pt"),  QStringLiteral("66 pt"),
          QStringLiteral("72 pt"),  QStringLiteral("80 pt"),
          QStringLiteral("88 pt"),  QStringLiteral("96 pt")};
}

inline QStringList fontStyles() {
  // Stable machine identities. QML owns their translated presentation.
  return {QStringLiteral("regular"), QStringLiteral("bold"),
          QStringLiteral("italic"), QStringLiteral("bold-italic")};
}

inline bool uniqueSafeList(const QStringList &values, int maximum) {
  if (values.isEmpty() || values.size() > maximum)
    return false;
  QSet<QString> unique;
  for (const auto &value : values) {
    if (!safeText(value) || unique.contains(value))
      return false;
    unique.insert(value);
  }
  return true;
}

inline std::optional<CharacterValue<bool>> receiptActiveField(
    const QJsonValue &source, QStringView activeKey) {
  if (!source.isObject())
    return std::nullopt;
  const auto object = source.toObject();
  const auto parsedState =
      character_state_detail::state(object.value(QStringLiteral("state")).toString());
  if (!parsedState)
    return std::nullopt;
  const bool uniform = *parsedState == CharacterValueState::Uniform;
  if (object.size() != (uniform ? 2 : 1))
    return std::nullopt;
  if (!uniform)
    return CharacterValue<bool>{*parsedState, std::nullopt};
  const auto active = object.value(activeKey.toString());
  if (!active.isBool())
    return std::nullopt;
  return CharacterValue<bool>{*parsedState, active.toBool()};
}

} // namespace character_transaction_detail

inline QVariantMap kitCharacterBasicData(const KitCharacterState &state,
                                          QStringList fontNames,
                                          QString *error = nullptr) {
  const auto fail = [&](const QString &reason) {
    if (error)
      *error = reason;
    return QVariantMap();
  };
  using ValueState = CharacterValueState;
  if (state.viewId < 0 ||
      state.fontName.state == ValueState::Unavailable ||
      state.fontHeightTwips.state == ValueState::Unavailable ||
      state.bold.state == ValueState::Unavailable ||
      state.italic.state == ValueState::Unavailable ||
      !character_transaction_detail::uniqueSafeList(fontNames, 8192))
    return fail(QStringLiteral("Writer character transaction state is unavailable"));

  QString fontName;
  int fontNameIndex = -1;
  if (state.fontName.state == ValueState::Uniform && state.fontName.value) {
    fontName = *state.fontName.value;
    if (!character_transaction_detail::safeText(fontName))
      return fail(QStringLiteral("Writer returned an invalid font identity"));
    fontNameIndex = fontNames.indexOf(fontName);
    if (fontNameIndex < 0) {
      fontNames.prepend(fontName);
      fontNameIndex = 0;
    }
  }

  QString fontSize;
  int fontSizeIndex = -1;
  const auto sizes = character_transaction_detail::fontSizes();
  if (state.fontHeightTwips.state == ValueState::Uniform &&
      state.fontHeightTwips.value) {
    if (*state.fontHeightTwips.value < 40 ||
        *state.fontHeightTwips.value > 19998)
      return fail(QStringLiteral("Writer returned an invalid font size"));
    fontSize = character_transaction_detail::pointText(
        *state.fontHeightTwips.value);
    fontSizeIndex = sizes.indexOf(fontSize);
  }

  QString fontStyle;
  int fontStyleIndex = -1;
  if (state.bold.state == ValueState::Uniform && state.bold.value &&
      state.italic.state == ValueState::Uniform && state.italic.value) {
    fontStyleIndex = (*state.bold.value ? 1 : 0) |
                     (*state.italic.value ? 2 : 0);
    fontStyle = character_transaction_detail::fontStyles().at(fontStyleIndex);
  }

  QVariantMap result{{QStringLiteral("basicMode"), true},
                     {QStringLiteral("viewId"), state.viewId},
                     {QStringLiteral("fontName"), fontName},
                     {QStringLiteral("fontNames"), fontNames},
                     {QStringLiteral("fontNameIndex"), fontNameIndex},
                     {QStringLiteral("fontStyle"), fontStyle},
                     {QStringLiteral("fontStyles"),
                      character_transaction_detail::fontStyles()},
                     {QStringLiteral("fontStyleIndex"), fontStyleIndex},
                     {QStringLiteral("fontSize"), fontSize},
                     {QStringLiteral("fontSizes"), sizes},
                     {QStringLiteral("fontSizeIndex"), fontSizeIndex}};
  if (error)
    error->clear();
  return result;
}

inline bool characterFormatBasicDataValid(const QVariantMap &data) {
  if (data.size() != 11 ||
      data.value(QStringLiteral("basicMode")).metaType().id() !=
          QMetaType::Bool ||
      !data.value(QStringLiteral("basicMode")).toBool() ||
      data.value(QStringLiteral("viewId")).metaType().id() != QMetaType::Int ||
      data.value(QStringLiteral("viewId")).toInt() < 0 ||
      data.value(QStringLiteral("fontName")).metaType().id() !=
          QMetaType::QString ||
      data.value(QStringLiteral("fontNames")).metaType().id() !=
          QMetaType::QStringList ||
      data.value(QStringLiteral("fontNameIndex")).metaType().id() !=
          QMetaType::Int ||
      data.value(QStringLiteral("fontStyle")).metaType().id() !=
          QMetaType::QString ||
      data.value(QStringLiteral("fontStyles")).metaType().id() !=
          QMetaType::QStringList ||
      data.value(QStringLiteral("fontStyleIndex")).metaType().id() !=
          QMetaType::Int ||
      data.value(QStringLiteral("fontSize")).metaType().id() !=
          QMetaType::QString ||
      data.value(QStringLiteral("fontSizes")).metaType().id() !=
          QMetaType::QStringList ||
      data.value(QStringLiteral("fontSizeIndex")).metaType().id() !=
          QMetaType::Int)
    return false;
  const auto names = data.value(QStringLiteral("fontNames")).toStringList();
  const auto styles = data.value(QStringLiteral("fontStyles")).toStringList();
  const auto sizes = data.value(QStringLiteral("fontSizes")).toStringList();
  if (!character_transaction_detail::uniqueSafeList(names, 8192) ||
      styles != character_transaction_detail::fontStyles() ||
      sizes != character_transaction_detail::fontSizes())
    return false;
  const auto validField = [&](QStringView valueKey, QStringView listKey,
                              QStringView indexKey, bool allowUnlisted) {
    const auto value = data.value(valueKey.toString()).toString();
    const auto values = data.value(listKey.toString()).toStringList();
    const int index = data.value(indexKey.toString()).toInt();
    if (index < -1 || index >= values.size() ||
        (!value.isEmpty() && !character_transaction_detail::safeText(value)))
      return false;
    if (index >= 0)
      return value == values.at(index);
    return value.isEmpty() || (allowUnlisted &&
        character_transaction_detail::pointTwips(value).has_value());
  };
  return validField(u"fontName", u"fontNames", u"fontNameIndex", false) &&
         validField(u"fontStyle", u"fontStyles", u"fontStyleIndex", false) &&
         validField(u"fontSize", u"fontSizes", u"fontSizeIndex", true);
}

inline bool characterFormatBasicCataloguesEqual(const QVariantMap &left,
                                                const QVariantMap &right) {
  return characterFormatBasicDataValid(left) &&
         characterFormatBasicDataValid(right) &&
         left.value(QStringLiteral("viewId")) ==
             right.value(QStringLiteral("viewId")) &&
         left.value(QStringLiteral("fontNames")) ==
             right.value(QStringLiteral("fontNames")) &&
         left.value(QStringLiteral("fontStyles")) ==
             right.value(QStringLiteral("fontStyles")) &&
         left.value(QStringLiteral("fontSizes")) ==
             right.value(QStringLiteral("fontSizes"));
}

inline bool characterFormatBasicValuesEqual(const QVariantMap &left,
                                            const QVariantMap &right) {
  if (!characterFormatBasicCataloguesEqual(left, right))
    return false;
  for (const auto *key : {"fontName", "fontStyle", "fontSize"})
    if (left.value(QString::fromLatin1(key)) !=
        right.value(QString::fromLatin1(key)))
      return false;
  return true;
}

inline std::optional<KitCharacterTransactionReceipt>
parseKitCharacterTransactionReceipt(const QByteArray &bytes, int expectedView,
                                    QString *error = nullptr) {
  const auto fail = [&](const QString &reason)
      -> std::optional<KitCharacterTransactionReceipt> {
    if (error)
      *error = reason;
    return std::nullopt;
  };
  if (bytes.isEmpty() || bytes.size() > 8192)
    return fail(QStringLiteral("Malformed Writer character transaction receipt"));
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(bytes, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return fail(QStringLiteral("Malformed Writer character transaction receipt"));
  const auto object = document.object();
  const auto schema = object.value(QStringLiteral("schema"));
  const auto view = object.value(QStringLiteral("viewId"));
  const auto status = object.value(QStringLiteral("status"));
  if (!schema.isDouble() || schema.toDouble() != 2 ||
      !view.isDouble() || view.toDouble() != view.toInt() ||
      view.toInt() != expectedView || !status.isString())
    return fail(QStringLiteral("Writer character transaction identity mismatch"));

  const auto historyValue = object.value(QStringLiteral("history"));
  if (!historyValue.isObject())
    return fail(QStringLiteral("Writer character transaction history is missing"));
  const auto history = historyValue.toObject();
  if (history.size() != 4)
    return fail(QStringLiteral("Malformed Writer character transaction history"));
  const auto historyCount = [&](QStringView name) -> std::optional<int> {
    const auto value = history.value(name.toString());
    if (!value.isDouble() || value.toDouble() != value.toInt() ||
        value.toDouble() < 0 ||
        value.toDouble() > std::numeric_limits<int>::max())
      return std::nullopt;
    return value.toInt();
  };
  const auto undoBefore = historyCount(u"undoBefore");
  const auto undoAfter = historyCount(u"undoAfter");
  const auto redoBefore = historyCount(u"redoBefore");
  const auto redoAfter = historyCount(u"redoAfter");
  if (!undoBefore || !undoAfter || !redoBefore || !redoAfter)
    return fail(QStringLiteral("Malformed Writer character transaction history"));

  KitCharacterTransactionReceipt result;
  result.viewId = view.toInt();
  result.nativeStatus = status.toString();
  result.undoBefore = *undoBefore;
  result.undoAfter = *undoAfter;
  result.redoBefore = *redoBefore;
  result.redoAfter = *redoAfter;
  if (!character_transaction_detail::safeText(result.nativeStatus))
    return fail(QStringLiteral("Malformed Writer character transaction status"));
  const bool unchanged = result.nativeStatus == QStringLiteral("unchanged");
  const bool readOnly = result.nativeStatus == QStringLiteral("readonly");
  const bool invalid = result.nativeStatus == QStringLiteral("invalid");
  const bool contextChanged =
      result.nativeStatus == QStringLiteral("context-changed");
  const bool applied = result.nativeStatus == QStringLiteral("applied");
  const bool readbackMismatch =
      result.nativeStatus == QStringLiteral("readback-mismatch");
  if (!unchanged && !readOnly && !invalid && !contextChanged && !applied &&
      !readbackMismatch)
    return fail(QStringLiteral("Unknown Writer character transaction status"));

  if (unchanged || readOnly || invalid) {
    if (object.size() != 4 || result.undoAfter != result.undoBefore ||
        result.redoAfter != result.redoBefore)
      return fail(QStringLiteral("Malformed Writer character transaction status"));
    result.status = unchanged
        ? KitCharacterTransactionStatus::Unchanged
        : (readOnly ? KitCharacterTransactionStatus::ReadOnly
                    : KitCharacterTransactionStatus::Rejected);
    if (error)
      error->clear();
    return result;
  }
  if (contextChanged) {
    if (object.size() != 4)
      return fail(QStringLiteral("Malformed Writer character transaction status"));
    result.status = KitCharacterTransactionStatus::Rejected;
    if (error)
      error->clear();
    return result;
  }
  if (object.size() != 8)
    return fail(QStringLiteral("Malformed Writer character transaction readback"));
  const auto name = character_state_detail::stringField(
      object.value(QStringLiteral("fontName")));
  const auto height = character_state_detail::integerField(
      object.value(QStringLiteral("fontHeightTwips")), 40, 19998);
  const auto bold = character_transaction_detail::receiptActiveField(
      object.value(QStringLiteral("fontWeight")), u"bold");
  const auto italic = character_transaction_detail::receiptActiveField(
      object.value(QStringLiteral("fontPosture")), u"italic");
  if (!name || !height || !bold || !italic)
    return fail(QStringLiteral("Malformed Writer character transaction field"));
  result.status = applied
      ? KitCharacterTransactionStatus::Applied
      : KitCharacterTransactionStatus::Rejected;
  if (result.undoBefore == std::numeric_limits<int>::max() ||
      result.undoAfter != result.undoBefore + 1 || result.redoAfter != 0)
    return fail(QStringLiteral("Writer character transaction history mismatch"));
  result.readback = KitCharacterState{result.viewId, *name, *height, *bold,
                                      *italic};
  if (error)
    error->clear();
  return result;
}

} // namespace lm
