#include "ModernDocumentView.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QGuiApplication>
#include <QInputMethod>
#include <QMimeData>
#include <QQuickWindow>
#include <QSGSimpleRectNode>
#include <QSGSimpleTextureNode>
#include <QTimer>
#include <cmath>
namespace lm {
namespace {
class TileNode : public QSGSimpleTextureNode {
public:
  QString key;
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
    : QQuickItem(parent) {
  setFlag(ItemHasContents);
  setFlag(ItemAcceptsInputMethod);
  setFlag(ItemAcceptsDrops);
  setAcceptedMouseButtons(Qt::AllButtons);
  setActiveFocusOnTab(true);
  setClip(true);
  connect(this, &QQuickItem::windowChanged, this,
          [this] { scheduleRefresh(); });
}
void ModernDocumentView::setSession(DocumentSession *s) {
  if (m_session == s)
    return;
  if (m_session)
    disconnect(m_session, nullptr, this, nullptr);
  m_session = s;
  if (s) {
    connect(s, &DocumentSession::invalidated, this,
            &ModernDocumentView::scheduleRefresh);
    connect(s, &DocumentSession::tilesChanged, this,
            &ModernDocumentView::scheduleRefresh);
    connect(s, &DocumentSession::changed, this, [this] {
      if (!m_session->ready()) {
        m_selections.clear();
        if (!m_preedit.isEmpty()) {
          m_preedit.clear();
          QGuiApplication::inputMethod()->reset();
          emit preeditChanged();
        }
      }
      emit viewportChanged();
      scheduleRefresh();
    });
    connect(s, &DocumentSession::caretChanged, this,
            &ModernDocumentView::updateCaret);
    connect(s, &DocumentSession::selectionGeometry, this,
            [this](const QByteArray &bytes) {
              m_selections.clear();
              for (auto p : bytes.split(';')) {
                auto v = p.split(',');
                if (v.size() == 4)
                  m_selections.append(QRectF(v[0].toDouble(), v[1].toDouble(),
                                             v[2].toDouble(), v[3].toDouble()));
              }
              update();
            });
    connect(s, &QObject::destroyed, this, [this] {
      m_session = nullptr;
      m_tiles.clear();
      update();
      emit sessionChanged();
    });
  }
  emit sessionChanged();
  scheduleRefresh();
}
qreal ModernDocumentView::contentHeight() const {
  return m_session ? m_session->documentSize().height() * m_zoom / 15.0 + 32
                   : 0;
}
QPointF ModernDocumentView::origin() const {
  auto docWidth =
      m_session ? m_session->documentSize().width() * m_zoom / 15.0 : 0;
  return {qMax(16.0, (width() - docWidth) / 2.0) - m_scrollX, 16 - m_scrollY};
}
QPoint ModernDocumentView::twips(QPointF p) const {
  auto t = (p - origin()) * (15.0 / m_zoom);
  return {qRound(t.x()), qRound(t.y())};
}
void ModernDocumentView::zoomToFit() {
  if (m_session && m_session->ready() && m_session->documentSize().width() > 0)
    setZoom((width() - 32) * 15.0 / m_session->documentSize().width());
}
void ModernDocumentView::setZoom(qreal z) {
  z = qBound(0.25, z, 3.0);
  if (qFuzzyCompare(z, m_zoom))
    return;
  m_scrollY = (m_scrollY + height() / 2) * z / m_zoom - height() / 2;
  m_zoom = z;
  m_scrollY = qBound(0.0, m_scrollY, qMax(0.0, contentHeight() - height()));
  emit viewportChanged();
  scheduleRefresh();
  updateCaret();
}
void ModernDocumentView::setScrollY(qreal y) {
  y = qBound(0.0, y, qMax(0.0, contentHeight() - height()));
  if (qFuzzyCompare(y, m_scrollY))
    return;
  m_scrollY = y;
  emit viewportChanged();
  scheduleRefresh();
  updateInputMethod(Qt::ImCursorRectangle);
}
void ModernDocumentView::setScrollX(qreal x) {
  const auto w =
      m_session ? m_session->documentSize().width() * m_zoom / 15.0 : 0;
  x = qBound(0.0, x, qMax(0.0, w + 32 - width()));
  if (qFuzzyCompare(x, m_scrollX))
    return;
  m_scrollX = x;
  emit viewportChanged();
  scheduleRefresh();
  updateInputMethod(Qt::ImCursorRectangle);
}
void ModernDocumentView::geometryChange(const QRectF &n, const QRectF &o) {
  QQuickItem::geometryChange(n, o);
  setScrollY(m_scrollY);
  setScrollX(m_scrollX);
  scheduleRefresh();
  emit viewportChanged();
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
  const int tileTwips = qMax(1, qRound(256 / scale));
  const auto start = twips(QPointF(0, 0)),
             end = twips(QPointF(width(), height()));
  const auto size = m_session->documentSize();
  const auto base = origin();
  QList<TileRequest> missing;
  for (int y = qMax(0, start.y() / tileTwips) * tileTwips;
       y < qMin(size.height(), end.y() + 1); y += tileTwips)
    for (int x = qMax(0, start.x() / tileTwips) * tileTwips;
         x < qMin(size.width(), end.x() + 1); x += tileTwips) {
      const auto key = QString("%1/%2/%3/%4/%5/%6")
                           .arg(m_session->revision())
                           .arg(tileTwips)
                           .arg(dpr)
                           .arg(x)
                           .arg(y)
                           .arg(qRound(256 * dpr));
      auto image = m_session->tile(key);
      const QRect area(x, y, tileTwips, tileTwips);
      if (image.isNull())
        missing.append(
            {key, area, QSize(qRound(256 * dpr), qRound(256 * dpr))});
      m_tiles.append({key,
                      QRectF(base + QPointF(x, y) * scale,
                             QSizeF(tileTwips * scale, tileTwips * scale)),
                      image});
    }
  m_session->setViewport(QRect(start, end),
                         QSize(qRound(256 * dpr), qRound(256 * dpr)),
                         QSize(tileTwips, tileTwips));
  if (!missing.isEmpty())
    m_session->requestTiles(missing);
  m_caret = QRectF(base + m_session->caret().topLeft() * scale,
                   m_session->caret().size() * scale);
  m_caret.setWidth(qMax(1.5, m_caret.width()));
  update();
  emit frameChanged();
}
QSGNode *ModernDocumentView::updatePaintNode(QSGNode *old,
                                             UpdatePaintNodeData *) {
  auto *root = old ? old : new QSGNode;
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
      node->setTexture(window()->createTextureFromImage(t.image));
      node->setOwnsTexture(true);
      node->setFiltering(QSGTexture::Linear);
      root->appendChildNode(node);
    }
    node->setRect(t.rect);
  }
  for (auto *node : existing) {
    root->removeChildNode(node);
    delete node;
  }
  for (const auto &r : m_selections) {
    auto *n =
        new QSGSimpleRectNode(QRectF(origin() + r.topLeft() * m_zoom / 15.0,
                                     r.size() * m_zoom / 15.0),
                              QColor(45, 110, 200, 65));
    root->appendChildNode(n);
  }
  if (hasActiveFocus() && m_session && m_session->ready() &&
      !m_caret.isEmpty()) {
    auto r = m_caret;
    r.setWidth(qMax(1.5, r.width()));
    root->appendChildNode(new QSGSimpleRectNode(r, QColor("#204d80")));
  }
  return root;
}
void ModernDocumentView::postKey(QKeyEvent *e, int type) {
  if (!m_session || !m_session->ready()) {
    e->ignore();
    return;
  }
  auto codes = e->text().toUcs4();
  m_session->key(type, codes.isEmpty() ? 0 : int(codes[0]),
                 keycode(e->key()) | modifiers(e->modifiers()));
  e->accept();
}
void ModernDocumentView::keyPressEvent(QKeyEvent *e) {
  if (e->key() == Qt::Key_Menu ||
      (e->key() == Qt::Key_F10 && e->modifiers() == Qt::ShiftModifier)) {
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
  if (!m_session || !m_session->ready()) {
    e->ignore();
    return;
  }
  const auto b = e->buttons() | e->button();
  int buttons = (b.testFlag(Qt::LeftButton) ? 1 : 0) |
                (b.testFlag(Qt::MiddleButton) ? 4 : 0) |
                (b.testFlag(Qt::RightButton) ? 2 : 0);
  m_session->mouse(type, twips(e->position()), count, buttons,
                   modifiers(e->modifiers()));
  e->accept();
}
void ModernDocumentView::mousePressEvent(QMouseEvent *e) {
  forceActiveFocus(Qt::MouseFocusReason);
  QGuiApplication::inputMethod()->show();
  if (e->button() == Qt::RightButton)
    emit contextMenuRequested(e->position());
  postMouse(e, LOK_MOUSEEVENT_MOUSEBUTTONDOWN);
}
void ModernDocumentView::mouseReleaseEvent(QMouseEvent *e) {
  postMouse(e, LOK_MOUSEEVENT_MOUSEBUTTONUP);
}
void ModernDocumentView::mouseMoveEvent(QMouseEvent *e) {
  postMouse(e, LOK_MOUSEEVENT_MOUSEMOVE);
}
void ModernDocumentView::mouseDoubleClickEvent(QMouseEvent *e) {
  postMouse(e, LOK_MOUSEEVENT_MOUSEBUTTONDOWN, 2);
}
void ModernDocumentView::wheelEvent(QWheelEvent *e) {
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
  if (!m_session || !m_session->ready()) {
    e->ignore();
    return;
  }
  if (!e->commitString().isEmpty()) {
    m_session->composition(LOK_EXT_TEXTINPUT, e->commitString());
    m_session->composition(LOK_EXT_TEXTINPUT_END, {});
  } else if (e->preeditString().isEmpty() && !m_preedit.isEmpty()) {
    m_session->composition(LOK_EXT_TEXTINPUT, {});
    m_session->composition(LOK_EXT_TEXTINPUT_END, {});
  }
  m_preedit = e->preeditString();
  if (!m_preedit.isEmpty())
    m_session->composition(LOK_EXT_TEXTINPUT, m_preedit);
  emit preeditChanged();
  updateInputMethod(Qt::ImQueryInput);
  e->accept();
}
QVariant ModernDocumentView::inputMethodQuery(Qt::InputMethodQuery q) const {
  switch (q) {
  case Qt::ImEnabled:
    return m_session && m_session->ready();
  case Qt::ImCursorRectangle:
    return m_caret;
  case Qt::ImAnchorRectangle:
    return m_caret;
  case Qt::ImHints:
    return int(Qt::ImhMultiLine);
  case Qt::ImSurroundingText:
  case Qt::ImCurrentSelection:
    return QString();
  case Qt::ImCursorPosition:
  case Qt::ImAnchorPosition:
    return 0;
  default:
    return QQuickItem::inputMethodQuery(q);
  }
}
void ModernDocumentView::updateCaret() {
  if (!m_session)
    return;
  m_caret = QRectF(origin() + m_session->caret().topLeft() * m_zoom / 15.0,
                   m_session->caret().size() * m_zoom / 15.0);
  m_caret.setWidth(qMax(1.5, m_caret.width()));
  updateInputMethod(Qt::ImCursorRectangle);
  update();
}
void ModernDocumentView::focusOutEvent(QFocusEvent *e) {
  if (!m_preedit.isEmpty() && m_session) {
    m_session->composition(LOK_EXT_TEXTINPUT, {});
    m_session->composition(LOK_EXT_TEXTINPUT_END, {});
    m_preedit.clear();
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
