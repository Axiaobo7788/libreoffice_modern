#pragma once
#include <QAbstractItemModel>
#include <QAbstractTableModel>
namespace lm {
class StressTableModel : public QAbstractTableModel {
  Q_OBJECT
  Q_PROPERTY(int reads READ reads NOTIFY readsChanged)
public:
  using QAbstractTableModel::QAbstractTableModel;
  int rowCount(const QModelIndex &p = {}) const override {
    return p.isValid() ? 0 : 100000;
  }
  int columnCount(const QModelIndex &p = {}) const override {
    return p.isValid() ? 0 : 100;
  }
  QVariant data(const QModelIndex &i, int role) const override;
  QHash<int, QByteArray> roleNames() const override {
    return {{Qt::DisplayRole, "modelText"}};
  }
  int reads() const { return m_reads; }
  void publishReads() { emit readsChanged(); }
signals:
  void readsChanged();

private:
  mutable int m_reads = 0;
};
class StressListModel : public QAbstractListModel {
  Q_OBJECT
public:
  explicit StressListModel(QString prefix, int count, QObject *p = nullptr)
      : QAbstractListModel(p), m_prefix(std::move(prefix)), m_count(count) {}
  int rowCount(const QModelIndex &p = {}) const override {
    return p.isValid() ? 0 : m_count;
  }
  QVariant data(const QModelIndex &i, int role) const override;
  QHash<int, QByteArray> roleNames() const override {
    return {{Qt::DisplayRole, "modelText"}};
  }

private:
  QString m_prefix;
  int m_count;
};
class StressTreeModel : public QAbstractItemModel {
  Q_OBJECT
public:
  using QAbstractItemModel::QAbstractItemModel;
  QModelIndex index(int row, int column,
                    const QModelIndex &parent = {}) const override;
  QModelIndex parent(const QModelIndex &index) const override;
  int rowCount(const QModelIndex &p = {}) const override;
  int columnCount(const QModelIndex & = {}) const override { return 1; }
  QVariant data(const QModelIndex &i, int role) const override;
  QHash<int, QByteArray> roleNames() const override {
    return {{Qt::DisplayRole, "modelText"}};
  }
};
} // namespace lm
