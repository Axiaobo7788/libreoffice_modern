#include "StressModels.h"
namespace lm {
QVariant StressTableModel::data(const QModelIndex &i, int role) const {
  if (!i.isValid() || role != Qt::DisplayRole)
    return {};
  ++m_reads;
  return QString("%1 : %2").arg(i.row() + 1).arg(i.column() + 1);
}
QVariant StressListModel::data(const QModelIndex &i, int role) const {
  return i.isValid() && role == Qt::DisplayRole
             ? QVariant(QString("%1 %2").arg(m_prefix).arg(i.row() + 1))
             : QVariant();
}
QModelIndex StressTreeModel::index(int row, int column,
                                   const QModelIndex &p) const {
  if (column != 0 || row < 0 || row >= rowCount(p))
    return {};
  return createIndex(row, column,
                     p.isValid() ? quintptr(p.row() + 1) : quintptr(0));
}
QModelIndex StressTreeModel::parent(const QModelIndex &i) const {
  return i.isValid() && i.internalId() != 0
             ? createIndex(int(i.internalId() - 1), 0, quintptr(0))
             : QModelIndex();
}
int StressTreeModel::rowCount(const QModelIndex &p) const {
  return !p.isValid() ? 1000 : (p.internalId() == 0 ? 100 : 0);
}
QVariant StressTreeModel::data(const QModelIndex &i, int role) const {
  if (!i.isValid() || role != Qt::DisplayRole)
    return {};
  return i.internalId() == 0
             ? QString("Section %1").arg(i.row() + 1)
             : QString("Paragraph %1.%2").arg(i.internalId()).arg(i.row() + 1);
}
} // namespace lm
