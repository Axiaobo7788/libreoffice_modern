#include "ParagraphIndentState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>
#include <QtMath>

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

bool finiteNumber(const QVariantMap &data, const char *key) {
  bool ok = false;
  const double value = data.value(QString::fromLatin1(key)).toDouble(&ok);
  return ok && qIsFinite(value);
}
} // namespace

QVariantMap paragraphIndentDialogData(const QJsonObject &dialog,
                                      QString *error) {
  const auto fail = [&](const QString &reason) {
    if (error)
      *error = reason;
    return QVariantMap();
  };
  if (dialog.value("dialogid") != "ParagraphPropertiesDialog" ||
      dialog.value("jsontype") != "dialog" ||
      dialog.value("type") != "dialog" || !dialog.value("id").isDouble() ||
      !dialog.value("id").toVariant().toULongLong())
    return fail("LibreOffice returned an unsupported Paragraph dialog identity");
  bool okResponse = false, cancelResponse = false;
  for (const auto &value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    okResponse |= response.value("id") == "ok" &&
        response.value("response").toInt() == 1;
    cancelResponse |= response.value("id") == "cancel" &&
        response.value("response").toInt() == 0;
  }
  if (!okResponse || !cancelResponse)
    return fail("LibreOffice returned an unsupported Paragraph dialog response contract");

  QVariantMap result;
  const struct Field {
    const char *id;
    const char *value;
    const char *minimum;
    const char *maximum;
  } fields[] = {
      {"spinED_LEFTINDENT", "beforeText", "beforeMin", "beforeMax"},
      {"spinED_RIGHTINDENT", "afterText", "afterMin", "afterMax"},
      {"spinED_FLINEINDENT", "firstLine", "firstMin", "firstMax"},
  };
  for (const auto &field : fields) {
    const auto control = findControl(dialog, QString::fromLatin1(field.id));
    if (control.value("type") != "formattedfield" ||
        control.value("enabled") != true || !control.value("value").isDouble() ||
        !control.value("min").isDouble() || !control.value("max").isDouble())
      return fail(QStringLiteral("LibreOffice omitted Paragraph control %1")
                      .arg(QString::fromLatin1(field.id)));
    const double value = control.value("value").toDouble();
    const double minimum = control.value("min").toDouble();
    const double maximum = control.value("max").toDouble();
    if (!qIsFinite(value) || !qIsFinite(minimum) || !qIsFinite(maximum) ||
        minimum > maximum || value < minimum - 0.0001 ||
        value > maximum + 0.0001)
      return fail(QStringLiteral("LibreOffice returned invalid Paragraph control %1")
                      .arg(QString::fromLatin1(field.id)));
    result.insert(QString::fromLatin1(field.value), value);
    result.insert(QString::fromLatin1(field.minimum), minimum);
    result.insert(QString::fromLatin1(field.maximum), maximum);
  }
  result.insert("unit", QStringLiteral("in"));
  if (!paragraphIndentDataValid(result))
    return fail("LibreOffice returned invalid Paragraph indent values");
  if (error)
    error->clear();
  return result;
}

bool paragraphIndentDataValid(const QVariantMap &data) {
  if (data.size() != 10 || data.value("unit") != QStringLiteral("in"))
    return false;
  for (const auto key : {"beforeText", "afterText", "firstLine",
                         "beforeMin", "beforeMax", "afterMin", "afterMax",
                         "firstMin", "firstMax"})
    if (!finiteNumber(data, key))
      return false;
  for (const auto prefix : {"before", "after", "first"}) {
    const QString stem = QString::fromLatin1(prefix);
    const QString valueKey = stem == "first" ? "firstLine" : stem + "Text";
    const double value = data.value(valueKey).toDouble();
    const double minimum = data.value(stem + "Min").toDouble();
    const double maximum = data.value(stem + "Max").toDouble();
    if (minimum > maximum || value < minimum - 0.0001 ||
        value > maximum + 0.0001)
      return false;
  }
  return true;
}

bool paragraphIndentValuesEqual(const QVariantMap &left,
                                const QVariantMap &right) {
  if (!paragraphIndentDataValid(left) || !paragraphIndentDataValid(right))
    return false;
  for (const auto key : {"beforeText", "afterText", "firstLine"})
    if (qAbs(left.value(key).toDouble() - right.value(key).toDouble()) > 0.005)
      return false;
  return true;
}

QByteArray paragraphIndentArguments(const QVariantMap &data) {
  if (!paragraphIndentDataValid(data))
    return {};
  const auto hundredthMillimetres = [](double inches) {
    return qRound(inches * 2540.0);
  };
  return QJsonDocument(QJsonObject{
      {"LRSpace.TextLeftMargin",
       QJsonObject{{"type", "long"},
                   {"value", hundredthMillimetres(data.value("beforeText").toDouble())}}},
      {"LRSpace.RightMargin",
       QJsonObject{{"type", "long"},
                   {"value", hundredthMillimetres(data.value("afterText").toDouble())}}},
      {"LRSpace.FirstLineIndent",
       QJsonObject{{"type", "long"},
                   {"value", hundredthMillimetres(data.value("firstLine").toDouble())}}}})
      .toJson(QJsonDocument::Compact);
}

ParagraphIndentWorkerState::ParagraphIndentWorkerState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void ParagraphIndentWorkerState::reset() {
  deadline->stop();
  ticket = intent = contextGeneration = windowId = 0;
  data.clear();
  expected.clear();
  target.clear();
  paragraphBefore.clear();
  undoBefore = redoBefore = cursorBefore = selectionBefore = -1;
  mutationStarted = readback = responseSent = dialogClosed = finishQueued = false;
}

} // namespace lm
