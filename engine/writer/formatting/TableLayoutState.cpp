#include "TableLayoutState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QtMath>

namespace lm {
namespace {

constexpr std::array alignmentControls{"full", "center", "left", "right"};

bool knownAlignment(int alignment) {
  return alignment >= 0 && alignment < int(alignmentControls.size());
}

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

std::optional<TableColumnWidths>
nativeTableColumns(const QJsonObject &dialog, int tableWidth) {
  const auto page = tableControl(dialog, "TableColumnPage");
  const auto tab = tableControl(dialog, "tabcontrol").value("tabs").toArray().at(2).toObject();
  if (tab.value("id") != 3 || tab.value("name") != "columns" || page.isEmpty())
    return std::nullopt;
  for (const auto id : {"adaptwidth", "adaptcolumns"}) {
    const auto checkbox = tableControl(page, QString::fromLatin1(id));
    if (checkbox.value("type") != "checkbox" ||
        checkbox.value("checked") != false)
      return std::nullopt;
  }
  for (const auto id : {"back", "next"})
    if (tableControl(page, QString::fromLatin1(id)).value("enabled") != false)
      return std::nullopt;
  for (int i = 3; i <= 6; ++i)
    if (tableControl(page, QStringLiteral("width%1").arg(i)).value("enabled") != false)
      return std::nullopt;
  const auto space = tableControl(page, "space");
  const auto text = space.value("text").toString();
  bool spaceOk = false;
  const double remaining = text.chopped(1).toDouble(&spaceOk);
  if (space.value("type") != "fixedtext" || space.value("enabled") != true ||
      !spaceOk || !qIsFinite(remaining) || remaining < 0.0 || remaining > 100.0 ||
      text != formattedWidth(qRound(remaining * 100)))
    return std::nullopt;
  TableColumnWidths columns{{}, {}, qRound(remaining * 100)};
  for (int i = 0; i < 2; ++i) {
    const auto id = QString::number(i + 1);
    const auto fieldId = QStringLiteral("width") + id;
    const auto field = tableControl(page, fieldId);
    const auto label = tableControl(page, id);
    const double minimum = field.value("min").toDouble(-1);
    const double maximum = field.value("max").toDouble(-1);
    const double width = field.value("value").toDouble(-1);
    if (field.value("type") != "formattedfield" || field.value("enabled") != true ||
        field.value("labelledBy") != id || field.value("visible") == false ||
        label.value("type") != "fixedtext" || label.value("labelFor") != fieldId ||
        label.value("enabled") != true || minimum < 0.01 ||
        maximum != tableWidth / 100.0 || width < minimum || width > maximum)
      return std::nullopt;
    columns.values.at(i) = qRound(width * 100);
    columns.minima.at(i) = qRound(minimum * 100);
    if (field.value("text") != formattedWidth(columns.values.at(i)))
      return std::nullopt;
  }
  return columns.values[0] + columns.values[1] == tableWidth
      ? std::optional(columns) : std::nullopt;
}

} // namespace

std::optional<std::array<int, 2>>
TableColumnWidths::resized(int column, int width) const {
  if (column < 0 || column >= int(values.size()))
    return std::nullopt;
  const int other = 1 - column;
  const int total = values[0] + values[1];
  if (width == values.at(column) || width < minima.at(column) ||
      width > total - minima.at(other))
    return std::nullopt;
  auto result = values;
  result.at(column) = width;
  result.at(other) = total - width;
  return result;
}

QVariantMap TableLayoutSnapshot::payload() const {
  QVariantMap result{{"tableName", tableName},
                     {"alignment", static_cast<int>(alignment)},
                     {"widthHundredths", widthHundredths},
                     {"minimumWidth", minimumWidth},
                     {"maximumWidth", maximumWidth}};
  if (columns)
    result.insert("columns", QVariantMap{
        {"widths", QVariantList{columns->values[0], columns->values[1]}},
        {"minimums", QVariantList{columns->minima[0], columns->minima[1]}},
        {"remainingWidth", columns->remainingWidth}});
  return result;
}

std::optional<TableLayoutSnapshot>
TableLayoutSnapshot::fromPayload(const QVariantMap &map) {
  if (map.size() != 5 + int(map.contains("columns")) ||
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
  if (!validTableName(name) || !knownAlignment(mode) ||
      minimum <= 0 || maximum > 10000 || width < minimum || width > maximum)
    return std::nullopt;
  std::optional<TableColumnWidths> columns;
  if (map.contains("columns")) {
    if (mode == static_cast<int>(TableHorizontalAlignment::Automatic))
      return std::nullopt;
    const auto columnData = map.value("columns");
    const auto data = columnData.toMap();
    const auto widths = data.value("widths");
    const auto minima = data.value("minimums");
    const auto remaining = data.value("remainingWidth");
    if (columnData.metaType().id() != QMetaType::QVariantMap || data.size() != 3 ||
        widths.metaType().id() != QMetaType::QVariantList ||
        minima.metaType().id() != QMetaType::QVariantList ||
        remaining.metaType().id() != QMetaType::Int || remaining.toInt() < 0 ||
        remaining.toInt() > 10000)
      return std::nullopt;
    const auto widthList = widths.toList();
    const auto minList = minima.toList();
    if (widthList.size() != 2 || minList.size() != 2)
      return std::nullopt;
    TableColumnWidths values{{}, {}, remaining.toInt()};
    for (int i = 0; i < 2; ++i) {
      const auto &current = widthList.at(i);
      const auto &limit = minList.at(i);
      if (current.metaType().id() != QMetaType::Int ||
          limit.metaType().id() != QMetaType::Int || limit.toInt() <= 0 ||
          current.toInt() < limit.toInt() || current.toInt() > width)
        return std::nullopt;
      values.values.at(i) = current.toInt();
      values.minima.at(i) = limit.toInt();
    }
    if (values.values[0] + values.values[1] != width)
      return std::nullopt;
    columns = values;
  }
  const auto alignment = static_cast<TableHorizontalAlignment>(mode);
  if (!columns && (alignment == TableHorizontalAlignment::Left ||
                   alignment == TableHorizontalAlignment::Right))
    return std::nullopt;
  return TableLayoutSnapshot{name, alignment, width, minimum, maximum, columns};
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
  std::optional<TableHorizontalAlignment> alignment;
  for (int mode = 0; mode < int(alignmentControls.size()); ++mode) {
    const auto radio = tableControl(page, QString::fromLatin1(alignmentControls.at(mode)));
    if (!supportedRadio(radio))
      return std::nullopt;
    if (radio.value("checked") == true) {
      if (alignment)
        return std::nullopt;
      alignment = static_cast<TableHorizontalAlignment>(mode);
    }
  }
  const auto relative = tableControl(page, "relwidth");
  const auto width = tableControl(page, "widthmf");
  if (name.value("type") != "edit" || name.value("enabled") != true ||
      !validTableName(tableName) || !alignment ||
      relative.value("type") != "checkbox" || relative.value("checked") != false ||
      width.value("type") != "formattedfield" ||
      width.value("enabled") != (*alignment != TableHorizontalAlignment::Automatic) ||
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
  const auto columns = *alignment == TableHorizontalAlignment::Automatic
      ? std::nullopt : nativeTableColumns(dialog, hundredths);
  if (!columns && (*alignment == TableHorizontalAlignment::Left ||
                   *alignment == TableHorizontalAlignment::Right))
    return std::nullopt;
  return TableLayoutSnapshot{
      tableName, *alignment, hundredths, qRound(low * 100), qRound(high * 100), columns};
}

QList<QByteArray> tableLayoutActions(const TableLayoutSnapshot &current,
                                     TableHorizontalAlignment alignment,
                                     int widthHundredths, int column) {
  if (column != -1) {
    if (alignment != TableHorizontalAlignment::Center ||
        alignment != current.alignment || !current.columns ||
        !current.columns->resized(column, widthHundredths))
      return {};
    return {action("tabcontrol", "tabcontrol", "selecttab", "2"),
            action(QStringLiteral("width%1").arg(column + 1), "spinfield",
                   "change", formattedWidth(widthHundredths))};
  }
  const int mode = static_cast<int>(alignment);
  if (!knownAlignment(mode))
    return {};
  const auto selectTable = action("tabcontrol", "tabcontrol", "selecttab", "0");
  const auto selectAlignment = action(QString::fromLatin1(alignmentControls.at(mode)),
                                      "radiobutton", "change", "true");
  if (alignment == TableHorizontalAlignment::Automatic) {
    if (widthHundredths != 0 ||
        current.alignment == TableHorizontalAlignment::Automatic)
      return {};
    return {selectTable, selectAlignment};
  }
  // Fixed-width alignments preserve the exact native width. Avoid writing its
  // display-rounded value back while merely moving the table.
  const bool supportsResize = alignment == TableHorizontalAlignment::Center &&
      (current.alignment == TableHorizontalAlignment::Automatic ||
       current.alignment == TableHorizontalAlignment::Center);
  if (!supportsResize) {
    if (!current.columns || current.alignment == alignment ||
        widthHundredths != current.widthHundredths)
      return {};
    return {selectTable, selectAlignment};
  }
  if (widthHundredths < current.minimumWidth ||
      widthHundredths > current.maximumWidth ||
      (current.alignment == TableHorizontalAlignment::Center &&
       widthHundredths == current.widthHundredths))
    return {};
  QList<QByteArray> actions{selectTable};
  if (current.alignment != TableHorizontalAlignment::Center)
    actions.append(selectAlignment);
  if (current.alignment == TableHorizontalAlignment::Automatic ||
      widthHundredths != current.widthHundredths)
    actions.append(action("widthmf", "spinfield", "change",
                          formattedWidth(widthHundredths)));
  return actions;
}

bool confirmsTableLayout(const TableLayoutSnapshot &before,
                         const TableLayoutSnapshot &actual,
                         TableHorizontalAlignment alignment,
                         int widthHundredths, int column) {
  if (column != -1) {
    if (alignment != TableHorizontalAlignment::Center ||
        before.alignment != alignment || !before.columns || !actual.columns)
      return false;
    const auto requested = before.columns->resized(column, widthHundredths);
    return requested && *requested == actual.columns->values &&
        before.tableName == actual.tableName &&
        before.alignment == actual.alignment &&
        before.widthHundredths == actual.widthHundredths &&
        before.columns->remainingWidth == actual.columns->remainingWidth;
  }
  if (actual.tableName != before.tableName || actual.alignment != alignment)
    return false;
  if (alignment == TableHorizontalAlignment::Automatic)
    return widthHundredths == 0;
  if (actual.widthHundredths != widthHundredths)
    return false;
  if (alignment == TableHorizontalAlignment::Center &&
      (before.alignment == TableHorizontalAlignment::Center ||
       before.alignment == TableHorizontalAlignment::Automatic))
    return true;
  return before.columns && actual.columns == before.columns &&
      actual.widthHundredths == before.widthHundredths;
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
    bool sameCellContext, bool confirmedDialogClose, int column) {
  if (!sameCellContext || !confirmedDialogClose || undoBefore < 0 ||
      redoBefore < 0 || undoAfter < 0 || redoAfter < 0)
    return TableLayoutUpdateOutcome::Unconfirmed;
  if (undoAfter > undoBefore && undoAfter - undoBefore == 1 && redoAfter == 0 &&
      confirmsTableLayout(before, actual, alignment, widthHundredths, column))
    return TableLayoutUpdateOutcome::Applied;
  if (undoAfter == undoBefore && redoAfter == redoBefore && before == actual)
    return TableLayoutUpdateOutcome::Unchanged;
  return TableLayoutUpdateOutcome::Unconfirmed;
}

} // namespace lm
