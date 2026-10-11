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
  // This palette dispatches argument-free actions. Parameterized controls
  // remain available in Classic without pretending a click supplies a value.
  return command && !command->requiresValue && (command->label.contains(m_query, Qt::CaseInsensitive) ||
                     command->id.contains(m_query, Qt::CaseInsensitive));
}
} // namespace lm
