#include "DocumentInputAdapter.h"
#include <QGuiApplication>
#include <QLineF>
#include <QStyleHints>
#include <cmath>
namespace lm {
DocumentInputAdapter::DocumentInputAdapter(QObject *parent) : QObject(parent) {
  m_hold.setSingleShot(true);
  m_hold.setInterval(500);
  if (QGuiApplication::instance())
    m_threshold = QGuiApplication::styleHints()->startDragDistance();
  connect(&m_hold, &QTimer::timeout, this, [this] {
    if (m_mode != PendingTap)
      return;
    setMode(Holding);
    emit longPress(m_last);
  });
}
void DocumentInputAdapter::setMode(Mode mode) {
  if (m_mode == mode)
    return;
  m_mode = mode;
  emit modeChanged();
}
void DocumentInputAdapter::setSelectionHandles(QRectF start, QRectF end) {
  m_startHandle = start;
  m_endHandle = end;
}
void DocumentInputAdapter::beginPinch(const QList<QPointF> &points) {
  m_hold.stop();
  setMode(Pinching);
  m_center = (points[0] + points[1]) / 2;
  m_distance = QLineF(points[0], points[1]).length();
}
void DocumentInputAdapter::begin(const QList<QPointF> &points) {
  cancel();
  if (points.isEmpty())
    return;
  m_ownedTouchSequence = true;
  m_suppressSynthesizedMouse = true;
  m_start = m_last = points.first();
  if (points.size() > 1) {
    beginPinch(points);
  } else if (m_startHandle.contains(m_start)) {
    m_handleOffset =
        m_start - QPointF(m_startHandle.center().x(), m_startHandle.top());
    setMode(StartHandle);
  } else if (m_endHandle.contains(m_start)) {
    m_handleOffset =
        m_start - QPointF(m_endHandle.center().x(), m_endHandle.top());
    setMode(EndHandle);
  } else {
    setMode(PendingTap);
    m_hold.start();
  }
}
void DocumentInputAdapter::move(const QList<QPointF> &points) {
  if (!m_ownedTouchSequence || points.isEmpty())
    return;
  if (points.size() > 1) {
    if (m_mode != Pinching) {
      beginPinch(points);
      return;
    }
    const qreal distance = QLineF(points[0], points[1]).length();
    const QPointF center = (points[0] + points[1]) / 2;
    if (m_distance > 0 && distance > 0)
      emit pinch(distance / m_distance, center, center - m_center);
    m_distance = distance;
    m_center = center;
    return;
  }
  if (m_mode == Pinching)
    return; // Do not turn the remaining finger into a tap or document drag.
  const auto position = points.first();
  if (m_mode == StartHandle || m_mode == EndHandle) {
    emit selectionHandleMoved(m_mode == StartHandle, position - m_handleOffset);
  } else {
    if (m_mode == PendingTap &&
        QLineF(m_start, position).length() >= m_threshold) {
      m_hold.stop();
      setMode(Panning);
    }
    if (m_mode == Panning)
      emit pan(position - m_last);
    // A long press selects a word; a later drag requires the real handles.
  }
  m_last = position;
}
void DocumentInputAdapter::end() {
  m_hold.stop();
  if (m_ownedTouchSequence && m_mode == PendingTap)
    emit tap(m_last);
  m_ownedTouchSequence = false;
  setMode(Idle);
}
void DocumentInputAdapter::cancel() {
  m_hold.stop();
  m_ownedTouchSequence = false;
  if (m_mode == Stylus)
    emit stylusInput(2, m_last, 0.0, m_penPointerType);
  setMode(Idle);
}
void DocumentInputAdapter::touch(QEvent::Type type,
                                 const QList<QEventPoint> &points) {
  QList<QPointF> active;
  // Qt preserves point identity for the sequence; exclude released points.
  for (const auto &point : points)
    if (point.state() != QEventPoint::Released)
      active.append(point.position());
  if (type == QEvent::TouchBegin)
    begin(active);
  else if (type == QEvent::TouchUpdate)
    move(active);
  else if (type == QEvent::TouchEnd) {
    if (m_mode == PendingTap && !points.isEmpty())
      move({points.first().position()});
    end();
  } else if (type == QEvent::TouchCancel)
    cancel();
}
bool DocumentInputAdapter::acceptsMouse(Qt::MouseEventSource source) const {
  // A real mouse remains available. Accepted touch/tablet events must not also
  // produce a synthesized document click, including the trailing release.
  return source == Qt::MouseEventNotSynthesized || !m_suppressSynthesizedMouse;
}
void DocumentInputAdapter::stylus(QEvent::Type type, QPointF position,
                                  qreal pressure,
                                  QPointingDevice::PointerType pointerType) {
  if (m_ownedTouchSequence && type == QEvent::TabletPress)
    cancel(); // No simultaneous pan and pen selection in this staged adapter.
  m_suppressSynthesizedMouse = true;
  m_last = position;
  m_penPointerType = int(pointerType);
  int phase = m_mode == Stylus ? 1 : 3; // 3 = hover, never a held button.
  if (type == QEvent::TabletPress) {
    setMode(Stylus);
    phase = 0;
  } else if (type == QEvent::TabletRelease) {
    setMode(Idle);
    phase = 2;
  }
  emit stylusInput(phase, position, qBound(0.0, pressure, 1.0),
                   int(pointerType));
}
} // namespace lm
