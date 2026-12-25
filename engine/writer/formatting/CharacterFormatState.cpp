#include "CharacterFormatState.h"
#include "engine/KitCharacterTransaction.h"

#include <QChar>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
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

int selectedIndexOrMixed(const QJsonObject &control, const QStringList &entries,
                         bool *valid) {
  const auto selected = control.value("selectedEntries").toArray();
  if (selected.isEmpty()) {
    *valid = true;
    return -1;
  }
  const int index = selectedIndex(control, entries);
  *valid = index >= 0;
  return index;
}

QString displayLabel(QString text) {
  text.remove(u'~');
  return !text.isEmpty() && safeText(text) ? text : QString();
}

bool addListField(const QJsonObject &dialog, const char *controlId,
                  const char *valueKey, const char *listKey,
                  const char *indexKey, int maximum, QVariantMap *result) {
  const auto control = findControl(dialog, QString::fromLatin1(controlId));
  const auto entries =
      stringEntries(control.value("entries").toArray(), maximum);
  bool selectionValid = false;
  const int index = selectedIndexOrMixed(control, entries, &selectionValid);
  if (control.value("type") != "listbox" || control.value("enabled") != true ||
      entries.isEmpty() || !selectionValid)
    return false;
  result->insert(QString::fromLatin1(valueKey),
                 index < 0 ? QString() : entries.at(index));
  result->insert(QString::fromLatin1(listKey), entries);
  result->insert(QString::fromLatin1(indexKey), index);
  return true;
}

bool addCheckField(const QJsonObject &dialog, const char *controlId,
                   const char *valueKey, QVariantMap *result, QString *label) {
  const auto control = findControl(dialog, QString::fromLatin1(controlId));
  const auto checked = control.value("checked");
  auto nativeLabel =
      displayLabel(control.value("aria").toObject().value("label").toString());
  if (nativeLabel.isEmpty())
    nativeLabel = displayLabel(control.value("text").toString());
  if (control.value("type") != "checkbox" || !checked.isBool() ||
      nativeLabel.isEmpty())
    return false;
  result->insert(QString::fromLatin1(valueKey), checked.toBool());
  *label = nativeLabel;
  return true;
}

bool addRadioField(const QJsonObject &dialog,
                   const std::initializer_list<const char *> &controlIds,
                   const char *labelsKey, const char *indexKey,
                   QVariantMap *result) {
  QStringList labels;
  int selected = -1;
  int index = 0;
  for (const auto *controlId : controlIds) {
    const auto control = findControl(dialog, QString::fromLatin1(controlId));
    auto label =
        displayLabel(control.value("aria").toObject().value("label").toString());
    if (label.isEmpty())
      label = displayLabel(control.value("text").toString());
    if (control.value("type") != "radiobutton" ||
        control.value("enabled") != true ||
        !control.value("checked").isBool() || label.isEmpty() ||
        labels.contains(label) ||
        (control.value("checked").toBool() && selected >= 0))
      return false;
    if (control.value("checked").toBool())
      selected = index;
    labels.append(label);
    ++index;
  }
  if (selected < 0)
    return false;
  result->insert(QString::fromLatin1(labelsKey), labels);
  result->insert(QString::fromLatin1(indexKey), selected);
  return true;
}

