#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>
#include <QVariantMap>

#include <optional>

namespace lm {

enum class TableHorizontalAlignment { Automatic, Center };

struct TableLayoutSnapshot {
  QString tableName;
  TableHorizontalAlignment alignment;
  int widthHundredths;
  int minimumWidth;
  int maximumWidth;

  bool operator==(const TableLayoutSnapshot &other) const = default;
  QVariantMap payload() const;
  static std::optional<TableLayoutSnapshot> fromPayload(const QVariantMap &map);
};

std::optional<TableLayoutSnapshot>
tableLayoutSnapshot(const QJsonObject &dialog);

QList<QByteArray> tableLayoutActions(const TableLayoutSnapshot &current,
                                     TableHorizontalAlignment alignment,
                                     int widthHundredths);
bool confirmsTableLayout(const TableLayoutSnapshot &before,
                         const TableLayoutSnapshot &actual,
                         TableHorizontalAlignment alignment,
                         int widthHundredths);

bool tableLayoutReplyValid(const QVariantMap &payload, bool update);

enum class TableLayoutUpdateOutcome { Applied, Unchanged, Unconfirmed };

TableLayoutUpdateOutcome classifyTableLayoutUpdate(
    const TableLayoutSnapshot &before, const TableLayoutSnapshot &actual,
    TableHorizontalAlignment alignment, int widthHundredths,
    int undoBefore, int redoBefore, int undoAfter, int redoAfter,
    bool sameCellContext, bool confirmedDialogClose);

} // namespace lm
