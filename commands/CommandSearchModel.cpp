#include "CommandSearchModel.h"
#include "CommandRegistry.h"
namespace lm {
CommandSearchModel::CommandSearchModel(QAbstractItemModel *source,
                                       QObject *parent)
    : QSortFilterProxyModel(parent) {
  setSourceModel(source);
}
void CommandSearchModel::setQuery(const QString &query) {
  if (m_query == query)
    return;
  beginFilterChange();
  m_query = query;
  endFilterChange(Direction::Rows);
  emit queryChanged();
}
bool CommandSearchModel::filterAcceptsRow(int row,
                                          const QModelIndex &parent) const {
  auto *command = sourceModel()
                      ->data(sourceModel()->index(row, 0, parent),
                             CommandRegistry::CommandRole)
                      .value<Command *>();
  return command && (command->label.contains(m_query, Qt::CaseInsensitive) ||
                     command->id.contains(m_query, Qt::CaseInsensitive));
}
} // namespace lm
