#pragma once
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QTimer>
#include <QTouchEvent>

namespace lm {
// Logical item coordinates only. This adapter deliberately knows no LOK codes.
class DocumentInputAdapter : public QObject {
  Q_OBJECT
public:
  enum Mode {
    Idle,
    PendingTap,
    Panning,
    Pinching,
    Holding,
    StartHandle,
    EndHandle,
    Stylus
  };
  Q_ENUM(Mode)
  explicit DocumentInputAdapter(QObject *parent = nullptr);
  Mode mode() const { return m_mode; }
  void setThreshold(qreal distance) { m_threshold = qMax(1.0, distance); }
  void setHoldInterval(int milliseconds) {
    m_hold.setInterval(qMax(1, milliseconds));
  }
  void setSelectionHandles(QRectF start, QRectF end);
  void touch(QEvent::Type type, const QList<QEventPoint> &points);
  // Deterministic entry point also used by tests and non-Qt input transports.
  void begin(const QList<QPointF> &points);
  void move(const QList<QPointF> &points);
  void end();
  void cancel();
  bool acceptsMouse(Qt::MouseEventSource source) const;
  void stylus(QEvent::Type type, QPointF position, qreal pressure,
              QPointingDevice::PointerType pointerType);
signals:
  void tap(QPointF position);
  void longPress(QPointF position);
  void pan(QPointF delta);
  void pinch(qreal relativeScale, QPointF center, QPointF delta);
  void selectionHandleMoved(bool start, QPointF position);
  void stylusInput(int phase, QPointF position, qreal pressure,
                   int pointerType);
  void modeChanged();

private:
  void setMode(Mode mode);
  void beginPinch(const QList<QPointF> &points);
  QTimer m_hold;
  Mode m_mode = Idle;
  QPointF m_start, m_last, m_center, m_handleOffset;
  qreal m_distance = 0, m_threshold = 10;
  QRectF m_startHandle, m_endHandle;
  bool m_ownedTouchSequence = false;
  bool m_suppressSynthesizedMouse = false;
  int m_penPointerType = int(QPointingDevice::PointerType::Unknown);
};
} // namespace lm
