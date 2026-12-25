#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QVariantMap>

#include <optional>
#include <type_traits>

namespace lm {

enum class CharacterValueState { Uniform, Mixed, Unavailable };

template <typename T> struct CharacterValue {
  CharacterValueState state = CharacterValueState::Unavailable;
  std::optional<T> value;

  bool operator==(const CharacterValue &) const = default;
};

struct KitCharacterState {
  int viewId = -1;
  CharacterValue<QString> fontName;
  CharacterValue<int> fontHeightTwips;
  CharacterValue<bool> bold;
  CharacterValue<bool> italic;

  bool operator==(const KitCharacterState &) const = default;

  QVariantMap payload() const;
  static std::optional<KitCharacterState>
  fromJson(const QByteArray &bytes, int expectedView, QString *error = nullptr);
  static std::optional<KitCharacterState>
  fromPayload(const QVariantMap &payload, QString *error = nullptr);
};

namespace character_state_detail {

inline bool safeText(const QString &value) {
  if (value.isEmpty() || value.size() > 256)
    return false;
  for (const auto character : value) {
    const auto category = character.category();
    if (category == QChar::Other_Control ||
        category == QChar::Other_Surrogate)
      return false;
  }
  return true;
}

inline std::optional<CharacterValueState> state(const QString &value) {
  if (value == QStringLiteral("uniform"))
    return CharacterValueState::Uniform;
  if (value == QStringLiteral("mixed"))
    return CharacterValueState::Mixed;
  if (value == QStringLiteral("unavailable"))
    return CharacterValueState::Unavailable;
  return std::nullopt;
}

inline QString stateName(CharacterValueState value) {
  switch (value) {
  case CharacterValueState::Uniform:
    return QStringLiteral("uniform");
  case CharacterValueState::Mixed:
    return QStringLiteral("mixed");
  case CharacterValueState::Unavailable:
    return QStringLiteral("unavailable");
  }
  return {};
}

template <typename T>
QVariantMap payloadField(const CharacterValue<T> &field) {
  QVariantMap result{{QStringLiteral("state"), stateName(field.state)}};
  if (field.state == CharacterValueState::Uniform && field.value)
    result.insert(QStringLiteral("value"), QVariant::fromValue(*field.value));
  return result;
}

inline std::optional<CharacterValue<QString>>
stringField(const QJsonValue &source) {
  if (!source.isObject())
    return std::nullopt;
  const auto object = source.toObject();
  const auto parsedState = state(object.value(QStringLiteral("state")).toString());
  if (!parsedState)
    return std::nullopt;
  const bool uniform = *parsedState == CharacterValueState::Uniform;
  if (object.size() != (uniform ? 2 : 1))
    return std::nullopt;
  if (!uniform)
    return CharacterValue<QString>{*parsedState, std::nullopt};
  const auto value = object.value(QStringLiteral("value"));
  if (!value.isString() || !safeText(value.toString()))
    return std::nullopt;
  return CharacterValue<QString>{*parsedState, value.toString()};
}

inline std::optional<CharacterValue<int>>
integerField(const QJsonValue &source, int minimum, int maximum) {
  if (!source.isObject())
    return std::nullopt;
  const auto object = source.toObject();
  const auto parsedState = state(object.value(QStringLiteral("state")).toString());
  if (!parsedState)
    return std::nullopt;
  const bool uniform = *parsedState == CharacterValueState::Uniform;
  if (object.size() != (uniform ? 2 : 1))
    return std::nullopt;
  if (!uniform)
    return CharacterValue<int>{*parsedState, std::nullopt};
  const auto value = object.value(QStringLiteral("value"));
  if (!value.isDouble() || value.toDouble() != value.toInt() ||
      value.toInt() < minimum || value.toInt() > maximum)
    return std::nullopt;
  return CharacterValue<int>{*parsedState, value.toInt()};
}

inline std::optional<CharacterValue<bool>>
activeField(const QJsonValue &source, QStringView activeKey) {
  if (!source.isObject())
    return std::nullopt;
  const auto object = source.toObject();
  const auto parsedState = state(object.value(QStringLiteral("state")).toString());
  if (!parsedState)
    return std::nullopt;
  const bool uniform = *parsedState == CharacterValueState::Uniform;
  if (object.size() != (uniform ? 3 : 1))
    return std::nullopt;
  if (!uniform)
    return CharacterValue<bool>{*parsedState, std::nullopt};
  const auto nativeValue = object.value(QStringLiteral("value"));
  const auto active = object.value(activeKey.toString());
  if (!nativeValue.isDouble() || nativeValue.toDouble() != nativeValue.toInt() ||
      nativeValue.toInt() < 0 || nativeValue.toInt() > 65535 ||
      !active.isBool())
    return std::nullopt;
  return CharacterValue<bool>{*parsedState, active.toBool()};
}

template <typename T>
std::optional<CharacterValue<T>> payloadField(const QVariant &source) {
  if (source.metaType().id() != QMetaType::QVariantMap)
    return std::nullopt;
  const auto map = source.toMap();
  if (map.value(QStringLiteral("state")).metaType().id() != QMetaType::QString)
    return std::nullopt;
  const auto parsedState = state(map.value(QStringLiteral("state")).toString());
  if (!parsedState)
    return std::nullopt;
  const bool uniform = *parsedState == CharacterValueState::Uniform;
  if (map.size() != (uniform ? 2 : 1))
    return std::nullopt;
  if (!uniform)
    return CharacterValue<T>{*parsedState, std::nullopt};
  const auto value = map.value(QStringLiteral("value"));
  if (value.metaType() != QMetaType::fromType<T>())
    return std::nullopt;
  if constexpr (std::is_same_v<T, QString>) {
    if (!safeText(value.toString()))
      return std::nullopt;
  } else if constexpr (std::is_same_v<T, int>) {
    if (value.toInt() < 1 || value.toInt() > 200000)
      return std::nullopt;
  }
  return CharacterValue<T>{*parsedState, value.value<T>()};
}

} // namespace character_state_detail

inline QVariantMap KitCharacterState::payload() const {
  using character_state_detail::payloadField;
  return {{QStringLiteral("schema"), 1},
          {QStringLiteral("viewId"), viewId},
          {QStringLiteral("fontName"), payloadField(fontName)},
          {QStringLiteral("fontHeightTwips"), payloadField(fontHeightTwips)},
          {QStringLiteral("bold"), payloadField(bold)},
          {QStringLiteral("italic"), payloadField(italic)}};
}

inline std::optional<KitCharacterState>
KitCharacterState::fromJson(const QByteArray &bytes, int expectedView,
                            QString *error) {
  const auto fail = [&](const QString &reason)
      -> std::optional<KitCharacterState> {
    if (error)
      *error = reason;
    return std::nullopt;
  };
  QJsonParseError parseError;
  const auto document = QJsonDocument::fromJson(bytes, &parseError);
  if (parseError.error != QJsonParseError::NoError || !document.isObject())
    return fail(QStringLiteral("Malformed Writer character-state JSON"));
  const auto object = document.object();
  const auto schema = object.value(QStringLiteral("schema"));
  const auto view = object.value(QStringLiteral("viewId"));
  if (object.size() != 6 || !schema.isDouble() || schema.toInt() != 1 ||
      schema.toDouble() != 1 || !view.isDouble() ||
      view.toDouble() != view.toInt() || view.toInt() < 0 ||
      view.toInt() != expectedView)
    return fail(QStringLiteral("Writer character-state identity mismatch"));
  const auto name = character_state_detail::stringField(
      object.value(QStringLiteral("fontName")));
  const auto height = character_state_detail::integerField(
      object.value(QStringLiteral("fontHeightTwips")), 1, 200000);
  const auto bold = character_state_detail::activeField(
      object.value(QStringLiteral("fontWeight")), u"bold");
  const auto italic = character_state_detail::activeField(
      object.value(QStringLiteral("fontPosture")), u"italic");
  if (!name || !height || !bold || !italic)
    return fail(QStringLiteral("Malformed Writer character-state field"));
  if (error)
    error->clear();
  return KitCharacterState{view.toInt(), *name, *height, *bold, *italic};
}

inline std::optional<KitCharacterState>
KitCharacterState::fromPayload(const QVariantMap &payload, QString *error) {
  const auto fail = [&](const QString &reason)
      -> std::optional<KitCharacterState> {
    if (error)
      *error = reason;
    return std::nullopt;
  };
  if (payload.size() != 6 ||
      payload.value(QStringLiteral("schema")).metaType().id() != QMetaType::Int ||
      payload.value(QStringLiteral("schema")).toInt() != 1 ||
      payload.value(QStringLiteral("viewId")).metaType().id() != QMetaType::Int ||
      payload.value(QStringLiteral("viewId")).toInt() < 0)
    return fail(QStringLiteral("Malformed Writer character-state payload"));
  const auto name = character_state_detail::payloadField<QString>(
      payload.value(QStringLiteral("fontName")));
  const auto height = character_state_detail::payloadField<int>(
      payload.value(QStringLiteral("fontHeightTwips")));
  const auto bold = character_state_detail::payloadField<bool>(
      payload.value(QStringLiteral("bold")));
  const auto italic = character_state_detail::payloadField<bool>(
      payload.value(QStringLiteral("italic")));
  if (!name || !height || !bold || !italic)
    return fail(QStringLiteral("Malformed Writer character-state payload field"));
  if (error)
    error->clear();
  return KitCharacterState{payload.value(QStringLiteral("viewId")).toInt(),
                           *name, *height, *bold, *italic};
}

} // namespace lm
