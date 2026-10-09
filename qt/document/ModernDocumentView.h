#pragma once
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
  Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY viewportChanged)
  Q_PROPERTY(QString preedit READ preedit NOTIFY preeditChanged)
  Q_PROPERTY(int visibleTileCount READ visibleTileCount NOTIFY frameChanged)
public:
  explicit ModernDocumentView(QQuickItem *parent = nullptr);
  DocumentSession *session() const { return m_session; }
  void setSession(DocumentSession *session);
  qreal zoom() const { return m_zoom; }
  qreal scrollY() const { return m_scrollY; }
  qreal scrollX() const { return m_scrollX; }
  qreal contentHeight() const;
  QString preedit() const { return m_preedit; }
  int visibleTileCount() const { return m_tiles.size(); }
  void setZoom(qreal zoom);
  void setScrollY(qreal y);
  void setScrollX(qreal x);
  QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void zoomToFit();
signals:
  void sessionChanged();
  void viewportChanged();
  void preeditChanged();
  void frameChanged();
  void contextMenuRequested(QPointF position);
  void dropReceived(QString kind);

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
  DocumentSession *m_session = nullptr;
  CommandRegistry *m_commands = nullptr;
  qreal m_zoom = 1, m_scrollY = 0, m_scrollX = 0;
  bool m_refreshScheduled = false;
  QString m_preedit;
  QList<VisibleTile> m_tiles;
  QList<QRectF> m_selections;
  QRectF m_caret;
};
} // namespace lm
