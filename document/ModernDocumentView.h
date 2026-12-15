#pragma once
#include "DocumentInputAdapter.h"
#include "DocumentSession.h"
#include "commands/CommandRegistry.h"
#include <QQuickItem>
namespace lm {
class ModernDocumentView : public QQuickItem {
  Q_OBJECT
  Q_PROPERTY(lm::DocumentSession *session READ session WRITE setSession NOTIFY
                 sessionChanged)
  Q_PROPERTY(lm::CommandRegistry *commands MEMBER m_commands)
  Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY viewportChanged)
  Q_PROPERTY(qreal scrollY READ scrollY WRITE setScrollY NOTIFY viewportChanged)
  Q_PROPERTY(qreal scrollX READ scrollX WRITE setScrollX NOTIFY viewportChanged)
  Q_PROPERTY(qreal documentTopMargin READ documentTopMargin WRITE
                 setDocumentTopMargin NOTIFY viewportChanged)
  Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY viewportChanged)
  Q_PROPERTY(qreal documentOriginX READ documentOriginX NOTIFY viewportChanged)
  Q_PROPERTY(qreal documentOriginY READ documentOriginY NOTIFY viewportChanged)
  Q_PROPERTY(qreal documentTwipScale READ documentTwipScale NOTIFY viewportChanged)
  Q_PROPERTY(qreal documentWidth READ documentWidth NOTIFY viewportChanged)
  Q_PROPERTY(bool wholePageZoomAvailable READ wholePageZoomAvailable NOTIFY
                 viewportChanged)
  Q_PROPERTY(bool optimalZoomAvailable READ optimalZoomAvailable NOTIFY
                 viewportChanged)
  Q_PROPERTY(QString preedit READ preedit NOTIFY preeditChanged)
  Q_PROPERTY(int preeditCursorPosition READ preeditCursorPosition NOTIFY
                 preeditChanged)
  Q_PROPERTY(
      bool preeditCursorVisible READ preeditCursorVisible NOTIFY preeditChanged)
  Q_PROPERTY(int visibleTileCount READ visibleTileCount NOTIFY frameChanged)
  Q_PROPERTY(bool selectionHandlesVisible READ selectionHandlesVisible NOTIFY
                 selectionHandlesChanged)
  Q_PROPERTY(QRectF selectionStartHandle READ selectionStartHandle NOTIFY
                 selectionHandlesChanged)
  Q_PROPERTY(QRectF selectionEndHandle READ selectionEndHandle NOTIFY
                 selectionHandlesChanged)
  Q_PROPERTY(bool graphicHandlesVisible READ graphicHandlesVisible NOTIFY
                 graphicHandlesChanged)
  Q_PROPERTY(QRectF graphicSelectionRectangle READ graphicSelectionRectangle
                 NOTIFY graphicHandlesChanged)
  Q_PROPERTY(QColor selectionColor READ selectionColor WRITE setSelectionColor
                 NOTIFY visualStyleChanged)
  Q_PROPERTY(QColor caretColor READ caretColor WRITE setCaretColor NOTIFY
                 visualStyleChanged)
public:
  explicit ModernDocumentView(QQuickItem *parent = nullptr);
  DocumentSession *session() const { return m_session; }
  void setSession(DocumentSession *session);
  qreal zoom() const { return m_zoom; }
  qreal scrollY() const { return m_scrollY; }
  qreal scrollX() const { return m_scrollX; }
  qreal documentTopMargin() const { return m_documentTopMargin; }
  qreal contentHeight() const;
  qreal documentOriginX() const { return origin().x(); }
  qreal documentOriginY() const { return origin().y(); }
  qreal documentTwipScale() const { return m_zoom / 15.0; }
  qreal documentWidth() const;
  bool wholePageZoomAvailable() const;
  bool optimalZoomAvailable() const;
  QString preedit() const { return m_preedit; }
  int preeditCursorPosition() const { return m_preeditCursor; }
  bool preeditCursorVisible() const { return m_preeditCursorVisible; }
  int visibleTileCount() const { return m_tiles.size(); }
  bool visibleTilesReady() const {
    if (m_refreshScheduled || m_tiles.isEmpty() || !m_session ||
        !m_session->ready() || m_session->pendingTileCount() != 0)
      return false;
    for (const auto &tile : m_tiles)
      if (tile.image.isNull())
        return false;
    return true;
  }
  void setZoom(qreal zoom);
  void setScrollY(qreal y);
  void setScrollX(qreal x);
  void setDocumentTopMargin(qreal margin);
  QRectF caretItemRectangle() const { return m_caret; }
  QPointF documentToItem(QPointF point) const;
  QRectF documentRectToItem(QRectF rect) const;
  bool selectionHandlesVisible() const;
  QRectF selectionStartHandle() const;
  QRectF selectionEndHandle() const;
  bool graphicHandlesVisible() const;
  QRectF graphicSelectionRectangle() const;
  void revealCaret();
  QColor selectionColor() const { return m_selectionColor; }
  QColor caretColor() const { return m_caretColor; }
  void setSelectionColor(QColor color);
  void setCaretColor(QColor color);
  QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void zoomToPageWidth();
  Q_INVOKABLE void zoomToFit();
  Q_INVOKABLE void zoomToOptimal();
