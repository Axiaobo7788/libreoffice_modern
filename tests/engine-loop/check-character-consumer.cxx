#include "KitCharacterState.h"

#include <QCoreApplication>
#include <QJsonDocument>

#include <cstdlib>

namespace {

void require(bool condition) {
  if (!condition)
    std::abort();
}

QByteArray uniformState() {
  return R"({"schema":1,"viewId":7,"fontName":{"state":"uniform","value":"Liberation Serif"},"fontHeightTwips":{"state":"uniform","value":240},"fontWeight":{"state":"uniform","value":100,"bold":false},"fontPosture":{"state":"uniform","value":0,"italic":false}})";
}

} // namespace

int main(int argc, char **argv) {
  QCoreApplication app(argc, argv);
  QString error;
  const auto uniform = lm::KitCharacterState::fromJson(uniformState(), 7, &error);
  require(uniform && error.isEmpty());
  require(uniform->fontName.value == QStringLiteral("Liberation Serif"));
  require(uniform->fontHeightTwips.value == 240);
  require(uniform->bold.value == false && uniform->italic.value == false);
  require(lm::KitCharacterState::fromPayload(uniform->payload(), &error) == uniform);

  const auto mixed = lm::KitCharacterState::fromJson(
      R"({"schema":1,"viewId":7,"fontName":{"state":"mixed"},"fontHeightTwips":{"state":"mixed"},"fontWeight":{"state":"mixed"},"fontPosture":{"state":"mixed"}})",
      7, &error);
  require(mixed && error.isEmpty());
  require(mixed->fontName.state == lm::CharacterValueState::Mixed &&
          !mixed->fontName.value && !mixed->fontHeightTwips.value &&
          !mixed->bold.value && !mixed->italic.value);
  require(lm::KitCharacterState::fromPayload(mixed->payload(), &error) == mixed);

  const auto unavailable = lm::KitCharacterState::fromJson(
      R"({"schema":1,"viewId":7,"fontName":{"state":"unavailable"},"fontHeightTwips":{"state":"unavailable"},"fontWeight":{"state":"unavailable"},"fontPosture":{"state":"unavailable"}})",
      7, &error);
  require(unavailable && error.isEmpty());
  require(unavailable->fontName.state == lm::CharacterValueState::Unavailable);

  require(!lm::KitCharacterState::fromJson(uniformState(), 8, &error));
  require(error.contains(QStringLiteral("identity")));
  auto malformed = QJsonDocument::fromJson(uniformState()).object();
  malformed.insert(QStringLiteral("extra"), true);
  require(!lm::KitCharacterState::fromJson(
      QJsonDocument(malformed).toJson(QJsonDocument::Compact), 7, &error));
  malformed.remove(QStringLiteral("extra"));
  auto field = malformed.value(QStringLiteral("fontWeight")).toObject();
  field.remove(QStringLiteral("bold"));
  malformed.insert(QStringLiteral("fontWeight"), field);
  require(!lm::KitCharacterState::fromJson(
      QJsonDocument(malformed).toJson(QJsonDocument::Compact), 7, &error));

  auto payload = uniform->payload();
  payload[QStringLiteral("viewId")] = QStringLiteral("7");
  require(!lm::KitCharacterState::fromPayload(payload, &error));
  payload = uniform->payload();
  auto name = payload.value(QStringLiteral("fontName")).toMap();
  name[QStringLiteral("state")] = QStringLiteral("mixed");
  payload[QStringLiteral("fontName")] = name;
  require(!lm::KitCharacterState::fromPayload(payload, &error));
  return 0;
}
