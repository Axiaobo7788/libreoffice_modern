#pragma once
#include <QSortFilterProxyModel>
namespace lm {
class CommandSearchModel : public QSortFilterProxyModel {
  Q_OBJECT
  Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY queryChanged)
public:
  explicit CommandSearchModel(QAbstractItemModel *source,
                              QObject *parent = nullptr);
  QString query() const { return m_query; }
  void setQuery(const QString &query);
signals:
  void queryChanged();

protected:
  bool filterAcceptsRow(int row, const QModelIndex &parent) const override;
  bool lessThan(const QModelIndex &left,
                const QModelIndex &right) const override;

private:
  QString m_query;
};
} // namespace lm
