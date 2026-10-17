#include "CommandSearchModel.h"
#include "CommandRegistry.h"
namespace lm {
CommandSearchModel::CommandSearchModel(QAbstractItemModel *source,
                                       QObject *parent)
    : QSortFilterProxyModel(parent) {
  setSourceModel(source);
  setDynamicSortFilter(true);
  sort(0);
}
void CommandSearchModel::setQuery(const QString &query) {
  if (m_query == query)
    return;
  beginFilterChange();
  m_query = query;
  endFilterChange(Direction::Rows);
  invalidate();
  sort(0);
  emit queryChanged();
}
bool CommandSearchModel::filterAcceptsRow(int row,
                                          const QModelIndex &parent) const {
  auto *command = sourceModel()
                      ->data(sourceModel()->index(row, 0, parent),
                             CommandRegistry::CommandRole)
                      .value<Command *>();
  // This palette dispatches argument-free actions. Parameterized controls
  // remain available in Classic without pretending a click supplies a value.
  return command && !command->requiresValue && (command->label.contains(m_query, Qt::CaseInsensitive) ||
                     command->id.contains(m_query, Qt::CaseInsensitive));
}
bool CommandSearchModel::lessThan(const QModelIndex &left,
                                  const QModelIndex &right) const {
  const auto command = [this](const QModelIndex &index) {
    return sourceModel()->data(index, CommandRegistry::CommandRole)
        .value<Command *>();
  };
  const auto rank = [this](const Command *item) {
    if (!item)
      return 6;
    if (item->label.compare(m_query, Qt::CaseInsensitive) == 0)
      return 0;
    if (item->id.compare(m_query, Qt::CaseInsensitive) == 0)
      return 1;
    if (item->label.startsWith(m_query, Qt::CaseInsensitive))
      return 2;
    if (item->id.startsWith(m_query, Qt::CaseInsensitive))
      return 3;
    if (item->label.contains(m_query, Qt::CaseInsensitive))
      return 4;
    return 5;
  };
  const int leftRank = rank(command(left));
  const int rightRank = rank(command(right));
  return leftRank == rightRank ? left.row() < right.row()
                               : leftRank < rightRank;
}
} // namespace lm
