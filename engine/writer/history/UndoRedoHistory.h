#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace lm {

inline constexpr qsizetype MaximumUndoRedoHistoryBytes = 1024 * 1024;
inline constexpr int MaximumUndoRedoHistoryEntries = 4096;

struct UndoRedoHistory {
  QStringList undo;
  QStringList redo;
  QString error;
};

UndoRedoHistory parseUndoRedoHistory(const QByteArray &undoPayload,
                                     const QByteArray &redoPayload,
                                     int undoCount, int redoCount);

QByteArray undoRedoStepArguments(const QString &commandId, int steps);

} // namespace lm
