// Disposable M1 probe only. Requires the private offscreen clipboard,
// a controlled plain-text payload, and the paste-access overlay.
#pragma once
#include "commands/CommandRegistry.h"
#include <QSignalSpy>

namespace lm::spike {
inline bool pasteWithheld(DocumentSession &session, CommandRegistry &commands) {
    if (!session.ready() || session.clipboardWriteAllowed() || session.dirty() ||
        session.plainTextPasteAvailable() || !commands.pasteSpecialFormats().isEmpty())
        return false;
    QSignalSpy actions(&commands, &CommandRegistry::triggered);
    const auto epoch = session.documentEpoch();
    for (auto id : {"edit.paste", "edit.pasteUnformatted", "edit.pasteSpecial"}) {
        const auto *entry = commands.get(id);
        if (!entry || entry->enabled || commands.trigger(id))
            return false;
    }
    QKeyEvent key(QEvent::KeyPress, Qt::Key_V, Qt::ControlModifier);
    QKeyEvent special(QEvent::KeyPress, Qt::Key_V, Qt::ControlModifier | Qt::ShiftModifier);
    if (!commands.dispatchKey(&key) || !commands.dispatchKey(&special) || !actions.isEmpty())
        return false;
    session.pasteClipboard();
    return !session.pastePlainClipboard(epoch) && !session.dirty() &&
           session.documentEpoch() == epoch && session.ready();
}
} // namespace lm::spike
