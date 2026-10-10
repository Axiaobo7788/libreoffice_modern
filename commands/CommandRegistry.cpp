#include "CommandRegistry.h"
#include <QKeySequence>
namespace lm {
CommandRegistry::CommandRegistry(DocumentSession *session, QObject *parent)
    : QAbstractListModel(parent), m_session(session) {
  m_applicationShortcuts.insert(QKeySequence("Ctrl+O")[0].toCombined(),
                                "application.open");
  m_applicationShortcuts.insert(QKeySequence("Ctrl+Shift+P")[0].toCombined(),
                                "application.palette");
  struct Spec {
    const char *id, *label, *icon, *uno, *shortcut, *category;
    bool checkable = false;
  };
  const Spec specs[] = {
      {"writer.bold", "Bold", "bold", ".uno:Bold", "Ctrl+B", "Character", true},
      {"writer.italic", "Italic", "italic", ".uno:Italic", "Ctrl+I",
       "Character", true},
      {"writer.underline", "Underline", "underline", ".uno:Underline", "Ctrl+U",
       "Character", true},
      {"edit.undo", "Undo", "undo", ".uno:Undo", "Ctrl+Z", "Edit"},
      {"edit.redo", "Redo", "redo", ".uno:Redo", "Ctrl+Shift+Z", "Edit"},
      {"file.save", "Save", "save", ".uno:Save", "Ctrl+S", "File"},
      {"writer.alignLeft", "Align left", "align-left", ".uno:LeftPara",
       "Ctrl+L", "Paragraph", true},
      {"writer.alignCenter", "Center", "align-center", ".uno:CenterPara",
       "Ctrl+E", "Paragraph", true},
      {"writer.alignRight", "Align right", "align-right", ".uno:RightPara",
       "Ctrl+R", "Paragraph", true},
      {"writer.heading1", "Heading 1", "style", ".uno:StyleApply", "Ctrl+1",
       "Styles"},
      {"edit.selectAll", "Select all", "select-all", ".uno:SelectAll", "Ctrl+A",
       "Edit"},
      {"edit.copy", "Copy", "copy", ".uno:Copy", "Ctrl+C", "Edit"},
      {"edit.cut", "Cut", "cut", ".uno:Cut", "Ctrl+X", "Edit"},
      {"edit.paste", "Paste", "paste", ".uno:Paste", "Ctrl+V", "Edit"}};
  for (auto s : specs) {
    auto *c = new Command(this);
    c->id = s.id;
    c->label = s.label;
    c->icon = s.icon;
    c->uno = s.uno;
    c->shortcut = s.shortcut;
    c->category = s.category;
    c->checkable = s.checkable;
    c->context = "document";
    c->argumentsMetadata = "{}";
    if (c->id == "writer.heading1") {
      c->arguments = "{\"Style\":{\"type\":\"string\",\"value\":\"Heading "
                     "1\"},\"FamilyName\":{\"type\":\"string\",\"value\":"
                     "\"ParagraphStyles\"}}";
      c->argumentsMetadata = "Style: string; FamilyName: string";
    }
    m_commands.append(c);
    m_ids.insert(c->id, c);
    addShortcut(c->id, c->shortcut);
  }
  connect(session, &DocumentSession::changed, this, [this] {
    if (m_lastReady == m_session->ready())
      return;
    m_lastReady = m_session->ready();
    for (auto *c : m_commands) {
      c->enabled = m_session->ready() &&
                   (!m_session->readOnly() || c->id == "edit.copy" ||
                    c->id == "edit.selectAll");
      if (!c->enabled) {
        c->checked = false;
        c->value.clear();
      }
      emit c->stateChanged();
    }
  });
  connect(session, &DocumentSession::commandState, this,
          &CommandRegistry::state);
}
QVariant CommandRegistry::data(const QModelIndex &i, int role) const {
  return i.isValid() && i.row() < m_commands.size() && role == CommandRole
             ? QVariant::fromValue(m_commands[i.row()])
             : QVariant();
}
Command *CommandRegistry::get(const QString &id) const {
  return m_ids.value(id, nullptr);
}
bool CommandRegistry::trigger(const QString &id) {
  auto *c = get(id);
  if (!c || !c->enabled)
    return false;
  execute(c);
  return true;
}
void CommandRegistry::execute(Command *c) {
  const auto &id = c->id;
  if (id == "file.save")
    m_session->save();
  else if (id == "edit.copy" || id == "edit.cut")
    m_session->copy(id == "edit.cut");
  else if (id == "edit.paste")
    m_session->pasteClipboard();
  else if (!c->uno.isEmpty())
    m_session->command(c->uno, c->arguments);
  emit triggered(id);
}
void CommandRegistry::state(const QString &uno, const QString &value) {
  for (auto *c : m_commands)
    if (c->uno == uno) {
      c->value = value;
      if (value == "disabled")
        c->enabled = false;
      else if (value == "enabled")
        c->enabled = m_session->ready() &&
                     (!m_session->readOnly() || c->id == "edit.copy" ||
                      c->id == "edit.selectAll");
      else if (value == "true" || value == "false")
        c->checked = value == "true";
      emit c->stateChanged();
    }
}
bool CommandRegistry::addShortcut(const QString &id, const QString &sequence) {
  const auto key = QKeySequence(sequence);
  if (key.isEmpty() || key.count() != 1)
    return false;
  const auto combined = key[0].toCombined();
  if (m_applicationShortcuts.contains(combined)) {
    emit shortcutConflict(m_applicationShortcuts.value(combined), id);
    return false;
  }
  if (m_shortcuts.contains(combined)) {
    emit shortcutConflict(m_shortcuts.value(combined), id);
    return false;
  }
  m_shortcuts.insert(combined, id);
  return true;
}
bool CommandRegistry::dispatchKey(QKeyEvent *event) {
  const auto id = m_shortcuts.value(
      QKeyCombination(event->modifiers(), Qt::Key(event->key())).toCombined());
  auto *c = get(id);
  if (!c || !m_session->ready())
    return false;
  // A state callback can lag a preceding Ctrl+A or edit in the same key burst.
  // Keep keyboard intents on the ordered backend path: Core checks the actual
  // current state. UI surfaces still use trigger() and their enabled binding.
  // Falling back to LOK's raw Ctrl+C would update its internal clipboard only.
  execute(c);
  return true;
}
void CommandRegistry::addSyntheticCommands(int count) {
  if (count <= 0)
    return;
  beginInsertRows({}, m_commands.size(), m_commands.size() + count - 1);
  for (int i = 0; i < count; ++i) {
    auto *c = new Command(this);
    c->id = QString("stress.command.%1").arg(i);
    c->label = QString("Generated command %1").arg(i);
    c->icon = "test";
    c->category = "Synthetic";
    c->context = "document";
    c->enabled =
        m_session->ready() && (!m_session->readOnly() || c->id == "edit.copy" ||
                               c->id == "edit.selectAll");
    c->shortcut =
        QKeySequence(QKeyCombination(Qt::ControlModifier | Qt::AltModifier,
                                     Qt::Key(0xE000 + i)))
            .toString();
    m_commands.append(c);
    m_ids.insert(c->id, c);
    addShortcut(c->id, c->shortcut);
  }
  endInsertRows();
}
} // namespace lm
