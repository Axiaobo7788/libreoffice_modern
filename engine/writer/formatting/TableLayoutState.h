#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantMap>

#include <array>
#include <optional>

namespace lm {

enum class TableHorizontalAlignment { Automatic, Center, Left, Right };

struct TableColumnWidths {
  std::array<int, 2> values;
  std::array<int, 2> minima;
  int remainingWidth;

  bool operator==(const TableColumnWidths &other) const = default;
  std::optional<std::array<int, 2>> resized(int column, int width) const;
};

struct TableLayoutSnapshot {
  QString tableName;
  TableHorizontalAlignment alignment;
  int widthHundredths;
  int minimumWidth;
  int maximumWidth;
  std::optional<TableColumnWidths> columns;

  bool operator==(const TableLayoutSnapshot &other) const = default;
  QVariantMap payload() const;
  static std::optional<TableLayoutSnapshot> fromPayload(const QVariantMap &map);
};

std::optional<TableLayoutSnapshot>
tableLayoutSnapshot(const QJsonObject &dialog);

QList<QByteArray> tableLayoutActions(const TableLayoutSnapshot &current,
                                     TableHorizontalAlignment alignment,
                                     int widthHundredths, int column = -1);
bool confirmsTableLayout(const TableLayoutSnapshot &before,
                         const TableLayoutSnapshot &actual,
                         TableHorizontalAlignment alignment,
                         int widthHundredths, int column = -1);

bool tableLayoutReplyValid(const QVariantMap &payload, bool update);

enum class TableLayoutUpdateOutcome { Applied, Unchanged, Unconfirmed };

TableLayoutUpdateOutcome classifyTableLayoutUpdate(
    const TableLayoutSnapshot &before, const TableLayoutSnapshot &actual,
    TableHorizontalAlignment alignment, int widthHundredths,
    int undoBefore, int redoBefore, int undoAfter, int redoAfter,
    bool sameCellContext, bool confirmedDialogClose, int column = -1);

} // namespace lm
