#include "TableLayoutState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtMath>

namespace lm {
namespace {

QJsonObject tableControl(const QJsonValue &value, const QString &id) {
  if (value.isObject()) {
    const auto object = value.toObject();
    if (object.value("id") == id)
      return object;
    for (const auto &child : object)
      if (const auto match = tableControl(child, id); !match.isEmpty())
        return match;
  } else if (value.isArray()) {
    for (const auto &child : value.toArray())
      if (const auto match = tableControl(child, id); !match.isEmpty())
        return match;
  }
  return {};
}

QString formattedWidth(int widthHundredths) {
  return QStringLiteral("%1\u2033").arg(widthHundredths / 100.0, 0, 'f', 2);
}

QByteArray action(const QString &id, const QString &type,
                  const QString &command, const QString &data) {
  return QJsonDocument(QJsonObject{{"id", id}, {"type", type},
                                  {"cmd", command}, {"data", data}})
      .toJson(QJsonDocument::Compact);
}

bool validTableName(const QString &name) {
  if (name.trimmed().isEmpty() || name.size() > 256)
    return false;
  for (const auto character : name)
    if (character.category() == QChar::Other_Control)
      return false;
  return true;
}

bool supportedRadio(const QJsonObject &radio) {
  return radio.value("type") == "radiobutton" &&
      radio.value("enabled") == true && radio.value("visible") != false &&
      radio.value("checked").isBool();
}

} // namespace

QVariantMap TableLayoutSnapshot::payload() const {
  return {{"tableName", tableName},
          {"alignment", static_cast<int>(alignment)},
          {"widthHundredths", widthHundredths},
          {"minimumWidth", minimumWidth},
          {"maximumWidth", maximumWidth}};
}

std::optional<TableLayoutSnapshot>
TableLayoutSnapshot::fromPayload(const QVariantMap &map) {
  if (map.size() != 5 ||
      map.value("tableName").metaType().id() != QMetaType::QString)
    return std::nullopt;
  for (const auto key : {"alignment", "widthHundredths", "minimumWidth",
                         "maximumWidth"})
    if (map.value(QString::fromLatin1(key)).metaType().id() != QMetaType::Int)
      return std::nullopt;
  const auto name = map.value("tableName").toString();
  const int mode = map.value("alignment").toInt();
  const int width = map.value("widthHundredths").toInt();
  const int minimum = map.value("minimumWidth").toInt();
  const int maximum = map.value("maximumWidth").toInt();
  if (!validTableName(name) ||
      (mode != static_cast<int>(TableHorizontalAlignment::Automatic) &&
       mode != static_cast<int>(TableHorizontalAlignment::Center)) ||
      minimum <= 0 || maximum > 10000 || width < minimum || width > maximum)
    return std::nullopt;
  return TableLayoutSnapshot{name, static_cast<TableHorizontalAlignment>(mode),
                            width, minimum, maximum};
}

std::optional<TableLayoutSnapshot>
tableLayoutSnapshot(const QJsonObject &dialog) {
  if (dialog.value("dialogid") != "TablePropertiesDialog" ||
      dialog.value("jsontype") != "dialog" ||
      dialog.value("type") != "dialog" ||
      !dialog.value("id").toVariant().toULongLong())
    return std::nullopt;
  const auto tabControl = tableControl(dialog, "tabcontrol");
  const auto tabs = tabControl.value("tabs").toArray();
  if (tabs.size() != 5 || tabs.first().toObject().value("id") != 1 ||
      tabs.first().toObject().value("name") != "table")
    return std::nullopt;
  const auto page = tableControl(dialog, "FormatTablePage");
  const auto name = tableControl(page, "name");
  const auto tableName = name.value("text").toString();
  const auto automatic = tableControl(page, "full");
  const auto center = tableControl(page, "center");
  const auto relative = tableControl(page, "relwidth");
  const auto width = tableControl(page, "widthmf");
  if (name.value("type") != "edit" || name.value("enabled") != true ||
      !validTableName(tableName) ||
      !supportedRadio(automatic) || !supportedRadio(center) ||
      automatic.value("checked") == center.value("checked") ||
      relative.value("type") != "checkbox" || relative.value("checked") != false ||
      width.value("type") != "formattedfield" ||
      width.value("enabled") != center.value("checked") ||
      !width.value("min").isDouble() || !width.value("max").isDouble() ||
      !width.value("value").isDouble())
    return std::nullopt;
  const double low = width.value("min").toDouble();
  const double high = width.value("max").toDouble();
  const double value = width.value("value").toDouble();
  if (!qIsFinite(low) || !qIsFinite(high) || !qIsFinite(value) ||
      low < 0.01 || high > 100 || value < low || value > high)
    return std::nullopt;
  const int hundredths = qRound(value * 100);
  if (width.value("text") != formattedWidth(hundredths))
    return std::nullopt;
  return TableLayoutSnapshot{
      tableName,
      center.value("checked").toBool() ? TableHorizontalAlignment::Center
                                       : TableHorizontalAlignment::Automatic,
      hundredths, qRound(low * 100), qRound(high * 100)};
}

QList<QByteArray> tableLayoutActions(const TableLayoutSnapshot &current,
                                     TableHorizontalAlignment alignment,
                                     int widthHundredths) {
  const auto selectTable = action("tabcontrol", "tabcontrol", "selecttab", "0");
  if (alignment == TableHorizontalAlignment::Automatic) {
    if (widthHundredths != 0 ||
        current.alignment == TableHorizontalAlignment::Automatic)
      return {};
    return {selectTable, action("full", "radiobutton", "change", "true")};
  }
  if (alignment != TableHorizontalAlignment::Center ||
      widthHundredths < current.minimumWidth ||
      widthHundredths > current.maximumWidth ||
      (current.alignment == TableHorizontalAlignment::Center &&
       widthHundredths == current.widthHundredths))
    return {};
  QList<QByteArray> actions{selectTable};
  if (current.alignment != TableHorizontalAlignment::Center)
    actions.append(action("center", "radiobutton", "change", "true"));
  actions.append(action("widthmf", "spinfield", "change",
                        formattedWidth(widthHundredths)));
  return actions;
}

bool confirmsTableLayout(const TableLayoutSnapshot &before,
                         const TableLayoutSnapshot &actual,
                         TableHorizontalAlignment alignment,
                         int widthHundredths) {
  return actual.tableName == before.tableName && actual.alignment == alignment &&
      (alignment == TableHorizontalAlignment::Automatic
           ? widthHundredths == 0 : actual.widthHundredths == widthHundredths);
}

bool tableLayoutReplyValid(const QVariantMap &payload, bool update) {
  const auto id = payload.value(update ? "intent" : "ticket");
  const auto generation = payload.value("generation");
  const auto rawData = payload.value("data");
  const auto error = payload.value("error");
  const auto success = payload.value(update ? "updated" : "success");
  const auto started = payload.value(update ? "mutationStarted" : "mutationObserved");
  // worker_main adds the document epoch before serializing every result.
  const auto epoch = payload.value("epoch");
  if (payload.size() != (update ? 8 : 7) ||
      epoch.metaType().id() != QMetaType::ULongLong || !epoch.toULongLong() ||
      id.metaType().id() != QMetaType::ULongLong || !id.toULongLong() ||
      generation.metaType().id() != QMetaType::ULongLong || !generation.toULongLong() ||
      rawData.metaType().id() != QMetaType::QVariantMap ||
      error.metaType().id() != QMetaType::QString || error.toString().size() > 4096 ||
      success.metaType().id() != QMetaType::Bool ||
      started.metaType().id() != QMetaType::Bool)
    return false;
  const auto data = rawData.toMap();
  if (!update)
    return success.toBool()
        ? !started.toBool() && error.toString().isEmpty() &&
              TableLayoutSnapshot::fromPayload(data).has_value()
        : data.isEmpty() && !error.toString().isEmpty();
  const auto unchanged = payload.value("unchanged");
  if (unchanged.metaType().id() != QMetaType::Bool)
    return false;
  if (success.toBool())
    return !unchanged.toBool() && started.toBool() && error.toString().isEmpty() &&
        TableLayoutSnapshot::fromPayload(data).has_value();
  return unchanged.toBool() != started.toBool() &&
      data.isEmpty() && !error.toString().isEmpty();
}

TableLayoutUpdateOutcome classifyTableLayoutUpdate(
    const TableLayoutSnapshot &before, const TableLayoutSnapshot &actual,
    TableHorizontalAlignment alignment, int widthHundredths,
    int undoBefore, int redoBefore, int undoAfter, int redoAfter,
    bool sameCellContext, bool confirmedDialogClose) {
  if (!sameCellContext || !confirmedDialogClose || undoBefore < 0 ||
      redoBefore < 0 || undoAfter < 0 || redoAfter < 0)
    return TableLayoutUpdateOutcome::Unconfirmed;
  if (undoAfter > undoBefore && undoAfter - undoBefore == 1 && redoAfter == 0 &&
      confirmsTableLayout(before, actual, alignment, widthHundredths))
    return TableLayoutUpdateOutcome::Applied;
  if (undoAfter == undoBefore && redoAfter == redoBefore && before == actual)
    return TableLayoutUpdateOutcome::Unchanged;
  return TableLayoutUpdateOutcome::Unconfirmed;
}

} // namespace lm
