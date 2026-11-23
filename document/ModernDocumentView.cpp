#include "ModernDocumentView.h"
#include "DocumentAccessible.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QGuiApplication>
#include <QInputMethod>
#include <QKeySequence>
#include <QMimeData>
#include <QQuickWindow>
#include <QSGImageNode>
#include <QSGSimpleRectNode>
#include <QSGTransformNode>
#include <QTabletEvent>
#include <QTimer>
#include <cmath>
namespace lm {
namespace {
class TileNode : public QSGTransformNode {
public:
  QString key;
  qint64 imageKey = 0;
  QSGImageNode *imageNode = nullptr;
};
int modifiers(Qt::KeyboardModifiers m) {
  return (m.testFlag(Qt::ShiftModifier) ? 0x1000 : 0) |
         (m.testFlag(Qt::ControlModifier) ? 0x2000 : 0) |
         (m.testFlag(Qt::AltModifier) ? 0x4000 : 0) |
         (m.testFlag(Qt::MetaModifier) ? 0x8000 : 0);
}
int keycode(int key) {
  if (key >= Qt::Key_A && key <= Qt::Key_Z)
    return 512 + key - Qt::Key_A;
  if (key >= Qt::Key_0 && key <= Qt::Key_9)
    return 256 + key - Qt::Key_0;
  switch (key) {
  case Qt::Key_Up:
    return 1025; // com.sun.star.awt.Key.UP (not the first cursor key).
  case Qt::Key_Down:
    return 1024; // com.sun.star.awt.Key.DOWN.
  case Qt::Key_Left:
    return 1026;
  case Qt::Key_Right:
    return 1027;
  case Qt::Key_Home:
    return 1028;
  case Qt::Key_End:
    return 1029;
  case Qt::Key_PageUp:
    return 1030;
  case Qt::Key_PageDown:
    return 1031;
  case Qt::Key_Return:
  case Qt::Key_Enter:
    return 1280;
  case Qt::Key_Escape:
    return 1281;
  case Qt::Key_Tab:
    return 1282;
  case Qt::Key_Backspace:
    return 1283;
  case Qt::Key_Space:
    return 1284;
  case Qt::Key_Insert:
    return 1285;
  case Qt::Key_Delete:
    return 1286;
  default:
    return 0;
  }
}
} // namespace
ModernDocumentView::ModernDocumentView(QQuickItem *parent)
    : QQuickItem(parent), m_input(this) {
  setFlag(ItemHasContents);
  setFlag(ItemAcceptsInputMethod);
  setFlag(ItemAcceptsDrops);
  setAcceptedMouseButtons(Qt::AllButtons);
  setAcceptTouchEvents(true);
  setActiveFocusOnTab(true);
  setClip(true);
  connect(this, &QQuickItem::windowChanged, this,
          [this] { scheduleRefresh(); });
  installDocumentAccessibility(this);
  connect(&m_input, &DocumentInputAdapter::tap, this, [this](QPointF p) {
    m_touchSelection = false;
    clickDocument(p, 1);
    QGuiApplication::inputMethod()->show();
    updateSelectionHandles();
  });
  connect(&m_input, &DocumentInputAdapter::longPress, this, [this](QPointF p) {
    m_touchSelection = true;
    clickDocument(p, 2);
    emit contextMenuRequested(p);
    updateSelectionHandles();
  });
  connect(&m_input, &DocumentInputAdapter::pan, this, [this](QPointF delta) {
    setScrollY(m_scrollY - delta.y());
    setScrollX(m_scrollX - delta.x());
  });
  connect(&m_input, &DocumentInputAdapter::pinch, this,
          [this](qreal scale, QPointF center, QPointF delta) {
            setZoomAt(m_zoom * scale, center);
            setScrollY(m_scrollY - delta.y());
            setScrollX(m_scrollX - delta.x());
          });
  connect(&m_input, &DocumentInputAdapter::selectionHandleMoved, this,
          [this](bool start, QPointF p) {
            if (m_session && m_session->ready())
              m_session->setSelectionHandle(start, twips(p));
          });
  connect(&m_input, &DocumentInputAdapter::stylusInput, this,
          [this](int phase, QPointF p, qreal pressure, int pointerType) {
            emit stylusRecognized(pressure, pointerType);
            if (!m_session || !m_session->ready())
              return;
            if (phase == 0)
              forceActiveFocus(Qt::MouseFocusReason);
            m_session->mouse(phase == 0   ? LOK_MOUSEEVENT_MOUSEBUTTONDOWN
                             : phase == 2 ? LOK_MOUSEEVENT_MOUSEBUTTONUP
                                          : LOK_MOUSEEVENT_MOUSEMOVE,
                             twips(p), 1, phase == 3 ? 0 : 1, 0);
          });
}
void ModernDocumentView::setSession(DocumentSession *s) {
  if (m_session == s)
    return;
  cancelGraphicDrag();
  if (m_session)
    disconnect(m_session, nullptr, this, nullptr);
  m_session = s;
  m_navigationRevealTicket = 0;
  m_pointerMenuTicket = 0;
  if (s) {
    connect(s, &DocumentSession::pointerMenuReady, this,
            [this](quint64 ticket, bool image) {
              if (!ticket || ticket != m_pointerMenuTicket ||
                  !hasActiveFocus() || !isVisible())
                return;
              m_pointerMenuTicket = 0;
              if (image)
                emit imageContextMenuRequested(m_pointerMenuPosition);
              else
                emit contextMenuRequested(m_pointerMenuPosition);
            });
    connect(s, &DocumentSession::pageNavigationFinished, this,
            [this](quint64 epoch, quint64, int, const QRectF &caret,
                   const QString &error) {
              if (error.isEmpty() && epoch == m_session->documentEpoch() &&
                  m_session->ready() && isVisible())
                revealDocumentRectangle(caret);
            });
    connect(s, &DocumentSession::bookmarkNavigationFinished, this,
            [this](quint64 epoch, quint64, const QString &, quint64,
                   const QString &, int, const QRectF &caret,
                   const QString &error) {
              if (error.isEmpty() && epoch == m_session->documentEpoch() &&
                  m_session->ready() && isVisible())
                revealDocumentRectangle(caret);
            });
    connect(s, &DocumentSession::navigationKeyHandled, this,
            [this](quint64 epoch, quint64 ticket) {
              if (epoch != m_session->documentEpoch() || !ticket || ticket != m_navigationRevealTicket) return;
              m_navigationRevealTicket = 0;
              if (hasActiveFocus() && isVisible()) revealCaret();
            });
    connect(s, &DocumentSession::findFinished, this,
            [this](quint64 epoch, quint64, bool found, const QString &, const QRectF &rectangle, const QString &error) {
              if (!found || !error.isEmpty() || epoch != m_session->documentEpoch() || !isVisible()) return;
              // Native Find keeps focus in its text field; explicit results
              // reveal the match without enabling generic toolbar caret-follow.
              revealDocumentRectangle(rectangle);
            });
    connect(s, &DocumentSession::commentNavigationFinished, this,
            [this](quint64 epoch, quint64, const QString &,
                   const QRectF &target, const QString &error) {
              if (!error.isEmpty() || target.height() <= 0 ||
                  epoch != m_session->documentEpoch() || !isVisible())
                return;
              revealDocumentRectangle(target);
            });
    connect(s, &DocumentSession::invalidated, this,
            &ModernDocumentView::scheduleRefresh);
    connect(s, &DocumentSession::tilesChanged, this,
            &ModernDocumentView::scheduleRefresh);
    connect(s, &DocumentSession::changed, this, [this] {
      if (!m_session->ready()) {
        m_navigationRevealTicket = 0;
        m_pointerMenuTicket = 0;
        m_lastNativeCaret = {}; m_lastDocumentSize = {};
        m_selections.clear();
        m_selectionStart = m_selectionEnd = {};
        m_touchSelection = false;
        m_input.cancel();
        updateSelectionHandles();
        if (!m_preedit.isEmpty()) {
          m_preedit.clear();
          m_preeditCursor = 0;
          m_preeditCursorVisible = true;
          QGuiApplication::inputMethod()->reset();
          emit preeditChanged();
        }
      }
      if (m_graphicDragHandle &&
          (!m_session->ready() ||
           m_graphicDragEpoch != m_session->documentEpoch() ||
           m_graphicDragGeneration !=
               m_session->graphicSelectionGeneration() ||
           m_graphicDragId != m_session->graphicSelectionId())) {
        cancelGraphicDrag();
      }
      // Document replacement and reflow can shrink bounds without changing
      // item geometry. An old offset past the new document requests no tiles,
      // especially when a toolbar retains focus and no caret reveal runs.
      setScrollY(m_scrollY);
      setScrollX(m_scrollX);
      updateCaret();
      const auto size = m_session->documentSize();
      if (size != m_lastDocumentSize) {
        m_lastDocumentSize = size;
        // Layout and visible-cursor callbacks may arrive in either order.
        // Reapply the cursor reveal against the actual new document bounds.
        if (hasActiveFocus()) revealCaret();
      }
      updateInputMethod(Qt::ImEnabled | Qt::ImQueryInput);
      emit viewportChanged();
      emit graphicHandlesChanged();
      scheduleRefresh();
    });
    connect(s, &DocumentSession::caretChanged, this, [this] {
      const auto caret = m_session->caret();
      const bool moved = caret != m_lastNativeCaret;
      m_lastNativeCaret = caret;
      updateCaret();
      // Do not snap manual scrolling back on repeated native invalidations,
      // or steal the view while a toolbar/popup has the keyboard focus.
      if (moved && hasActiveFocus()) revealCaret();
    });
    connect(s, &DocumentSession::textContextChanged, this,
            [this] { updateInputMethod(Qt::ImQueryInput); });
    connect(s, &DocumentSession::replacementRejected, this,
            &ModernDocumentView::inputMethodRejected);
    connect(s, &DocumentSession::selectionHandleGeometry, this,
            [this](bool start, const QByteArray &bytes) {
              const auto v = bytes.split(',');
              QRectF r;
              if (v.size() == 4)
                r = QRectF(v[0].toDouble(), v[1].toDouble(), v[2].toDouble(),
                           v[3].toDouble());
              (start ? m_selectionStart : m_selectionEnd) = r;
              updateSelectionHandles();
            });
    connect(s, &DocumentSession::selectionGeometry, this,
            [this](const QByteArray &bytes) {
              m_selections.clear();
              for (auto p : bytes.split(';')) {
                auto v = p.split(',');
                if (v.size() == 4)
                  m_selections.append(QRectF(v[0].toDouble(), v[1].toDouble(),
                                             v[2].toDouble(), v[3].toDouble()));
              }
              updateSelectionHandles();
              update();
            });
    connect(s, &QObject::destroyed, this, [this] {
      m_session = nullptr;
      m_tiles.clear();
      cancelGraphicDrag();
      update();
      emit sessionChanged();
    });
  }
  emit sessionChanged();
  scheduleRefresh();
}
qreal ModernDocumentView::contentHeight() const {
  return m_session ? m_session->documentSize().height() * m_zoom / 15.0 +
                         m_documentTopMargin + 16
                   : 0;
}
qreal ModernDocumentView::documentWidth() const {
  return m_session ? m_session->documentSize().width() * m_zoom / 15.0 : 0;
}
QPointF ModernDocumentView::origin() const {
  const auto docWidth = documentWidth();
  return {qMax(16.0, (width() - docWidth) / 2.0) - m_scrollX,
          m_documentTopMargin - m_scrollY};
}
QPoint ModernDocumentView::twips(QPointF p) const {
  auto t = (p - origin()) * (15.0 / m_zoom);
  return {qRound(t.x()), qRound(t.y())};
}
QPointF ModernDocumentView::documentToItem(QPointF p) const {
  return origin() + p * m_zoom / 15.0;
}
QRectF ModernDocumentView::documentRectToItem(QRectF r) const {
  return QRectF(documentToItem(r.topLeft()), r.size() * m_zoom / 15.0);
}
void ModernDocumentView::revealCaret() {
  if (!m_session)
    return;
  const bool pageLayoutCaret =
      m_session->viewLayoutPending() ||
      m_session->viewLayoutMode() == QStringLiteral("book");
  revealDocumentRectangle(m_session->caret(), pageLayoutCaret);
}
void ModernDocumentView::revealDocumentRectangle(QRectF rectangle,
                                                 bool pageLayoutCaret) {
  const qreal margin = 16;
  auto r = documentRectToItem(rectangle);
  if (r.height() <= 0)
    return;
  if (r.top() < margin)
    setScrollY(m_scrollY + r.top() - margin);
  else if (r.bottom() > height() - margin)
    setScrollY(m_scrollY + r.bottom() - height() + margin);
  r = documentRectToItem(rectangle);
  // Writer's viewport CalcPt/GetXScroll leaves 30% of the visible width
  // ahead of a caret that moved beyond the view. In Book mode that context
  // keeps text at the start of a right-hand page visible after rearrangement.
  if (pageLayoutCaret)
    r.setWidth(qMax(1.5, r.width()));
  const qreal horizontalMargin = pageLayoutCaret ? width() * 0.30 : margin;
  const qreal horizontalEdge = pageLayoutCaret ? 0.0 : margin;
  if (r.left() < horizontalEdge)
    setScrollX(m_scrollX + r.left() - horizontalMargin);
  else if (r.right() > width() - horizontalEdge)
    setScrollX(m_scrollX + r.right() - width() + horizontalMargin);
}
bool ModernDocumentView::selectionHandlesVisible() const {
  return m_touchSelection && !m_selections.isEmpty() &&
         m_selectionStart.height() > 0 && m_selectionEnd.height() > 0;
}
QRectF ModernDocumentView::selectionStartHandle() const {
  if (!selectionHandlesVisible())
    return {};
  const auto p = documentRectToItem(m_selectionStart).bottomLeft();
  return QRectF(p - QPointF(24, 0), QSizeF(48, 48));
}
QRectF ModernDocumentView::selectionEndHandle() const {
  if (!selectionHandlesVisible())
    return {};
  const auto p = documentRectToItem(m_selectionEnd).bottomRight();
  return QRectF(p - QPointF(24, 0), QSizeF(48, 48));
}
bool ModernDocumentView::graphicHandlesVisible() const {
  return m_session && m_session->imageResizeAvailable() &&
      m_session->graphicSelectionBounds().isValid() &&
      m_session->graphicSelectionHandles().size() == 8;
}
QList<QRectF> ModernDocumentView::graphicHandleTargets() const {
  QList<QRectF> targets;
  if (!graphicHandlesVisible())
    return targets;
  for (const auto &value : m_session->graphicSelectionHandles()) {
    const auto point = documentToItem(value.toPointF());
    targets.append(QRectF(point - QPointF(12, 12), QSizeF(24, 24)));
  }
  return targets;
}
QRectF ModernDocumentView::graphicDragPreview() const {
  if (!m_graphicDragHandle || !m_graphicDragBounds.isValid())
    return {};
  QRectF preview = m_graphicDragBounds;
  const auto point = QPointF(m_graphicDragEnd);
  const qreal minimum = 60.0;
  if (m_graphicDragHandle == 1 || m_graphicDragHandle == 4 ||
      m_graphicDragHandle == 6)
    preview.setLeft(qMin(point.x(), preview.right() - minimum));
  if (m_graphicDragHandle == 3 || m_graphicDragHandle == 5 ||
      m_graphicDragHandle == 8)
    preview.setRight(qMax(point.x(), preview.left() + minimum));
  if (m_graphicDragHandle >= 1 && m_graphicDragHandle <= 3)
    preview.setTop(qMin(point.y(), preview.bottom() - minimum));
  if (m_graphicDragHandle >= 6 && m_graphicDragHandle <= 8)
    preview.setBottom(qMax(point.y(), preview.top() + minimum));
  return preview;
}
QRectF ModernDocumentView::graphicSelectionRectangle() const {
  const auto preview = graphicDragPreview();
  if (preview.isValid())
    return documentRectToItem(preview);
  return graphicHandlesVisible()
      ? documentRectToItem(m_session->graphicSelectionBounds())
      : QRectF();
}
void ModernDocumentView::setSelectionColor(QColor color) {
  if (color == m_selectionColor || !color.isValid())
    return;
  m_selectionColor = color;
  emit visualStyleChanged();
  update();
}
void ModernDocumentView::setCaretColor(QColor color) {
  if (color == m_caretColor || !color.isValid())
    return;
  m_caretColor = color;
  emit visualStyleChanged();
  update();
}
void ModernDocumentView::updateSelectionHandles() {
  m_input.setSelectionHandles(selectionStartHandle(), selectionEndHandle());
  emit selectionHandlesChanged();
  update();
}
void ModernDocumentView::updateGraphicHandles() {
  emit graphicHandlesChanged();
  update();
}
void ModernDocumentView::cancelGraphicDrag() {
  m_graphicDragHandle = 0;
  m_graphicDragEpoch = m_graphicDragGeneration = 0;
  m_graphicDragId.clear();
  m_graphicDragStart = m_graphicDragEnd = {};
  m_graphicDragBounds = {};
  setKeepMouseGrab(false);
  updateGraphicHandles();
}
void ModernDocumentView::clickDocument(QPointF p, int count) {
  if (!m_session || !m_session->ready())
    return;
  forceActiveFocus(Qt::MouseFocusReason);
  m_session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONDOWN, twips(p), count, 1, 0);
  m_session->mouse(LOK_MOUSEEVENT_MOUSEBUTTONUP, twips(p), count, 1, 0);
}
void ModernDocumentView::zoomToPageWidth() {
  if (m_session && m_session->ready() && m_session->documentSize().width() > 0)
    setZoom((width() - 32) * 15.0 / m_session->documentSize().width());
}
bool ModernDocumentView::wholePageZoomAvailable() const {
  const auto page = m_session ? m_session->currentPhysicalPageExtent() : QRectF();
  return m_session && m_session->ready() && page.width() > 0 &&
         page.height() > 0 && width() > 32 &&
         height() > m_documentTopMargin + 16;
}
QRectF ModernDocumentView::optimalTextExtent() const {
  if (!m_session || !m_session->ready() ||
      !m_session->horizontalRulerAvailable())
    return {};
  const auto page = m_session->currentPhysicalPageExtent();
  const auto rulerWidth = m_session->horizontalRulerPageWidthMm100();
  const auto textStart = static_cast<qint64>(
      m_session->horizontalRulerLeftOffsetMm100()) +
                         m_session->horizontalRulerMargin1Mm100();
  const auto textEnd = static_cast<qint64>(
      m_session->horizontalRulerLeftOffsetMm100()) +
                       m_session->horizontalRulerMargin2Mm100();
  if (page.width() <= 0 || page.height() <= 0 || rulerWidth <= 0 ||
      textStart < 0 || textEnd <= textStart || textEnd > rulerWidth)
    return {};
  const auto scale = page.width() / rulerWidth;
  const QRectF extent(page.x() + textStart * scale, page.y(),
                      (textEnd - textStart) * scale, page.height());
  return extent.isValid() && std::isfinite(extent.x()) &&
                 std::isfinite(extent.width())
             ? extent
             : QRectF();
}
bool ModernDocumentView::optimalZoomAvailable() const {
  return width() > 32 && optimalTextExtent().width() > 0;
}
void ModernDocumentView::zoomToOptimal() {
  const auto text = optimalTextExtent();
  if (width() <= 32 || text.width() <= 0)
    return;
  setZoom((width() - 32) * 15.0 / text.width());
  const auto documentPixels = m_session->documentSize().width() * m_zoom / 15.0;
  const auto baseX = qMax(16.0, (width() - documentPixels) / 2.0);
  const auto desiredX = (width() - text.width() * m_zoom / 15.0) / 2.0;
  setScrollX(baseX + text.x() * m_zoom / 15.0 - desiredX);
}
void ModernDocumentView::zoomToFit() {
  if (!wholePageZoomAvailable())
    return;
  const auto page = m_session->currentPhysicalPageExtent();
  const auto target = qMin((width() - 32) * 15.0 / page.width(),
                           (height() - m_documentTopMargin - 16) * 15.0 /
                               page.height());
  setZoom(target);
  const auto documentPixels = m_session->documentSize().width() * m_zoom / 15.0;
  const auto baseX = qMax(16.0, (width() - documentPixels) / 2.0);
  const auto desiredX = (width() - page.width() * m_zoom / 15.0) / 2.0;
  setScrollX(baseX + page.x() * m_zoom / 15.0 - desiredX);
  setScrollY(page.y() * m_zoom / 15.0);
}
void ModernDocumentView::setZoom(qreal z) {
  if (!std::isfinite(z))
    return;
  z = qBound(0.25, z, 3.0);
  if (qFuzzyCompare(z, m_zoom))
    return;
  m_navigationRevealTicket = 0;
  m_scrollY = (m_scrollY + height() / 2) * z / m_zoom - height() / 2;
  m_zoom = z;
  m_scrollY = qBound(0.0, m_scrollY, qMax(0.0, contentHeight() - height()));
  const auto widthTwips = m_session ? m_session->documentSize().width() : 0;
  m_scrollX =
      qBound(0.0, m_scrollX, qMax(0.0, widthTwips * z / 15.0 + 32 - width()));
  emit viewportChanged();
  scheduleRefresh();
  updateCaret();
  updateSelectionHandles();
}
void ModernDocumentView::setZoomAt(qreal z, QPointF position) {
  const auto documentPoint = (position - origin()) * (15.0 / m_zoom);
  setZoom(z);
  const auto after = documentToItem(documentPoint);
  setScrollX(m_scrollX + after.x() - position.x());
  setScrollY(m_scrollY + after.y() - position.y());
}
void ModernDocumentView::setScrollY(qreal y) {
  if (!std::isfinite(y))
    return;
  y = qBound(0.0, y, qMax(0.0, contentHeight() - height()));
  if (qFuzzyCompare(y, m_scrollY))
    return;
  m_navigationRevealTicket = 0;
  m_scrollY = y;
  emit viewportChanged();
  scheduleRefresh();
  updateCaret();
  updateSelectionHandles();
}
void ModernDocumentView::setScrollX(qreal x) {
  if (!std::isfinite(x))
    return;
  const auto w =
      m_session ? m_session->documentSize().width() * m_zoom / 15.0 : 0;
  x = qBound(0.0, x, qMax(0.0, w + 32 - width()));
  if (qFuzzyCompare(x, m_scrollX))
    return;
  m_navigationRevealTicket = 0;
  m_scrollX = x;
  emit viewportChanged();
  scheduleRefresh();
  updateCaret();
  updateSelectionHandles();
}
void ModernDocumentView::setDocumentTopMargin(qreal margin) {
  if (!std::isfinite(margin))
    return;
  margin = qBound(0.0, margin, 64.0);
  if (qFuzzyCompare(m_documentTopMargin + 1, margin + 1))
    return;
  m_documentTopMargin = margin;
  setScrollY(m_scrollY);
  emit viewportChanged();
  scheduleRefresh();
  updateCaret();
  updateSelectionHandles();
}
void ModernDocumentView::geometryChange(const QRectF &n, const QRectF &o) {
  QQuickItem::geometryChange(n, o);
  setScrollY(m_scrollY);
  setScrollX(m_scrollX);
  scheduleRefresh();
  emit viewportChanged();
  updateCaret();
  updateSelectionHandles();
}
void ModernDocumentView::scheduleRefresh() {
  if (m_refreshScheduled)
    return;
  m_refreshScheduled = true;
  QTimer::singleShot(0, this, [this] {
    m_refreshScheduled = false;
    refresh();
  });
}
void ModernDocumentView::refresh() {
  m_tiles.clear();
  if (!m_session || !m_session->ready() || !window() || width() <= 0 ||
      height() <= 0) {
    update();
    return;
  }
  const auto scale = m_zoom / 15.0;
  const auto dpr = window()->devicePixelRatio();
  const int logicalTile = qMax(1, qMin(256, int(512 / dpr)));
  const int tilePixels = qMax(1, qRound(logicalTile * dpr));
  const int tileTwips = qMax(1, qRound(logicalTile / scale));
  const auto start = twips(QPointF(0, 0)),
             end = twips(QPointF(width(), height()));
  const auto size = m_session->documentSize();
  const auto base = origin();
  QList<TileRequest> visible;
  for (int y = qMax(0, start.y() / tileTwips) * tileTwips;
       y < qMin(size.height(), end.y() + 1); y += tileTwips)
    for (int x = qMax(0, start.x() / tileTwips) * tileTwips;
         x < qMin(size.width(), end.x() + 1); x += tileTwips) {
      const auto key = QString("%1/%2/%3/%4/%5")
                           .arg(tileTwips)
                           .arg(dpr)
                           .arg(x)
                           .arg(y)
                           .arg(tilePixels);
      auto image = m_session->tile(key);
      const QRect area(x, y, tileTwips, tileTwips);
      visible.append({key, area, QSize(tilePixels, tilePixels)});
      m_tiles.append({key,
                      QRectF(base + QPointF(x, y) * scale,
                             QSizeF(tileTwips * scale, tileTwips * scale)),
                      image});
    }
  m_session->setViewport(QRect(start, end), QSize(tilePixels, tilePixels),
                         QSize(tileTwips, tileTwips));
  m_session->setVisibleTiles(visible);
  m_caret = QRectF(base + m_session->caret().topLeft() * scale,
                   m_session->caret().size() * scale);
  m_caret.setWidth(qMax(1.5, m_caret.width()));
  update();
  emit frameChanged();
}
QSGNode *ModernDocumentView::updatePaintNode(QSGNode *old,
                                             UpdatePaintNodeData *) {
  // Qt's software updater stores ancestor state for transform nodes, but not
  // basic container nodes. Later asynchronous child insertion under a basic
  // node loses the inherited translation/clip. Keep identity transforms as
  // state-bearing containers for both the persistent root and tile children.
  auto *root = old ? old : new QSGTransformNode;
  QHash<QString, TileNode *> existing;
  for (auto *n = root->firstChild(); n;) {
    auto *next = n->nextSibling();
    if (auto *tile = dynamic_cast<TileNode *>(n))
      existing.insert(tile->key, tile);
    else {
      root->removeChildNode(n);
      delete n;
    }
    n = next;
  }
  for (const auto &t : m_tiles) {
    if (t.image.isNull())
      continue;
    auto *node = existing.take(t.key);
    if (!node) {
      node = new TileNode;
      node->key = t.key;
      root->appendChildNode(node);
    }
    if (node->imageKey != t.image.cacheKey()) {
      if (node->imageNode) {
        node->removeChildNode(node->imageNode);
        delete node->imageNode;
      }
      // Use the image node supplied by the active scene graph backend.
      node->imageNode = window()->createImageNode();
      node->imageNode->setTexture(window()->createTextureFromImage(t.image));
      node->imageNode->setOwnsTexture(true);
      node->imageNode->setFiltering(QSGTexture::Linear);
      node->appendChildNode(node->imageNode);
      node->imageKey = t.image.cacheKey();
    }
    node->imageNode->setRect(t.rect);
  }
  for (auto *node : existing) {
    root->removeChildNode(node);
    delete node;
  }
  for (const auto &r : m_selections) {
    auto *n =
        new QSGSimpleRectNode(QRectF(origin() + r.topLeft() * m_zoom / 15.0,
                                     r.size() * m_zoom / 15.0),
                              m_selectionColor);
    root->appendChildNode(n);
  }
  if (hasActiveFocus() && m_session && m_session->ready() &&
      !m_caret.isEmpty() && (m_preedit.isEmpty() || m_preeditCursorVisible)) {
    auto r = m_caret;
    r.setWidth(qMax(1.5, r.width()));
    root->appendChildNode(new QSGSimpleRectNode(r, m_caretColor));
  }
  if (selectionHandlesVisible()) {
    for (const auto &target : {selectionStartHandle(), selectionEndHandle()}) {
      const auto p = target.topLeft() + QPointF(18, 0);
      root->appendChildNode(
          new QSGSimpleRectNode(QRectF(p, QSizeF(12, 16)), m_caretColor));
    }
  }
  if (graphicHandlesVisible() || m_graphicDragHandle) {
    const auto rectangle = graphicSelectionRectangle();
    if (rectangle.isValid()) {
      constexpr qreal line = 1.5;
      root->appendChildNode(new QSGSimpleRectNode(
          QRectF(rectangle.left(), rectangle.top(), rectangle.width(), line),
          m_caretColor));
      root->appendChildNode(new QSGSimpleRectNode(
          QRectF(rectangle.left(), rectangle.bottom() - line,
                 rectangle.width(), line),
          m_caretColor));
      root->appendChildNode(new QSGSimpleRectNode(
          QRectF(rectangle.left(), rectangle.top(), line,
                 rectangle.height()),
          m_caretColor));
      root->appendChildNode(new QSGSimpleRectNode(
          QRectF(rectangle.right() - line, rectangle.top(), line,
                 rectangle.height()),
          m_caretColor));
    }
    if (graphicHandlesVisible() && !m_graphicDragHandle) {
      for (const auto &target : graphicHandleTargets()) {
        const auto outer = QRectF(target.center() - QPointF(5, 5),
                                  QSizeF(10, 10));
        const auto inner = QRectF(target.center() - QPointF(3, 3),
                                  QSizeF(6, 6));
        root->appendChildNode(new QSGSimpleRectNode(outer, m_caretColor));
        root->appendChildNode(
            new QSGSimpleRectNode(inner, QColor(Qt::white)));
      }
    }
  }
  return root;
}
void ModernDocumentView::postKey(QKeyEvent *e, int type) {
  // A close shortcut is handled by the window. Never forward it (including a
  // release or an unhandled press) to the native document view.
  if (e->matches(QKeySequence::Close)) {
    e->accept();
    return;
  }
  if (!m_session || !m_session->ready()) {
    e->ignore();
    return;
  }
  const auto codes = e->text().toUcs4();
  // Qt's Escape text can contain U+001B. Send it as a control key so
  // Writer can cancel the current action without creating a text edit intent.
  const int character = e->key() == Qt::Key_Escape || codes.isEmpty()
                            ? 0 : int(codes.front());
  quint64 navigationTicket = 0;
  if (type == LOK_KEYEVENT_KEYINPUT) {
    m_navigationRevealTicket = 0;
    const int base = keycode(e->key());
    if (codes.isEmpty() && base >= 1024 && base <= 1031 &&
        !e->modifiers().testFlag(Qt::AltModifier) && !e->modifiers().testFlag(Qt::MetaModifier)) {
      if (!++m_nextNavigationTicket) ++m_nextNavigationTicket;
      navigationTicket = m_navigationRevealTicket = m_nextNavigationTicket;
    }
  }
  m_session->key(type, character,
                 keycode(e->key()) | modifiers(e->modifiers()), navigationTicket);
  e->accept();
}
QRectF ModernDocumentView::selectedImageContextRectangle() const {
  if (!m_session || !m_session->ready() ||
      m_session->graphicSelectionId().isEmpty() ||
      !m_session->graphicSelectionGeneration() ||
      !m_session->graphicSelectionBounds().isValid())
    return {};
  return documentRectToItem(m_session->graphicSelectionBounds());
}
void ModernDocumentView::keyPressEvent(QKeyEvent *e) {
  m_navigationRevealTicket = 0;
  m_pointerMenuTicket = 0;
  if (e->key() == Qt::Key_Menu ||
      (e->key() == Qt::Key_F10 && e->modifiers() == Qt::ShiftModifier)) {
    const auto image = selectedImageContextRectangle();
    if (image.isValid())
      emit imageContextMenuRequested(image.center());
    else
      emit contextMenuRequested(m_caret.bottomLeft());
    e->accept();
    return;
  }
  if (m_commands && m_commands->dispatchKey(e)) {
    e->accept();
    return;
  }
  postKey(e, LOK_KEYEVENT_KEYINPUT);
}
void ModernDocumentView::keyReleaseEvent(QKeyEvent *e) {
  postKey(e, LOK_KEYEVENT_KEYUP);
}
void ModernDocumentView::postMouse(QMouseEvent *e, int type, int count) {
  if (!m_input.acceptsMouse(e->source())) {
    e->accept();
    return;
  }
  if (!m_session || !m_session->ready()) {
    e->ignore();
    return;
  }
  const auto b = e->buttons() | e->button();
  // The guarded pointer-menu request owns VCL's right-button value (4).
  const int buttons = (b.testFlag(Qt::LeftButton) ? 1 : 0) |
                      (b.testFlag(Qt::MiddleButton) ? 2 : 0);
  m_session->mouse(type, twips(e->position()), count, buttons,
                   modifiers(e->modifiers()));
  e->accept();
}
void ModernDocumentView::mousePressEvent(QMouseEvent *e) {
  if (!m_input.acceptsMouse(e->source())) {
    e->accept();
    return;
  }
  m_pointerMenuTicket = 0;
  if (e->button() == Qt::LeftButton && graphicHandlesVisible()) {
    const auto targets = graphicHandleTargets();
    for (int i = 0; i < targets.size(); ++i) {
      if (!targets.at(i).contains(e->position()))
        continue;
      m_graphicDragHandle = i + 1;
      m_graphicDragEpoch = m_session->documentEpoch();
      m_graphicDragGeneration = m_session->graphicSelectionGeneration();
      m_graphicDragId = m_session->graphicSelectionId();
      m_graphicDragStart =
          m_session->graphicSelectionHandles().at(i).toPoint();
      m_graphicDragEnd = m_graphicDragStart;
      m_graphicDragBounds = m_session->graphicSelectionBounds();
      setKeepMouseGrab(true);
      forceActiveFocus(Qt::MouseFocusReason);
      e->accept();
      updateGraphicHandles();
      return;
    }
  }
  m_touchSelection = false;
  updateSelectionHandles();
  forceActiveFocus(Qt::MouseFocusReason);
  QGuiApplication::inputMethod()->show();
  if (e->button() == Qt::RightButton) {
    const bool plainRightClick = e->buttons() == Qt::RightButton &&
                                 e->modifiers() == Qt::NoModifier;
    // The selection already identifies a specific Writer image. Keep it
    // intact while the app-owned menu opens over its native bounds.
    if (plainRightClick && selectedImageContextRectangle().contains(e->position())) {
      emit imageContextMenuRequested(e->position());
      e->accept();
      return;
    }
    if (plainRightClick && m_session) {
      const auto ticket = ++m_pointerMenuSerial;
      if (m_session->requestPointerMenu(twips(e->position()), ticket)) {
        m_pointerMenuPosition = e->position();
        m_pointerMenuTicket = ticket;
        e->accept();
        return;
      }
    }
    emit contextMenuRequested(e->position());
    e->accept();
    return;
  }
  postMouse(e, LOK_MOUSEEVENT_MOUSEBUTTONDOWN);
}
void ModernDocumentView::mouseReleaseEvent(QMouseEvent *e) {
  if (e->button() == Qt::RightButton) {
    e->accept();
    return;
  }
  if (m_graphicDragHandle && e->button() == Qt::LeftButton) {
    m_graphicDragEnd = twips(e->position());
    const auto handle = m_graphicDragHandle;
    const auto epoch = m_graphicDragEpoch;
    const auto generation = m_graphicDragGeneration;
    const auto id = m_graphicDragId;
    const auto start = m_graphicDragStart;
    const auto end = m_graphicDragEnd;
    cancelGraphicDrag();
    if (m_session && end != start)
      m_session->resizeImage(handle, start, end, epoch, generation, id);
    e->accept();
    return;
  }
  const bool followHyperlink =
      e->button() == Qt::LeftButton &&
      e->modifiers() == Qt::ControlModifier && m_session &&
      m_session->ready();
  postMouse(e, LOK_MOUSEEVENT_MOUSEBUTTONUP);
  // The tiled Writer runtime does not follow a link from the raw Ctrl+mouse
  // event. Queue the verified argument-free command behind the release event,
  // so it resolves the hyperlink at the cursor that LibreOffice just placed.
  // Off-link clicks remain a native no-op because no URL is supplied by Qt.
  if (followHyperlink)
    m_session->requestHyperlinkOpenAtCursor(m_session->documentEpoch());
}
void ModernDocumentView::mouseMoveEvent(QMouseEvent *e) {
  if (e->buttons() == Qt::RightButton) {
    e->accept();
    return;
  }
  if (m_graphicDragHandle) {
    m_graphicDragEnd = twips(e->position());
    updateGraphicHandles();
    e->accept();
    return;
  }
  postMouse(e, LOK_MOUSEEVENT_MOUSEMOVE);
}
void ModernDocumentView::mouseDoubleClickEvent(QMouseEvent *e) {
  if (e->button() == Qt::RightButton) {
    mousePressEvent(e);
    return;
  }
  postMouse(e, LOK_MOUSEEVENT_MOUSEBUTTONDOWN, 2);
}
void ModernDocumentView::wheelEvent(QWheelEvent *e) {
  m_pointerMenuTicket = 0;
  if (e->modifiers().testFlag(Qt::ControlModifier))
    setZoom(m_zoom * std::pow(1.1, e->angleDelta().y() / 120.0));
  else if (e->modifiers().testFlag(Qt::ShiftModifier))
    setScrollX(m_scrollX - e->angleDelta().y() / 2.0);
  else if (!e->pixelDelta().isNull()) {
    setScrollY(m_scrollY - e->pixelDelta().y());
    setScrollX(m_scrollX - e->pixelDelta().x());
  } else {
    setScrollY(m_scrollY - e->angleDelta().y() / 2.0);
    setScrollX(m_scrollX - e->angleDelta().x() / 2.0);
  }
  e->accept();
}
void ModernDocumentView::inputMethodEvent(QInputMethodEvent *e) {
  if (qEnvironmentVariableIntValue("LM_INPUT_TRACE") == 1) {
    qInfo() << "Document IME" << "ready" << (m_session && m_session->ready())
            << "focus" << hasActiveFocus() << "preedit" << e->preeditString()
            << "commit" << e->commitString() << "replacement"
            << e->replacementStart() << e->replacementLength();
    for (const auto &attribute : e->attributes())
      qInfo() << "Document IME attribute" << int(attribute.type)
              << attribute.start << attribute.length;
  }
  if (!m_session || !m_session->ready()) {
    e->ignore();
    return;
  }
  for (const auto &attribute : e->attributes()) {
    if (attribute.type == QInputMethodEvent::Selection) {
      emit inputMethodRejected(
          QStringLiteral("LOK has no verified surrounding-selection setter"));
      e->ignore();
      return;
    }
  }
  // Cursor describes presentation inside preedit, not a mutation of the
  // surrounding document. Fcitx often places it before a converted candidate.
  // Do not discard valid composition/commit because LOK cannot position that
  // visual caret. Retain the requested presentation state; native glyph-range
  // geometry/format styling remains a documented Kit limitation.
  const bool replacement =
      e->replacementStart() != 0 || e->replacementLength() != 0;
  if (replacement) {
    QString reason;
    if (!validateReplacement(e, &reason)) {
      emit inputMethodRejected(reason);
      e->ignore();
      return;
    }
    if (!m_session->replaceTextContext(
            m_session->surroundingText(), m_session->cursorPosition(),
            e->replacementStart(), e->replacementLength(), e->commitString())) {
      e->ignore();
      return;
    }
  } else if (!e->commitString().isEmpty()) {
    m_session->composition(LOK_EXT_TEXTINPUT, e->commitString());
    m_session->composition(LOK_EXT_TEXTINPUT_END, {});
  } else if (e->preeditString().isEmpty() && !m_preedit.isEmpty()) {
    m_session->composition(LOK_EXT_TEXTINPUT, {});
    m_session->composition(LOK_EXT_TEXTINPUT_END, {});
  }
  m_preeditCursor = e->preeditString().size();
  m_preeditCursorVisible = true;
  for (const auto &attribute : e->attributes())
    if (attribute.type == QInputMethodEvent::Cursor) {
      m_preeditCursor =
          qBound(0, attribute.start, int(e->preeditString().size()));
      m_preeditCursorVisible = attribute.length != 0;
    }
  m_preedit = e->preeditString();
  if (!m_preedit.isEmpty())
    m_session->composition(LOK_EXT_TEXTINPUT, m_preedit);
  emit preeditChanged();
  updateInputMethod(Qt::ImQueryInput);
  e->accept();
}
bool ModernDocumentView::validateReplacement(QInputMethodEvent *e,
                                             QString *reason) const {
  const auto fail = [reason](const QString &message) {
    *reason = message;
    return false;
  };
  if (!m_session->textContextValid())
    return fail(QStringLiteral("No verified focused-paragraph context"));
  if (!m_preedit.isEmpty())
    return fail(QStringLiteral("Replacement during preedit is not supported"));
  if (m_session->cursorPosition() != m_session->anchorPosition())
    return fail(QStringLiteral(
        "Replacement with an existing selection is not supported"));
  const auto from = qint64(e->replacementStart());
  const auto length = qint64(e->replacementLength());
  const auto cursor = qint64(m_session->cursorPosition());
  const auto text = m_session->surroundingText();
  if (length < 0 || from > 0 || from + length < 0 || cursor + from < 0 ||
      cursor + from + length > text.size())
    return fail(QStringLiteral(
        "Only in-paragraph replacement spanning the cursor is supported"));
  const auto removed = text.mid(cursor + from, length);
  for (const auto character : removed)
    if (character.unicode() < 0x20 || character.unicode() > 0x7e)
      return fail(QStringLiteral(
          "Unicode replacement needs a verified UTF-16/grapheme range API"));
  return true;
}
QVariant ModernDocumentView::inputMethodQuery(Qt::InputMethodQuery q) const {
  // Qt surrounding text excludes preedit. The public LOK paragraph snapshot
  // does not identify the composition's native range, so do not guess a slice.
  const bool context =
      m_session && m_session->textContextValid() && m_preedit.isEmpty();
  const auto text = context ? m_session->surroundingText() : QString();
  const auto cursor = context ? m_session->cursorPosition() : 0;
  const auto anchor = context ? m_session->anchorPosition() : 0;
  if (!context && (q == Qt::ImSurroundingText || q == Qt::ImCurrentSelection ||
                   q == Qt::ImCursorPosition || q == Qt::ImAnchorPosition ||
                   q == Qt::ImTextBeforeCursor || q == Qt::ImTextAfterCursor))
    return QVariant(); // Unavailable context differs from a real empty
                       // paragraph.
  switch (q) {
  case Qt::ImEnabled:
    return m_session && m_session->ready() && !m_session->readOnly();
  case Qt::ImCursorRectangle:
    return m_caret;
  case Qt::ImAnchorRectangle:
    if (context && cursor != anchor) {
      auto rectangle = documentRectToItem(anchor < cursor ? m_selectionStart
                                                          : m_selectionEnd);
      if (rectangle.height() > 0) {
        rectangle.setWidth(qMax(1.5, rectangle.width()));
        return rectangle;
      }
      return QVariant(); // No invented anchor layout for an unavailable
                         // endpoint.
    }
    return m_caret;
  case Qt::ImHints:
    return int(Qt::ImhMultiLine);
  case Qt::ImSurroundingText:
    return text;
  case Qt::ImCurrentSelection:
    return text.mid(qMin(cursor, anchor), qAbs(cursor - anchor));
  case Qt::ImTextBeforeCursor:
    return text.left(cursor);
  case Qt::ImTextAfterCursor:
    return text.mid(cursor);
  case Qt::ImCursorPosition:
    return cursor;
  case Qt::ImAnchorPosition:
    return anchor;
  case Qt::ImAbsolutePosition:
    // LOK's position is relative to the focused paragraph, not the document.
    return QVariant();
  default:
    return QQuickItem::inputMethodQuery(q);
  }
}
void ModernDocumentView::touchEvent(QTouchEvent *e) {
  if (!m_session || !m_session->ready()) {
    m_input.cancel();
    e->ignore();
    return;
  }
  m_input.touch(e->type(), e->points());
  e->accept();
}
bool ModernDocumentView::event(QEvent *e) {
  if (e->type() == QEvent::TabletPress || e->type() == QEvent::TabletMove ||
      e->type() == QEvent::TabletRelease) {
    auto *tablet = static_cast<QTabletEvent *>(e);
    if (m_session && m_session->ready()) {
      m_input.stylus(e->type(), tablet->position(), tablet->pressure(),
                     tablet->pointerType());
      tablet->accept();
      return true;
    }
  }
  return QQuickItem::event(e);
}
void ModernDocumentView::updateCaret() {
  if (!m_session || !m_session->ready()) {
    m_caret = {};
    updateInputMethod(Qt::ImCursorRectangle);
    update();
    return;
  }
  m_caret = QRectF(origin() + m_session->caret().topLeft() * m_zoom / 15.0,
                   m_session->caret().size() * m_zoom / 15.0);
  m_caret.setWidth(qMax(1.5, m_caret.width()));
  updateInputMethod(Qt::ImCursorRectangle);
  update();
}
void ModernDocumentView::focusOutEvent(QFocusEvent *e) {
  m_navigationRevealTicket = 0;
  m_pointerMenuTicket = 0;
  if (m_graphicDragHandle) {
    cancelGraphicDrag();
  }
  m_input.cancel();
  if (!m_preedit.isEmpty() && m_session) {
    m_session->composition(LOK_EXT_TEXTINPUT, {});
    m_session->composition(LOK_EXT_TEXTINPUT_END, {});
    m_preedit.clear();
    m_preeditCursor = 0;
    m_preeditCursorVisible = true;
    emit preeditChanged();
  }
  QQuickItem::focusOutEvent(e);
  update();
}
void ModernDocumentView::dragEnterEvent(QDragEnterEvent *e) {
  if (e->mimeData()->hasUrls() || e->mimeData()->hasText())
    e->acceptProposedAction();
}
void ModernDocumentView::dropEvent(QDropEvent *e) {
  if (!m_session)
    return;
  if (e->mimeData()->hasUrls() && !e->mimeData()->urls().isEmpty()) {
    m_session->open(e->mimeData()->urls().first());
    emit dropReceived("file");
  } else if (e->mimeData()->hasText()) {
    m_session->paste(e->mimeData()->text());
    emit dropReceived("text");
  } else
    return;
  e->acceptProposedAction();
  forceActiveFocus();
}
} // namespace lm