bool addTreeListField(const QJsonObject &dialog, const char *controlId,
                      const char *listKey, const char *indexKey,
                      bool expectedEnabled, QString *otherLabel,
                      QVariantMap *result) {
  const auto control = findControl(dialog, QString::fromLatin1(controlId));
  const auto rows = control.value("entries").toArray();
  if (control.value("type") != "treelistbox" ||
      control.value("enabled").toBool() != expectedEnabled ||
      rows.size() != 6)
    return false;

  QStringList entries;
  QSet<QString> unique;
  int selected = -1;
  for (int row = 0; row < rows.size(); ++row) {
    const auto entry = rows.at(row).toObject();
    const auto text = displayLabel(entry.value("text").toString());
    if (entry.value("row").toInt(-1) != row || text.isEmpty() ||
        unique.contains(text) ||
        (entry.value("selected").toBool() && selected >= 0))
      return false;
    if (entry.value("selected").toBool())
      selected = row;
    unique.insert(text);
    if (row < 5)
      entries.append(text);
    else
      *otherLabel = text;
  }
  if ((expectedEnabled && (selected < 0 || selected >= entries.size())) ||
      (!expectedEnabled && selected >= 0) || otherLabel->isEmpty())
    return false;
  result->insert(QString::fromLatin1(listKey), entries);
  result->insert(QString::fromLatin1(indexKey), selected);
  return true;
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

bool unlistedFontSize(const QString &text, const QStringList &sizes) {
  static const QRegularExpression pointValue(
      QStringLiteral(R"(\A([0-9]{1,3}(?:\.[0-9]{1,2})?) pt\z)"));
  const auto match = pointValue.match(text);
  if (!match.hasMatch() || sizes.contains(text))
    return false;
  bool ok = false;
  const double points = match.captured(1).toDouble(&ok);
  return ok && points >= 2.0 && points <= 999.9;
}

bool fontSizeFieldValid(const QVariantMap &data) {
  if (fieldValid(data, "fontSize", "fontSizes", "fontSizeIndex", 256))
    return true;
  bool indexOk = false;
  const int index = data.value("fontSizeIndex").toInt(&indexOk);
  const auto sizes = data.value("fontSizes").toStringList();
  return indexOk && index == -1 && listValid(sizes, 256) &&
         unlistedFontSize(data.value("fontSize").toString(), sizes);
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
  const auto selectedSizes = sizeBox.value("selectedEntries");
  // Writer reports the editable text of a custom size without a selected row.
  const bool customSize = selectedSizes.isArray() &&
      selectedSizes.toArray().isEmpty() && unlistedFontSize(size, sizes);
  if (!safeText(name) || !safeText(style) || !safeText(size) ||
      (!name.isEmpty() && nameIndex < 0) ||
      (!style.isEmpty() && (styleIndex < 0 || styles.at(styleIndex) != style)) ||
      (!size.isEmpty() && !customSize &&
       (sizeIndex < 0 || sizes.at(sizeIndex) != size)))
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

  const auto tabs = findControl(dialog, "tabcontrol");
  const auto tabValues = tabs.value("tabs").toArray();
  static const QStringList expectedTabs{"font",       "fonteffects",
                                        "position",   "asianlayout",
                                        "background", "borders"};
  QStringList tabLabels;
  const int selectedTab = tabs.value("selected").toInt(-1);
  if (selectedTab < 1 || selectedTab > expectedTabs.size() ||
      tabValues.size() != expectedTabs.size())
    return fail("LibreOffice returned an unsupported Character tab contract");
  for (int index = 0; index < tabValues.size(); ++index) {
    const auto tab = tabValues.at(index).toObject();
    const auto label = displayLabel(tab.value("text").toString());
    if (tab.value("id").toInt(-1) != index + 1 ||
        tab.value("name").toString() != expectedTabs.at(index) ||
        label.isEmpty())
      return fail("LibreOffice returned an unsupported Character tab contract");
    tabLabels.append(label);
  }

  if (!addListField(dialog, "effectslb", "caseEffect", "caseEffects",
                    "caseEffectIndex", 32, &result) ||
      !addListField(dialog, "relieflb", "relief", "reliefs", "reliefIndex", 32,
                    &result) ||
      !addListField(dialog, "overlinelb", "overline", "overlines",
                    "overlineIndex", 64, &result) ||
      !addListField(dialog, "strikeoutlb", "strikeout", "strikeouts",
                    "strikeoutIndex", 32, &result) ||
      !addListField(dialog, "underlinelb", "underline", "underlines",
                    "underlineIndex", 64, &result))
    return fail("LibreOffice omitted an enabled Character Font Effects list");

  QString outlineLabel;
  QString shadowLabel;
  QString hiddenLabel;
  QString individualWordsLabel;
  if (!addCheckField(dialog, "outlinecb", "outline", &result, &outlineLabel) ||
      !addCheckField(dialog, "shadowcb", "shadow", &result, &shadowLabel) ||
      !addCheckField(dialog, "hiddencb", "hidden", &result, &hiddenLabel) ||
      !addCheckField(dialog, "individualwordscb", "individualWords", &result,
                     &individualWordsLabel))
    return fail("LibreOffice omitted a Character Font Effects toggle");

  const auto listLabel = [&](const char *id) {
    return displayLabel(
        findControl(dialog, QString::fromLatin1(id)).value("text").toString());
  };
  const QStringList effectLabels{listLabel("effectsft"),
                                 listLabel("reliefft"),
                                 outlineLabel,
                                 shadowLabel,
                                 hiddenLabel,
                                 listLabel("label3"),
                                 listLabel("label4"),
                                 listLabel("label5"),
                                 individualWordsLabel};
  QString fitToLineLabel;
  QString pairKerningLabel;
  QString noHyphenationLabel;
  if (!addRadioField(dialog, {"normal", "superscript", "subscript"},
                     "positionModes", "positionModeIndex", &result) ||
      !addRadioField(dialog, {"0deg", "90deg", "270deg"},
                     "rotationModes", "rotationIndex", &result) ||
      !addCheckField(dialog, "fittoline", "fitToLine", &result,
                     &fitToLineLabel) ||
      !addCheckField(dialog, "pairkerning", "pairKerning", &result,
                     &pairKerningLabel) ||
      !addCheckField(dialog, "nohyphenation", "noHyphenation", &result,
                     &noHyphenationLabel))
    return fail("LibreOffice omitted a Character Position control");

  const auto scaleWidth = findControl(dialog, "scalewidthsb");
  const auto characterSpacing = findControl(dialog, "kerningsb");
  const auto scaleWidthText = displayLabel(scaleWidth.value("text").toString());
  const auto characterSpacingText =
      displayLabel(characterSpacing.value("text").toString());
  if (scaleWidth.value("type") != "formattedfield" ||
      scaleWidth.value("enabled") != true || scaleWidthText.isEmpty() ||
      characterSpacing.value("type") != "formattedfield" ||
      characterSpacing.value("enabled") != true ||
      characterSpacingText.isEmpty())
    return fail("LibreOffice omitted a Character Position value");

  const QStringList positionLabels{
      listLabel("label20"), listLabel("raiselower"),
      listLabel("relativefontsize"), listLabel("rotateandscale"),
      listLabel("label24"), fitToLineLabel, listLabel("label22"),
      listLabel("label7"), pairKerningLabel, listLabel("label23"),
      noHyphenationLabel};
  if (!listValid(tabLabels, 16) || !listValid(effectLabels, 16) ||
      !listValid(positionLabels, 16))
    return fail("LibreOffice returned invalid Character labels");

  QString twoLinesLabel;
  if (!addCheckField(dialog, "twolines", "twoLines", &result,
                     &twoLinesLabel))
    return fail("LibreOffice omitted the Character Asian Layout toggle");
  const bool twoLines = result.value("twoLines").toBool();
  QString startOtherLabel;
  QString endOtherLabel;
  if (!addTreeListField(dialog, "startbracket", "startBrackets",
                        "startBracketIndex", twoLines, &startOtherLabel,
                        &result) ||
      !addTreeListField(dialog, "endbracket", "endBrackets",
                        "endBracketIndex", twoLines, &endOtherLabel,
                        &result) ||
      startOtherLabel != endOtherLabel)
    return fail("LibreOffice returned an unsupported Asian Layout catalogue");
  const QStringList asianLabels{listLabel("label2"), twoLinesLabel,
                                listLabel("label28"), listLabel("label29"),
                                listLabel("label30"), startOtherLabel};
  if (!listValid(asianLabels, 8))
    return fail("LibreOffice returned invalid Asian Layout labels");
  result.insert("tabLabels", tabLabels);
  result.insert("effectLabels", effectLabels);
  result.insert("positionLabels", positionLabels);
  result.insert("asianLabels", asianLabels);
  result.insert("scaleWidthText", scaleWidthText);
  result.insert("characterSpacingText", characterSpacingText);
  if (!characterFormatDataValid(result))
    return fail("LibreOffice returned invalid Character values");
  if (error)
    error->clear();
  return result;
}

bool characterFormatDataValid(const QVariantMap &data) {
  if (data.value(QStringLiteral("basicMode")).toBool())
    return characterFormatBasicDataValid(data);
  if (data.size() != 46 ||
      !listValid(data.value("tabLabels").toStringList(), 16) ||
      data.value("tabLabels").toStringList().size() != 6 ||
      !listValid(data.value("effectLabels").toStringList(), 16) ||
      data.value("effectLabels").toStringList().size() != 9 ||
      !listValid(data.value("positionLabels").toStringList(), 16) ||
      data.value("positionLabels").toStringList().size() != 11 ||
      !listValid(data.value("asianLabels").toStringList(), 8) ||
      data.value("asianLabels").toStringList().size() != 6 ||
      !listValid(data.value("startBrackets").toStringList(), 8) ||
      data.value("startBrackets").toStringList().size() != 5 ||
      !listValid(data.value("endBrackets").toStringList(), 8) ||
      data.value("endBrackets").toStringList().size() != 5 ||
      data.value("startBracketIndex").toInt() < -1 ||
      data.value("startBracketIndex").toInt() > 4 ||
      data.value("endBracketIndex").toInt() < -1 ||
      data.value("endBracketIndex").toInt() > 4 ||
      !listValid(data.value("positionModes").toStringList(), 8) ||
      data.value("positionModes").toStringList().size() != 3 ||
      !listValid(data.value("rotationModes").toStringList(), 8) ||
      data.value("rotationModes").toStringList().size() != 3 ||
      data.value("positionModeIndex").toInt() < 0 ||
      data.value("positionModeIndex").toInt() > 2 ||
      data.value("rotationIndex").toInt() < 0 ||
      data.value("rotationIndex").toInt() > 2 ||
      data.value("scaleWidthText").toString().isEmpty() ||
      !safeText(data.value("scaleWidthText").toString()) ||
      data.value("characterSpacingText").toString().isEmpty() ||
      !safeText(data.value("characterSpacingText").toString()))
    return false;
  for (const auto key : {"outline", "shadow", "hidden", "individualWords",
                         "fitToLine", "pairKerning", "noHyphenation",
                         "twoLines"})
    if (data.value(QString::fromLatin1(key)).metaType() !=
        QMetaType::fromType<bool>())
      return false;
  const bool twoLines = data.value("twoLines").toBool();
  if (twoLines != (data.value("startBracketIndex").toInt() >= 0) ||
      twoLines != (data.value("endBracketIndex").toInt() >= 0))
    return false;
  return fieldValid(data, "fontName", "fontNames", "fontNameIndex", 4096) &&
         fieldValid(data, "fontStyle", "fontStyles", "fontStyleIndex", 128) &&
         fontSizeFieldValid(data) &&
         fieldValid(data, "caseEffect", "caseEffects", "caseEffectIndex", 32) &&
         fieldValid(data, "relief", "reliefs", "reliefIndex", 32) &&
         fieldValid(data, "overline", "overlines", "overlineIndex", 64) &&
         fieldValid(data, "strikeout", "strikeouts", "strikeoutIndex", 32) &&
         fieldValid(data, "underline", "underlines", "underlineIndex", 64);
}

bool characterFormatCataloguesEqual(const QVariantMap &left,
                                    const QVariantMap &right) {
  if (left.value(QStringLiteral("basicMode")).toBool() ||
      right.value(QStringLiteral("basicMode")).toBool())
    return characterFormatBasicCataloguesEqual(left, right);
  return characterFormatDataValid(left) && characterFormatDataValid(right) &&
         left.value("fontNames") == right.value("fontNames") &&
         left.value("fontStyles") == right.value("fontStyles") &&
         left.value("fontSizes") == right.value("fontSizes") &&
         left.value("caseEffects") == right.value("caseEffects") &&
         left.value("reliefs") == right.value("reliefs") &&
         left.value("overlines") == right.value("overlines") &&
         left.value("strikeouts") == right.value("strikeouts") &&
         left.value("underlines") == right.value("underlines") &&
         left.value("tabLabels") == right.value("tabLabels") &&
         left.value("effectLabels") == right.value("effectLabels") &&
         left.value("positionLabels") == right.value("positionLabels") &&
         left.value("positionModes") == right.value("positionModes") &&
         left.value("rotationModes") == right.value("rotationModes") &&
         left.value("asianLabels") == right.value("asianLabels") &&
         left.value("startBrackets") == right.value("startBrackets") &&
         left.value("endBrackets") == right.value("endBrackets");
}

bool characterFormatValuesEqual(const QVariantMap &left,
                                const QVariantMap &right) {
  if (left.value(QStringLiteral("basicMode")).toBool() ||
      right.value(QStringLiteral("basicMode")).toBool())
    return characterFormatBasicValuesEqual(left, right);
  if (!characterFormatDataValid(left) || !characterFormatDataValid(right))
    return false;
  for (const auto key : {"fontName", "fontStyle", "fontSize", "caseEffect",
                         "relief", "overline", "strikeout", "underline",
                         "outline", "shadow", "hidden", "individualWords",
                         "positionModeIndex", "rotationIndex", "fitToLine",
                         "pairKerning", "noHyphenation", "scaleWidthText",
                         "characterSpacingText", "twoLines",
                         "startBracketIndex", "endBracketIndex"})
    if (left.value(QString::fromLatin1(key)) !=
        right.value(QString::fromLatin1(key)))
      return false;
  return true;
}

QList<QByteArray> characterFormatDialogActions(const QVariantMap &expected,
                                                const QVariantMap &target) {
  if (!characterFormatCataloguesEqual(expected, target) ||
      characterFormatValuesEqual(expected, target) ||
      expected.value(QStringLiteral("basicMode")).toBool())
    return {};
  QList<QByteArray> result;
  const bool sizeChanged = expected.value("fontSize") != target.value("fontSize");
  const int sizeIndex = target.value("fontSizeIndex").toInt();
  const auto size = target.value("fontSize").toString();
  if (sizeChanged && sizeIndex < 0) {
    if (!unlistedFontSize(size, target.value("fontSizes").toStringList()))
      return {};
    // The native dialog remembers its last page. Editable size changes need
    // the Font page active before sending any of this transaction's font fields.
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "0"));
  }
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
  if (sizeChanged) {
    if (sizeIndex >= 0) {
      result.append(action("cbWestSize", "combobox", "selected",
                           QStringLiteral("%1;%2").arg(sizeIndex).arg(size)));
    } else {
      // 25.8.3.2 JSDialog executor accepts change for the editable cbWestSize.
      result.append(action("cbWestSize", "combobox", "change", size));
    }
  }
  const auto effectKeys = {"caseEffect", "relief",    "overline",
                           "strikeout",  "underline", "outline",
                           "shadow",     "hidden",    "individualWords"};
  bool effectChanged = false;
  for (const auto key : effectKeys)
    effectChanged |= expected.value(QString::fromLatin1(key)) !=
                     target.value(QString::fromLatin1(key));
  if (effectChanged)
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "1"));
  const auto appendList = [&](const char *id, const char *valueKey,
                              const char *indexKey) {
    if (expected.value(QString::fromLatin1(valueKey)) ==
        target.value(QString::fromLatin1(valueKey)))
      return true;
    const int index = target.value(QString::fromLatin1(indexKey)).toInt();
    if (index < 0)
      return false;
    result.append(
        action(QString::fromLatin1(id), "combobox", "selected",
               QStringLiteral("%1;%2").arg(index).arg(
                   target.value(QString::fromLatin1(valueKey)).toString())));
    return true;
  };
  if (effectChanged &&
      (!appendList("effectslb", "caseEffect", "caseEffectIndex") ||
       !appendList("relieflb", "relief", "reliefIndex") ||
       !appendList("overlinelb", "overline", "overlineIndex") ||
       !appendList("strikeoutlb", "strikeout", "strikeoutIndex") ||
       !appendList("underlinelb", "underline", "underlineIndex")))
    return {};
  const auto appendCheck = [&](const char *id, const char *key) {
    if (expected.value(QString::fromLatin1(key)) ==
        target.value(QString::fromLatin1(key)))
      return;
    result.append(action(QString::fromLatin1(id), "checkbox", "change",
                         target.value(QString::fromLatin1(key)).toBool()
                             ? QStringLiteral("true")
                             : QStringLiteral("false")));
  };
  if (effectChanged) {
    appendCheck("outlinecb", "outline");
    appendCheck("shadowcb", "shadow");
    appendCheck("hiddencb", "hidden");
    appendCheck("individualwordscb", "individualWords");
  }

  const bool positionChanged =
      expected.value("positionModeIndex") != target.value("positionModeIndex") ||
      expected.value("rotationIndex") != target.value("rotationIndex") ||
      expected.value("pairKerning") != target.value("pairKerning") ||
      expected.value("noHyphenation") != target.value("noHyphenation");
  if (positionChanged) {
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "2"));
    const auto appendRadio = [&](const QStringList &ids, const char *key) {
      if (expected.value(QString::fromLatin1(key)) ==
          target.value(QString::fromLatin1(key)))
        return true;
      const int index = target.value(QString::fromLatin1(key)).toInt();
      if (index < 0 || index >= ids.size())
        return false;
      result.append(action(ids.at(index), "radiobutton", "change", "true"));
      return true;
    };
    if (!appendRadio({"normal", "superscript", "subscript"},
                     "positionModeIndex") ||
        !appendRadio({"0deg", "90deg", "270deg"}, "rotationIndex"))
      return {};
    appendCheck("pairkerning", "pairKerning");
    appendCheck("nohyphenation", "noHyphenation");
  }

  const bool asianChanged =
      expected.value("twoLines") != target.value("twoLines") ||
      expected.value("startBracketIndex") !=
          target.value("startBracketIndex") ||
      expected.value("endBracketIndex") != target.value("endBracketIndex");
  if (asianChanged) {
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "3"));
    appendCheck("twolines", "twoLines");
    if (target.value("twoLines").toBool()) {
      const auto appendTree = [&](const char *id, const char *key) {
        if (expected.value(QString::fromLatin1(key)) ==
            target.value(QString::fromLatin1(key)))
          return;
        result.append(action(QString::fromLatin1(id), "treeview", "select",
                             QString::number(target.value(
                                 QString::fromLatin1(key)).toInt())));
      };
      appendTree("startbracket", "startBracketIndex");
      appendTree("endbracket", "endBracketIndex");
    }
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
