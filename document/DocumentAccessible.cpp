#include "DocumentAccessible.h"
#include "ModernDocumentView.h"
#include <QAccessible>
#include <QAccessibleObject>
#include <QPointer>
#include <QQuickWindow>

namespace lm {
namespace {
constexpr auto paragraphObjectName = "lmFocusedAccessibleParagraph";

QString label(ModernDocumentView *view, const char *property,
              const QString &fallback) {
  const auto value = view ? view->property(property).toString() : QString();
  return value.isEmpty() ? fallback : value;
}

QRect screenRect(ModernDocumentView *view, const QRectF &local) {
  if (!view || !view->window() || local.isEmpty())
    return {};
  const auto scene = view->mapRectToScene(local).toAlignedRect();
  return scene.translated(view->window()->mapToGlobal(QPoint()));
}

class FocusedParagraphObject : public QObject {
public:
  explicit FocusedParagraphObject(ModernDocumentView *view)
      : QObject(view), m_view(view) {
    setObjectName(QLatin1String(paragraphObjectName));
    connect(view, &ModernDocumentView::sessionChanged, this,
            [this] { observeSession(); });
    connect(view, &ModernDocumentView::viewportChanged, this, [this] {
      if (!QAccessible::isActive())
        return;
      QAccessibleEvent event(m_view, QAccessible::LocationChanged);
      QAccessible::updateAccessibility(&event);
    });
    connect(view, &QQuickItem::activeFocusChanged, this, [this] {
      if (m_view && m_view->hasActiveFocus() && QAccessible::isActive()) {
        QAccessibleEvent event(this, QAccessible::Focus);
        QAccessible::updateAccessibility(&event);
      }
    });
    observeSession();
  }
  ModernDocumentView *view() const { return m_view; }
  DocumentSession *session() const {
    return m_view ? m_view->session() : nullptr;
  }
  bool validContext() const {
    const auto *s = session();
    return s && s->textContextValid();
  }
  QString content() const {
    return validContext() ? session()->surroundingText() : QString();
  }

private:
  void observeSession() {
    for (const auto &connection : m_connections)
      disconnect(connection);
    m_connections.clear();
    if (auto *s = session()) {
      m_connections.append(connect(s, &DocumentSession::textContextChanged,
                                   this, [this] { notifyContext(); }));
      m_connections.append(connect(s, &DocumentSession::changed, this,
                                   [this] { notifyContext(); }));
      m_connections.append(connect(s, &DocumentSession::destroyed, this,
                                   [this] { notifyContext(); }));
    }
    notifyContext();
  }
  void notifyContext() {
    const auto newText = content();
    const auto *s = session();
    const auto newCursor = validContext() ? s->cursorPosition() : -1;
    const auto newAnchor = validContext() ? s->anchorPosition() : -1;
    const bool newSelection =
        validContext() && s->textSelectionValid() && newCursor != newAnchor;
    if (QAccessible::isActive()) {
      if (newText != m_previousText) {
        // This stores only the previous focused paragraph for event diffs;
        // it never reconstructs or retains a second document text model.
        QAccessibleTextUpdateEvent event(this, 0, m_previousText, newText);
        event.setCursorPosition(qMax(0, newCursor));
        QAccessible::updateAccessibility(&event);
      }
      if (newCursor >= 0 && newCursor != m_previousCursor) {
        QAccessibleTextCursorEvent event(this, newCursor);
        QAccessible::updateAccessibility(&event);
      }
      if (newSelection != m_previousSelection ||
          (newSelection &&
           (newAnchor != m_previousAnchor || newCursor != m_previousCursor))) {
        QAccessibleTextSelectionEvent event(
            this, newSelection ? qMin(newAnchor, newCursor) : -1,
            newSelection ? qMax(newAnchor, newCursor) : -1);
        event.setCursorPosition(qMax(0, newCursor));
        QAccessible::updateAccessibility(&event);
      }
      if (validContext() != m_previousValid) {
        QAccessible::State changed;
        changed.disabled = true;
        QAccessibleStateChangeEvent event(this, changed);
        QAccessible::updateAccessibility(&event);
      }
    }
    m_previousText = newText;
    m_previousCursor = newCursor;
    m_previousAnchor = newAnchor;
    m_previousSelection = newSelection;
    m_previousValid = validContext();
  }
  QPointer<ModernDocumentView> m_view;
  QList<QMetaObject::Connection> m_connections;
  QString m_previousText;
  int m_previousCursor = -1, m_previousAnchor = -1;
  bool m_previousSelection = false;
  bool m_previousValid = false;
};

FocusedParagraphObject *paragraph(ModernDocumentView *view) {
  return view ? dynamic_cast<FocusedParagraphObject *>(
                    view->findChild<QObject *>(
                        QLatin1String(paragraphObjectName),
                        Qt::FindDirectChildrenOnly))
              : nullptr;
}

class DocumentCanvasAccessible final : public QAccessibleObject,
                                       public QAccessibleActionInterface {
public:
  explicit DocumentCanvasAccessible(ModernDocumentView *view)
      : QAccessibleObject(view) {}
  ModernDocumentView *view() const {
    return qobject_cast<ModernDocumentView *>(object());
  }
  QWindow *window() const override {
    return view() ? view()->window() : nullptr;
  }
  QAccessibleInterface *parent() const override {
    if (!view())
      return nullptr;
    for (auto *parent = view()->parentItem(); parent;
         parent = parent->parentItem()) {
      if (parent ==
          (view()->window() ? view()->window()->contentItem() : nullptr))
        break;
      if (auto *iface = QAccessible::queryAccessibleInterface(parent))
        return iface;
    }
    return QAccessible::queryAccessibleInterface(window());
  }
  int childCount() const override { return paragraph(view()) ? 1 : 0; }
  QAccessibleInterface *child(int index) const override {
    return index == 0 ? QAccessible::queryAccessibleInterface(paragraph(view()))
                      : nullptr;
  }
  int indexOfChild(const QAccessibleInterface *iface) const override {
    return iface && iface->object() == paragraph(view()) ? 0 : -1;
  }
  QAccessibleInterface *childAt(int, int) const override {
    // No paragraph bounds are exported by the public LOK snapshot API.
    return nullptr;
  }
  QAccessibleInterface *focusChild() const override {
    return view() && view()->hasActiveFocus() ? child(0) : nullptr;
  }
  QRect rect() const override {
    return view() ? screenRect(view(), view()->boundingRect()) : QRect();
  }
  QAccessible::Role role() const override { return QAccessible::Pane; }
  QAccessible::State state() const override {
    QAccessible::State s;
    const auto *v = view();
    s.invalid = !v;
    s.focusable = v && v->isEnabled();
    s.focused = v && v->hasActiveFocus();
    s.disabled =
        !v || !v->isEnabled() || !v->session() || !v->session()->ready();
    s.invisible =
        !v || !v->isVisible() || !v->window() || !v->window()->isVisible();
    s.busy = v && v->session() &&
        (v->session()->savePending() || v->session()->copyPending());
    return s;
  }
  QString text(QAccessible::Text kind) const override {
    if (kind == QAccessible::Name)
      return label(view(), "accessibleLabel", QObject::tr("Writer document"));
    if (kind == QAccessible::Description) {
      if (view() && view()->graphicHandlesVisible())
        return QObject::tr(
            "Selected image with eight draggable resize handles");
      return label(view(), "accessibleDescription",
                   QObject::tr("LibreOffice document canvas"));
    }
    if (kind == QAccessible::Help)
      return QObject::tr("Only the focused paragraph is exposed as text. Full "
                         "document accessibility is unavailable.");
    return {};
  }
  void *interface_cast(QAccessible::InterfaceType kind) override {
    return kind == QAccessible::ActionInterface
               ? static_cast<QAccessibleActionInterface *>(this)
               : nullptr;
  }
  QStringList actionNames() const override {
    return {setFocusAction(), scrollUpAction(), scrollDownAction(),
            scrollLeftAction(), scrollRightAction()};
  }
  void doAction(const QString &action) override {
    auto *v = view();
    if (!v || state().disabled)
      return;
    if (action == setFocusAction())
      v->forceActiveFocus(Qt::OtherFocusReason);
    else if (action == scrollUpAction())
      v->setScrollY(v->scrollY() - v->height() * 0.8);
    else if (action == scrollDownAction())
      v->setScrollY(v->scrollY() + v->height() * 0.8);
    else if (action == scrollLeftAction())
      v->setScrollX(v->scrollX() - v->width() * 0.8);
    else if (action == scrollRightAction())
      v->setScrollX(v->scrollX() + v->width() * 0.8);
  }
  QStringList keyBindingsForAction(const QString &) const override {
    return {};
  }
};

class FocusedParagraphAccessible final : public QAccessibleObject,
                                         public QAccessibleTextInterface,
                                         public QAccessibleActionInterface {
public:
  explicit FocusedParagraphAccessible(FocusedParagraphObject *paragraph)
      : QAccessibleObject(paragraph) {}
  FocusedParagraphObject *node() const {
    return dynamic_cast<FocusedParagraphObject *>(object());
  }
  ModernDocumentView *view() const { return node() ? node()->view() : nullptr; }
  DocumentSession *session() const {
    return node() ? node()->session() : nullptr;
  }
  QWindow *window() const override {
    return view() ? view()->window() : nullptr;
  }
  QAccessibleInterface *parent() const override {
    return QAccessible::queryAccessibleInterface(view());
  }
  int childCount() const override { return 0; }
  QAccessibleInterface *child(int) const override { return nullptr; }
  int indexOfChild(const QAccessibleInterface *) const override { return -1; }
  QRect rect() const override { return {}; }
  QAccessible::Role role() const override { return QAccessible::Paragraph; }
  QAccessible::State state() const override {
    QAccessible::State s;
    s.invalid = !node() || !view();
    s.readOnly = true; // Query subset: no offset based editing API is claimed.
    s.multiLine = true;
    s.focusable = view() && view()->isEnabled();
    s.focused = view() && view()->hasActiveFocus();
    s.disabled = !node() || !node()->validContext();
    s.invisible =
        !view() || !view()->isVisible() || !window() || !window()->isVisible();
    return s;
  }
  QString text(QAccessible::Text kind) const override {
    if (kind == QAccessible::Name)
      return label(view(), "accessibleParagraphLabel",
                   QObject::tr("Focused paragraph"));
    if (kind == QAccessible::Value)
      return node() ? node()->content() : QString();
    if (kind == QAccessible::Description || kind == QAccessible::Help)
      return QObject::tr("Current Writer paragraph only. Text and cursor "
                         "offsets are real; character geometry, attributes and "
                         "offset based selection changes are unavailable.");
    return {};
  }
  void *interface_cast(QAccessible::InterfaceType kind) override {
    if (kind == QAccessible::TextInterface)
      return static_cast<QAccessibleTextInterface *>(this);
    if (kind == QAccessible::ActionInterface)
      return static_cast<QAccessibleActionInterface *>(this);
    return nullptr;
  }
  int characterCount() const override {
    return node() ? node()->content().size() : 0;
  }
  QString text(int start, int end) const override {
    const auto value = node() ? node()->content() : QString();
    if (end == -1)
      end = value.size();
    if (start < 0 || end < start || end > value.size())
      return {};
    return value.mid(start, end - start);
  }
  int cursorPosition() const override {
    return node() && node()->validContext() ? session()->cursorPosition() : -1;
  }
  int selectionCount() const override {
    return node() && node()->validContext() &&
                   session()->textSelectionValid() &&
                   session()->cursorPosition() != session()->anchorPosition()
               ? 1
               : 0;
  }
  void selection(int index, int *start, int *end) const override {
    if (start)
      *start = -1;
    if (end)
      *end = -1;
    if (index != 0 || !selectionCount())
      return;
    if (start)
      *start = qMin(session()->cursorPosition(), session()->anchorPosition());
    if (end)
      *end = qMax(session()->cursorPosition(), session()->anchorPosition());
  }
  // LOK provides coordinates for setTextSelection, not paragraph offset
  // setters. Never emulate offset setters with guessed HOME / RIGHT key
  // sequences.
  void setCursorPosition(int) override {}
  void addSelection(int, int) override {}
  void setSelection(int, int, int) override {}
  void removeSelection(int) override {}
  QRect characterRect(int) const override { return {}; }
  int offsetAtPoint(const QPoint &) const override { return -1; }
  QString attributes(int, int *start, int *end) const override {
    if (start)
      *start = -1;
    if (end)
      *end = -1;
    return {};
  }
  QString textAtOffset(int offset, QAccessible::TextBoundaryType boundary,
                       int *start, int *end) const override {
    if (boundary == QAccessible::LineBoundary)
      return unknownBoundary(start, end); // No actual wrap layout available.
    return QAccessibleTextInterface::textAtOffset(resolveOffset(offset),
                                                  boundary, start, end);
  }
  QString textBeforeOffset(int offset, QAccessible::TextBoundaryType boundary,
                           int *start, int *end) const override {
    if (boundary == QAccessible::LineBoundary)
      return unknownBoundary(start, end);
    return QAccessibleTextInterface::textBeforeOffset(resolveOffset(offset),
                                                      boundary, start, end);
  }
  QString textAfterOffset(int offset, QAccessible::TextBoundaryType boundary,
                          int *start, int *end) const override {
    if (boundary == QAccessible::LineBoundary)
      return unknownBoundary(start, end);
    return QAccessibleTextInterface::textAfterOffset(resolveOffset(offset),
                                                     boundary, start, end);
  }
  void scrollToSubstring(int start, int end) override {
    // The real caret is the only known layout position. Arbitrary substring
    // scrolling remains unavailable until there is an engine layout query.
    const auto cursor = cursorPosition();
    if (view() && start >= 0 && end >= start && end <= characterCount() &&
        start == cursor && end == cursor)
      view()->revealCaret();
  }
  QStringList actionNames() const override { return {setFocusAction()}; }
  void doAction(const QString &action) override {
    if (view() && !state().disabled && action == setFocusAction())
      view()->forceActiveFocus(Qt::OtherFocusReason);
  }
  QStringList keyBindingsForAction(const QString &) const override {
    return {};
  }

private:
  int resolveOffset(int offset) const {
    return offset == -2 ? cursorPosition() : offset;
  }
  static QString unknownBoundary(int *start, int *end) {
    if (start)
      *start = -1;
    if (end)
      *end = -1;
    return {};
  }
};

QAccessibleInterface *documentFactory(const QString &, QObject *object) {
  if (auto *view = qobject_cast<ModernDocumentView *>(object))
    return new DocumentCanvasAccessible(view);
  if (auto *node = dynamic_cast<FocusedParagraphObject *>(object))
    return new FocusedParagraphAccessible(node);
  return nullptr;
}
} // namespace

void installDocumentAccessibility(ModernDocumentView *view) {
  static const bool installed = [] {
    QAccessible::installFactory(documentFactory);
    return true;
  }();
  Q_UNUSED(installed);
  if (!paragraph(view))
    new FocusedParagraphObject(view);
}
} // namespace lm
