#include "PageColumnsState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>

namespace lm {
namespace {
QJsonObject findControl(const QJsonValue &value, const QString &id) {
  if (value.isObject()) {
    const auto object = value.toObject();
    if (object.value("id") == id)
      return object;
    for (auto it = object.begin(); it != object.end(); ++it) {
      const auto found = findControl(it.value(), id);
      if (!found.isEmpty())
        return found;
    }
  } else if (value.isArray()) {
    for (const auto &child : value.toArray()) {
      const auto found = findControl(child, id);
      if (!found.isEmpty())
        return found;
    }
  }
  return {};
}
} // namespace

QVariantMap pageColumnsDialogData(const QJsonObject &dialog, QString *error) {
  const auto fail = [&](const QString &reason) {
    if (error)
      *error = reason;
    return QVariantMap();
  };
  if (dialog.value("dialogid") != "ColumnDialog" ||
      dialog.value("jsontype") != "dialog" ||
      dialog.value("type") != "dialog" || !dialog.value("id").isDouble() ||
      !dialog.value("id").toVariant().toULongLong())
    return fail("LibreOffice returned an unsupported Columns dialog identity");

  bool okResponse = false, cancelResponse = false;
  for (const auto &value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    okResponse |= response.value("id") == "ok" &&
        response.value("response").toInt() == 1;
    cancelResponse |= response.value("id") == "cancel" &&
        response.value("response").toInt() == 0;
  }
  if (!okResponse || !cancelResponse)
    return fail("LibreOffice returned an unsupported Columns response contract");

  const auto countControl = findControl(dialog, "colsnf");
  const auto applyControl = findControl(dialog, "applytolb");
  const auto automaticWidth = findControl(dialog, "autowidth");
  if (countControl.value("type") != "formattedfield" ||
      countControl.value("enabled") != true ||
      !countControl.value("value").isDouble() ||
      !countControl.value("min").isDouble() ||
      !countControl.value("max").isDouble() ||
      applyControl.value("type") != "listbox" ||
      applyControl.value("enabled") != true ||
      automaticWidth.value("type") != "checkbox" ||
      !automaticWidth.value("checked").isBool())
    return fail("LibreOffice omitted the bounded Columns controls");

  const int count = countControl.value("value").toInt();
  const int minimum = countControl.value("min").toInt();
  const int maximum = countControl.value("max").toInt();
  const auto entries = applyControl.value("entries").toArray();
  const auto selected = applyControl.value("selectedEntries").toArray();
  bool selectedOk = false;
  const int selectedIndex = selected.size() == 1 && selected.first().isString()
      ? selected.first().toString().toInt(&selectedOk)
      : -1;
  const auto applyLabel = entries.size() == 1 && entries.first().isString()
      ? entries.first().toString() : QString();
  // v1 deliberately accepts only the unambiguous current-page-style
  // context. Selected text, section and frame modes expose additional apply
  // targets and remain disabled until they have their own typed contracts.
  if (minimum < 1 || maximum < minimum || maximum > 64 || count < minimum ||
      count > maximum || entries.size() != 1 || !selectedOk ||
      selectedIndex != 0 || applyLabel.isEmpty() || applyLabel.size() > 512 ||
      !automaticWidth.value("checked").toBool())
    return fail("Columns v1 requires one current page style with automatic width");

  return {{"count", count}, {"minimum", minimum}, {"maximum", maximum},
          {"applyLabel", applyLabel}, {"automaticWidth", true}};
}

bool pageColumnsDataValid(const QVariantMap &data) {
  bool countOk = false, minimumOk = false, maximumOk = false;
  const int count = data.value("count").toInt(&countOk);
  const int minimum = data.value("minimum").toInt(&minimumOk);
  const int maximum = data.value("maximum").toInt(&maximumOk);
  const auto label = data.value("applyLabel").toString();
  return data.size() == 5 && countOk && minimumOk && maximumOk &&
      minimum >= 1 && maximum >= minimum && maximum <= 64 &&
      count >= minimum && count <= maximum && !label.isEmpty() &&
      label.size() <= 512 && data.value("automaticWidth").toBool();
}

bool pageColumnsValuesEqual(const QVariantMap &left,
                            const QVariantMap &right) {
  return pageColumnsDataValid(left) && pageColumnsDataValid(right) &&
      left.value("count") == right.value("count") &&
      left.value("applyLabel") == right.value("applyLabel") &&
      left.value("automaticWidth") == right.value("automaticWidth");
}

QByteArray pageColumnsDialogAction(int count) {
  if (count < 1 || count > 3)
    return {};
  return QJsonDocument(QJsonObject{{"id", "colsnf"},
                                   {"type", "spinfield"},
                                   {"cmd", "change"},
                                   {"data", QString::number(count)}})
      .toJson(QJsonDocument::Compact);
}

PageColumnsWorkerState::PageColumnsWorkerState(QObject *parent)
    : QObject(parent), deadline(new QTimer(this)) {
  deadline->setSingleShot(true);
}

void PageColumnsWorkerState::reset() {
  deadline->stop();
  ticket = intent = contextGeneration = windowId = 0;
  data.clear();
  expected.clear();
  target.clear();
  paragraphBefore.clear();
  undoBefore = redoBefore = cursorBefore = selectionBefore = -1;
  mutationStarted = responseSent = dialogClosed = finishQueued = false;
  phase = Phase::None;
}

} // namespace lm
