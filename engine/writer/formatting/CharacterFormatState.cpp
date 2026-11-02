#include "CharacterFormatState.h"

#include <QChar>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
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

bool safeText(const QString &text, int maximum = 256) {
  if (text.size() > maximum)
    return false;
  for (const auto character : text)
    if (character.category() == QChar::Other_Control)
      return false;
  return true;
}

QStringList stringEntries(const QJsonArray &array, int maximum) {
  if (array.isEmpty() || array.size() > maximum)
    return {};
  QStringList result;
  QSet<QString> unique;
  for (const auto &value : array) {
    if (!value.isString() || value.toString().isEmpty() ||
        !safeText(value.toString()) || unique.contains(value.toString()))
      return {};
    unique.insert(value.toString());
    result.append(value.toString());
  }
  return result;
}

int selectedIndex(const QJsonObject &control, const QStringList &entries) {
  const auto selected = control.value("selectedEntries").toArray();
  if (selected.size() != 1 || !selected.first().isString())
    return -1;
  bool ok = false;
  const int index = selected.first().toString().toInt(&ok);
  return ok && index >= 0 && index < entries.size() ? index : -1;
}

bool listValid(const QStringList &values, int maximum) {
  if (values.isEmpty() || values.size() > maximum)
    return false;
  QSet<QString> unique;
  for (const auto &value : values) {
    if (value.isEmpty() || !safeText(value) || unique.contains(value))
      return false;
    unique.insert(value);
  }
  return true;
}

bool fieldValid(const QVariantMap &data, const char *valueKey,
                const char *listKey, const char *indexKey, int maximum) {
  const auto value = data.value(QString::fromLatin1(valueKey)).toString();
  const auto values = data.value(QString::fromLatin1(listKey)).toStringList();
  bool indexOk = false;
  const int index = data.value(QString::fromLatin1(indexKey)).toInt(&indexOk);
  if (!indexOk || !safeText(value) || !listValid(values, maximum) ||
      index < -1 || index >= values.size())
    return false;
  return index < 0 ? value.isEmpty() : value == values.at(index);
}

QByteArray action(const QString &id, const QString &type,
                  const QString &command, const QString &data) {
  return QJsonDocument(QJsonObject{{"id", id}, {"type", type},
                                   {"cmd", command}, {"data", data}})
      .toJson(QJsonDocument::Compact);
}

} // namespace

QVariantMap characterFormatDialogData(const QJsonObject &dialog,
                                      QString *error) {
  const auto fail = [&](const QString &reason) {
    if (error)
      *error = reason;
    return QVariantMap();
  };
  if (dialog.value("dialogid") != "CharacterPropertiesDialog" ||
      dialog.value("jsontype") != "dialog" ||
      dialog.value("type") != "dialog" || !dialog.value("id").isDouble() ||
      !dialog.value("id").toVariant().toULongLong())
    return fail("LibreOffice returned an unsupported Character dialog identity");

  bool okResponse = false;
  bool cancelResponse = false;
  for (const auto &value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    okResponse |= response.value("id") == "ok" &&
        response.value("response").toInt() == 1;
    cancelResponse |= response.value("id") == "cancel" &&
        response.value("response").toInt() == 0;
  }
  if (!okResponse || !cancelResponse)
    return fail("LibreOffice returned an unsupported Character dialog response contract");

  const auto nameEdit = findControl(dialog, "edWestFontName");
  const auto nameTree = findControl(dialog, "trWestFontName");
  const auto styleBox = findControl(dialog, "cbWestStyle");
  const auto sizeBox = findControl(dialog, "cbWestSize");
  if (nameEdit.value("type") != "edit" ||
      nameEdit.value("enabled") != true ||
      nameTree.value("type") != "treelistbox" ||
      nameTree.value("enabled") != true ||
      styleBox.value("type") != "combobox" ||
      styleBox.value("enabled") != true ||
      sizeBox.value("type") != "combobox" ||
      sizeBox.value("enabled") != true)
    return fail("LibreOffice omitted an enabled Character Font control");

  QStringList names;
  QSet<QString> uniqueNames;
  const auto nameEntries = nameTree.value("entries").toArray();
  if (nameEntries.isEmpty() || nameEntries.size() > 4096)
    return fail("LibreOffice returned an invalid Character font catalogue");
  for (int expectedRow = 0; expectedRow < nameEntries.size(); ++expectedRow) {
    const auto entry = nameEntries.at(expectedRow).toObject();
    const auto name = entry.value("text").toString();
    if (entry.value("row").toInt(-1) != expectedRow || name.isEmpty() ||
        !safeText(name) || uniqueNames.contains(name))
      return fail("LibreOffice returned an invalid Character font row");
    names.append(name);
    uniqueNames.insert(name);
  }

  const auto styles = stringEntries(styleBox.value("entries").toArray(), 128);
  const auto sizes = stringEntries(sizeBox.value("entries").toArray(), 256);
  if (styles.isEmpty() || sizes.isEmpty())
    return fail("LibreOffice returned an invalid Character style or size catalogue");

  const auto name = nameEdit.value("text").toString();
  const auto style = styleBox.value("text").toString();
  const auto size = sizeBox.value("text").toString();
  const int nameIndex = name.isEmpty() ? -1 : names.indexOf(name);
  const int styleIndex = style.isEmpty() ? -1 : selectedIndex(styleBox, styles);
  const int sizeIndex = size.isEmpty() ? -1 : selectedIndex(sizeBox, sizes);
  if (!safeText(name) || !safeText(style) || !safeText(size) ||
      (!name.isEmpty() && nameIndex < 0) ||
      (!style.isEmpty() && (styleIndex < 0 || styles.at(styleIndex) != style)) ||
      (!size.isEmpty() && (sizeIndex < 0 || sizes.at(sizeIndex) != size)))
    return fail("LibreOffice returned inconsistent Character Font selections");

  QVariantMap result{{"fontName", name},
                     {"fontNames", names},
                     {"fontNameIndex", nameIndex},
                     {"fontStyle", style},
                     {"fontStyles", styles},
                     {"fontStyleIndex", styleIndex},
                     {"fontSize", size},
                     {"fontSizes", sizes},
                     {"fontSizeIndex", sizeIndex}};
  if (!characterFormatDataValid(result))
    return fail("LibreOffice returned invalid Character Font values");
  if (error)
    error->clear();
  return result;
}

