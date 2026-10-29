#pragma once

#include <QByteArray>
#include <QObject>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QVector>

class QTimer;

namespace lm {

bool validViewLayoutMode(const QString &mode);
QByteArray viewLayoutArguments(const QString &mode);
QVector<QRectF> viewLayoutPageRectangles(const QByteArray &raw, int count);
bool viewLayoutGeometryMatches(const QString &mode,
                               const QVector<QRectF> &pages);

// Owns one native ViewLayout transaction. LibreOfficeWorker retains document
// and Core authority while this object owns feature-local request identity,
// receipt/history fences and the deadline/reset contract.
class ViewLayoutWorkerState final : public QObject {
public:
  explicit ViewLayoutWorkerState(QObject *parent);

  void begin(quint64 requestTicket, const QString &requestedMode,
             int undoCount, int redoCount);
  void reset();

  quint64 ticket = 0;
  QString target;
  bool receiptObserved = false;
  bool receiptModified = false;
  int undoBefore = -1;
  int redoBefore = -1;
  QTimer *deadline = nullptr;
};

} // namespace lm