signals:
  void sessionChanged();
  void viewportChanged();
  void preeditChanged();
  void frameChanged();
  void contextMenuRequested(QPointF position);
  void imageContextMenuRequested(QPointF position);
  void dropReceived(QString kind);
  void inputMethodRejected(QString reason);
  void selectionHandlesChanged();
  void graphicHandlesChanged();
  void stylusRecognized(qreal pressure, int pointerType);
  void visualStyleChanged();

protected:
  QSGNode *updatePaintNode(QSGNode *, UpdatePaintNodeData *) override;
  void geometryChange(const QRectF &, const QRectF &) override;
  void keyPressEvent(QKeyEvent *) override;
  void keyReleaseEvent(QKeyEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseDoubleClickEvent(QMouseEvent *) override;
  void wheelEvent(QWheelEvent *) override;
  void inputMethodEvent(QInputMethodEvent *) override;
  void focusOutEvent(QFocusEvent *) override;
  void dragEnterEvent(QDragEnterEvent *) override;
  void dropEvent(QDropEvent *) override;
  void touchEvent(QTouchEvent *) override;
  bool event(QEvent *) override;

private:
  struct VisibleTile {
    QString key;
    QRectF rect;
    QImage image;
  };
  QPointF origin() const;
  QPoint twips(QPointF position) const;
  void scheduleRefresh();
  void postMouse(QMouseEvent *, int type, int count = 1);
  void postKey(QKeyEvent *, int type);
  void updateCaret();
  void revealDocumentRectangle(QRectF rectangle, bool pageLayoutCaret = false);
  void updateSelectionHandles();
  void updateGraphicHandles();
  void cancelGraphicDrag();
  QRectF selectedImageContextRectangle() const;
  QList<QRectF> graphicHandleTargets() const;
  QRectF graphicDragPreview() const;
  void setZoomAt(qreal zoom, QPointF position);
  QRectF optimalTextExtent() const;
  void clickDocument(QPointF position, int count);
  bool validateReplacement(QInputMethodEvent *, QString *reason) const;
  DocumentSession *m_session = nullptr;
  CommandRegistry *m_commands = nullptr;
  qreal m_zoom = 1, m_scrollY = 0, m_scrollX = 0;
  qreal m_documentTopMargin = 16;
  bool m_refreshScheduled = false;
  quint64 m_nextNavigationTicket = 0, m_navigationRevealTicket = 0;
  QString m_preedit;
  int m_preeditCursor = 0;
  bool m_preeditCursorVisible = true;
  QList<VisibleTile> m_tiles;
  QList<QRectF> m_selections;
  QRectF m_caret;
  QRectF m_lastNativeCaret;
  QSize m_lastDocumentSize;
  QRectF m_selectionStart, m_selectionEnd;
  bool m_touchSelection = false;
  quint64 m_pointerMenuSerial = 0;
  quint64 m_pointerMenuTicket = 0;
  QPointF m_pointerMenuPosition;
  int m_graphicDragHandle = 0;
  quint64 m_graphicDragEpoch = 0, m_graphicDragGeneration = 0;
  QString m_graphicDragId;
  QPoint m_graphicDragStart, m_graphicDragEnd;
  QRectF m_graphicDragBounds;
  QColor m_selectionColor{45, 110, 200, 65}, m_caretColor{"#204d80"};
  DocumentInputAdapter m_input;
};
} // namespace lm