bool characterFormatDataValid(const QVariantMap &data) {
  return data.size() == 9 &&
      fieldValid(data, "fontName", "fontNames", "fontNameIndex", 4096) &&
      fieldValid(data, "fontStyle", "fontStyles", "fontStyleIndex", 128) &&
      fieldValid(data, "fontSize", "fontSizes", "fontSizeIndex", 256);
}

bool characterFormatCataloguesEqual(const QVariantMap &left,
                                    const QVariantMap &right) {
  return characterFormatDataValid(left) && characterFormatDataValid(right) &&
      left.value("fontNames") == right.value("fontNames") &&
      left.value("fontStyles") == right.value("fontStyles") &&
      left.value("fontSizes") == right.value("fontSizes");
}

bool characterFormatValuesEqual(const QVariantMap &left,
                                const QVariantMap &right) {
  if (!characterFormatDataValid(left) || !characterFormatDataValid(right))
    return false;
  for (const auto key : {"fontName", "fontStyle", "fontSize"})
    if (left.value(QString::fromLatin1(key)) !=
        right.value(QString::fromLatin1(key)))
      return false;
  return true;
}

QList<QByteArray> characterFormatDialogActions(const QVariantMap &expected,
                                                const QVariantMap &target) {
  if (!characterFormatCataloguesEqual(expected, target) ||
      characterFormatValuesEqual(expected, target))
    return {};
  QList<QByteArray> result;
  if (expected.value("fontName") != target.value("fontName")) {
    const int index = target.value("fontNameIndex").toInt();
    if (index < 0)
      return {};
    result.append(action("trWestFontName", "treeview", "select",
                         QString::number(index)));
  }
  if (expected.value("fontStyle") != target.value("fontStyle")) {
    const int index = target.value("fontStyleIndex").toInt();
    if (index < 0)
      return {};
    result.append(action("cbWestStyle", "combobox", "selected",
                         QStringLiteral("%1;%2")
                             .arg(index)
                             .arg(target.value("fontStyle").toString())));
  }
  if (expected.value("fontSize") != target.value("fontSize")) {
    const int index = target.value("fontSizeIndex").toInt();
    if (index < 0)
      return {};
    result.append(action("cbWestSize", "combobox", "selected",
                         QStringLiteral("%1;%2")
                             .arg(index)
                             .arg(target.value("fontSize").toString())));
  }
  return result;
}

CharacterFormatWorkerState::CharacterFormatWorkerState(QObject *parent)
    : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void CharacterFormatWorkerState::reset() {
  deadline->stop();
  ticket = intent = contextGeneration = windowId = 0;
  data.clear();
  expected.clear();
  target.clear();
  actions.clear();
  paragraphBefore.clear();
  actionIndex = 0;
  undoBefore = redoBefore = cursorBefore = selectionBefore = -1;
  mutationStarted = responseSent = dialogClosed = finishQueued = false;
  phase = Phase::None;
}

} // namespace lm
