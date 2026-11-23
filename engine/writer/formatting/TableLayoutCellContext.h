#pragma once

#include <QString>
#include <QVariantMap>

#include <optional>

namespace lm {

struct TableLayoutCellContext {
  quint64 generation;
  int row;
  int column;
  int rows;
  int columns;
  QString paragraph;
  int cursor;

  bool operator==(const TableLayoutCellContext &other) const = default;

  QVariantMap payload() const {
    return {
        {"generation", QVariant::fromValue(generation)},
        {"row", row}, {"column", column}, {"rows", rows}, {"columns", columns},
        {"paragraph", paragraph}, {"cursor", cursor}};
  }

  static std::optional<TableLayoutCellContext> fromPayload(const QVariantMap &map) {
    if (map.size() != 7 ||
        map.value("generation").metaType().id() != QMetaType::ULongLong ||
        map.value("paragraph").metaType().id() != QMetaType::QString)
      return std::nullopt;
    for (const auto key : {"row", "column", "rows", "columns", "cursor"})
      if (map.value(QString::fromLatin1(key)).metaType().id() != QMetaType::Int)
        return std::nullopt;
    const TableLayoutCellContext cell{
        map.value("generation").toULongLong(), map.value("row").toInt(),
        map.value("column").toInt(), map.value("rows").toInt(),
        map.value("columns").toInt(), map.value("paragraph").toString(),
        map.value("cursor").toInt()};
    if (!cell.generation || cell.row < 0 || cell.row >= cell.rows ||
        cell.column < 0 || cell.column >= cell.columns ||
        cell.rows > 65535 || cell.columns > 65535 ||
        cell.cursor < 0 || cell.cursor > cell.paragraph.size())
      return std::nullopt;
    return cell;
  }
};

} // namespace lm
