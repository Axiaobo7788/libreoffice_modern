#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QVariantMap>

class QTimer;

namespace lm {

QVariantMap paragraphIndentDialogData(const QJsonObject &dialog,
                                      QString *error = nullptr);
bool paragraphIndentDataValid(const QVariantMap &data);
bool paragraphIndentCataloguesEqual(const QVariantMap &left,
                                    const QVariantMap &right);
bool paragraphIndentValuesEqual(const QVariantMap &left,
                                const QVariantMap &right,
                                bool compareTabStops = false);
QVariantMap paragraphWithAddedTabStop(const QVariantMap &data,
                                      int positionHundredths);
QVariantMap paragraphWithRemovedTabStop(const QVariantMap &data,
                                        int positionHundredths);
bool paragraphTabDeletionControlMatches(const QJsonObject &control,
                                        const QVariantMap &expectedTabs);
QVariantMap paragraphWithProportionalSpacing(const QVariantMap &data,
                                             int requestedPercent);
QVariantMap paragraphWithAbsoluteSpacing(const QVariantMap &data, int index,
                                           int requestedHundredths);
QList<QByteArray> paragraphIndentDialogActions(const QVariantMap &expected,
                                                const QVariantMap &target);

class ParagraphIndentWorkerState final : public QObject {
public:
  explicit ParagraphIndentWorkerState(QObject *parent);
  void reset();

  enum class Phase { None, Prepare, Mutate, Readback };

  quint64 ticket = 0;
  quint64 intent = 0;
  quint64 contextGeneration = 0;
  quint64 windowId = 0;
  QVariantMap data;
  QVariantMap expected;
  QVariantMap target;
  QList<QByteArray> actions;
  QByteArray paragraphBefore;
  int actionIndex = 0;
  int undoBefore = -1;
  int redoBefore = -1;
  int cursorBefore = -1;
  int selectionBefore = -1;
  bool tabDeletionConfirmed = false;
  bool mutationStarted = false;
  bool responseSent = false;
  bool dialogClosed = false;
  bool finishQueued = false;
  Phase phase = Phase::None;
  bool tabStopUpdate() const {
    return expected.value("tabStops") != target.value("tabStops");
  }
  bool removesTabStop() const {
    return expected.value("tabStops").toMap().value("positions").toList().size()
        == target.value("tabStops").toMap().value("positions").toList().size() + 1;
  }
  QTimer *deadline = nullptr;
};

} // namespace lm
