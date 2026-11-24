#include "ParagraphIndentState.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QTimer>
#include <QtMath>

#include <algorithm>
#include <array>
#include <optional>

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

bool safeText(const QString &text, int maximum = 256) {
  if (text.isEmpty() || text.size() > maximum)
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
    const auto text = value.toString();
    if (!value.isString() || !safeText(text) || unique.contains(text))
      return {};
    unique.insert(text);
    result.append(text);
  }
  return result;
}

bool listValid(const QStringList &values, int expectedSize) {
  if (values.size() != expectedSize)
    return false;
  QSet<QString> unique;
  for (const auto &value : values) {
    if (!safeText(value) || unique.contains(value))
      return false;
    unique.insert(value);
  }
  return true;
}

QByteArray action(const QString &id, const QString &type,
                  const QString &command, const QString &data) {
  return QJsonDocument(QJsonObject{{"id", id}, {"type", type},
                                   {"cmd", command}, {"data", data}})
      .toJson(QJsonDocument::Compact);
}

QString tabPositionText(int hundredths) {
  return QStringLiteral("%1\u2033").arg(hundredths / 100.0, 0, 'f', 2);
}

std::optional<int> parseTabPosition(const QString &text, int maximum) {
  if (!text.endsWith(QChar(0x2033)) || text.size() > 9)
    return std::nullopt;
  bool ok = false;
  const double value = text.chopped(1).toDouble(&ok);
  if (!ok || !qIsFinite(value) || value < 0 || value > maximum / 100.0)
    return std::nullopt;
  const int hundredths = qRound(value * 100);
  if (tabPositionText(hundredths) != text)
    return std::nullopt;
  return hundredths;
}

std::optional<QVariantList> tabStopPositions(const QJsonObject &stops, int maximum) {
  if (stops.value("id") != "LB_TABPOS" || stops.value("type") != "treelistbox" ||
      stops.value("enabled") != true || !stops.value("entries").isArray() ||
      maximum <= 0 || maximum > 10000)
    return std::nullopt;
  const auto entries = stops.value("entries").toArray();
  if (entries.size() > 64)
    return std::nullopt;
  QVariantList positions;
  int last = 0;
  for (const auto &entry : entries) {
    if (!entry.isObject())
      return std::nullopt;
    const auto row = entry.toObject();
    const auto cells = row.value("columns").toArray();
    const auto text = row.value("text").toString();
    const auto position = parseTabPosition(text, maximum);
    if (row.value("row").toInt(-1) != positions.size() || cells.size() != 1 ||
        cells.first().toObject().value("text") != text ||
        !position || *position <= last)
      return std::nullopt;
    last = *position;
    positions.append(last);
  }
  return positions;
}

QVariantMap paragraphTabStopData(const QJsonObject &dialog) {
  const auto page = findControl(dialog, "ParagraphTabsPage");
  const auto label = findControl(page, "label1");
  const auto positionLabel = label.value("text").toString();
  const auto editor = findControl(page, "ED_TABPOS");
  const auto range = findControl(page, "SP_TABPOS");
  const auto stops = findControl(page, "LB_TABPOS");
  const auto checkedRadio = [&page](const char *id) {
    const auto value = findControl(page, QString::fromLatin1(id));
    return value.value("type") == "radiobutton" &&
        value.value("enabled") == true && value.value("checked") == true &&
        value.value("visible") != false;
  };
  if (label.value("type") != "fixedtext" || !safeText(positionLabel) ||
      editor.value("type") != "edit" || editor.value("enabled") != true ||
      range.value("type") != "formattedfield" ||
      !range.value("max").isDouble() || !range.value("min").isDouble() ||
      range.value("min").toDouble() > 0 ||
      stops.value("type") != "treelistbox" ||
      stops.value("enabled") != true || !stops.value("entries").isArray() ||
      (!checkedRadio("radiobuttonST_LEFTTAB_ASIAN") &&
       !checkedRadio("radiobuttonBTN_TABTYPE_LEFT")) ||
      !checkedRadio("radiobuttonBTN_FILLCHAR_NO"))
    return {};
  const auto limit = range.value("max").toDouble();
  if (!qIsFinite(limit) || limit <= 0 || limit > 100)
    return {};
  const int maximum = qRound(limit * 100);
  // Check the unit even when no existing stop exposes a formatted position.
  if (maximum <= 0 || !parseTabPosition(range.value("text").toString(), maximum))
    return {};
  const auto positions = tabStopPositions(stops, maximum);
  if (!positions)
    return {};
  QVariantMap data{{"maximumHundredths", maximum}, {"positions", *positions},
                   {"positionLabel", positionLabel}};
  const auto remove = findControl(page, "buttonBTN_DEL");
  const auto removeLabel = remove.value("text").toString();
  if (remove.value("type") == "pushbutton" && safeText(removeLabel))
    data.insert("removeLabel", removeLabel);
  return data;
}

constexpr int ProportionalSpacingIndex = 4;
constexpr int MaximumProportionalPercent = 300;
constexpr int MinimumLineSpacingIndex = 5;
constexpr int LeadingLineSpacingIndex = 6;
constexpr int FixedLineSpacingIndex = 7;
constexpr int MaximumLineSpacingHundredths = 10000;

bool hasAbsoluteLineSpacing(int index) {
  return index >= MinimumLineSpacingIndex && index <= FixedLineSpacingIndex;
}

QString lineSpacingLength(int hundredths) {
  return QStringLiteral("%1\u2033").arg(hundredths / 100.0, 0, 'f', 2);
}
constexpr std::array<int, ProportionalSpacingIndex> PresetSpacingPercents{
    100, 115, 150, 200};

QVariantMap proportionalSpacingData(const QJsonObject &dialog) {
  const auto control = findControl(dialog, "spinED_LINEDISTPERCENT");
  const auto label = findControl(dialog, "labelFT_LINEDIST");
  const int minimum = control.value("min").toInt(-1);
  const int maximum = qMin(control.value("max").toInt(-1),
                           MaximumProportionalPercent);
  const int percent = control.value("value").toInt(-1);
  const auto text = control.value("text").toString();
  const auto caption = label.value("text").toString();
  if (control.value("type") != "formattedfield" ||
      control.value("enabled") != true || label.value("type") != "fixedtext" ||
      !safeText(caption) || minimum < 1 || percent < minimum ||
      percent > maximum || text != QString::number(percent) + '%')
    return {};
  return {{"minimum", minimum}, {"maximum", maximum},
          {"percent", percent}, {"label", caption}};
}

bool proportionalSpacingDataValid(const QVariantMap &data) {
  const auto minimum = data.value("minimum");
  const auto maximum = data.value("maximum");
  const auto percent = data.value("percent");
  return data.size() == 4 && minimum.metaType().id() == QMetaType::Int &&
      maximum.metaType().id() == QMetaType::Int &&
      percent.metaType().id() == QMetaType::Int &&
      minimum.toInt() > 0 && maximum.toInt() <= MaximumProportionalPercent &&
      percent.toInt() >= minimum.toInt() && percent.toInt() <= maximum.toInt() &&
      safeText(data.value("label").toString());
}

QVariantMap absoluteSpacingData(const QJsonObject &dialog, int index) {
  const auto field = findControl(dialog, "spinED_LINEDISTMETRIC");
  const auto label = findControl(dialog, "labelFT_LINEDIST");
  const auto minimum = field.value("min");
  const auto maximum = field.value("max");
  const auto value = field.value("value");
  const auto caption = label.value("text").toString();
  if (field.value("type") != "formattedfield" ||
      field.value("enabled") != true ||
      (field.value("visible") != false) != hasAbsoluteLineSpacing(index) ||
      !minimum.isDouble() || !maximum.isDouble() || !value.isDouble() ||
      !qIsFinite(minimum.toDouble()) || !qIsFinite(maximum.toDouble()) ||
      !qIsFinite(value.toDouble()) || minimum.toDouble() < 0 ||
      maximum.toDouble() * 100 > MaximumLineSpacingHundredths ||
      value.toDouble() < minimum.toDouble() || value.toDouble() > maximum.toDouble() ||
      label.value("type") != "fixedtext" || !safeText(caption))
    return {};
  const int hundredths = qRound(value.toDouble() * 100.0);
  if (field.value("text") != lineSpacingLength(hundredths))
    return {};
  return {{"minimum", qRound(minimum.toDouble() * 100.0)},
          {"maximum", qRound(maximum.toDouble() * 100.0)},
          {"hundredths", hundredths}, {"label", caption}};
}

bool absoluteSpacingDataValid(const QVariantMap &data) {
  const auto minimum = data.value("minimum");
  const auto maximum = data.value("maximum");
  const auto value = data.value("hundredths");
  const auto label = data.value("label");
  return data.size() == 4 && minimum.metaType().id() == QMetaType::Int &&
      maximum.metaType().id() == QMetaType::Int &&
      value.metaType().id() == QMetaType::Int &&
      label.metaType().id() == QMetaType::QString &&
      minimum.toInt() >= 0 && maximum.toInt() <= MaximumLineSpacingHundredths &&
      value.toInt() >= minimum.toInt() && value.toInt() <= maximum.toInt() &&
      safeText(label.toString());
}

bool paragraphTabStopDataValid(const QVariantMap &data) {
  const auto limit = data.value("maximumHundredths");
  const auto rows = data.value("positions");
  const bool hasRemove = data.contains("removeLabel");
  if (data.size() != 3 + int(hasRemove) ||
      (hasRemove && (data.value("removeLabel").metaType().id() != QMetaType::QString ||
                     !safeText(data.value("removeLabel").toString()))) ||
      limit.metaType().id() != QMetaType::Int ||
      limit.toInt() <= 0 || limit.toInt() > 10000 ||
      rows.metaType().id() != QMetaType::QVariantList ||
      !safeText(data.value("positionLabel").toString()))
    return false;
  const auto positions = rows.toList();
  if (positions.size() > 64)
    return false;
  int previous = 0;
  for (const auto &position : positions) {
    const int value = position.toInt();
    if (position.metaType().id() != QMetaType::Int ||
        value <= previous || value > limit.toInt())
      return false;
    previous = value;
  }
  return true;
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
      {"spinED_TOPDIST", "aboveParagraph", "aboveMin", "aboveMax"},
      {"spinED_BOTTOMDIST", "belowParagraph", "belowMin", "belowMax"},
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

  const auto lineSpacing = findControl(dialog, "comboLB_LINEDIST");
  const auto lineSpacings = stringEntries(lineSpacing.value("entries").toArray(), 16);
  const auto selected = lineSpacing.value("selectedEntries").toArray();
  bool selectedOk = false;
  const int lineSpacingIndex = selected.size() == 1 && selected.first().isString()
      ? selected.first().toString().toInt(&selectedOk)
      : -1;
  if (lineSpacing.value("type") != "listbox" ||
      lineSpacing.value("enabled") != true || lineSpacings.size() != 8 ||
      !selectedOk || lineSpacingIndex < 0 ||
      lineSpacingIndex >= lineSpacings.size())
    return fail("LibreOffice returned an unsupported Paragraph line-spacing contract");
  result.insert("lineSpacing", lineSpacings.at(lineSpacingIndex));
  result.insert("lineSpacings", lineSpacings);
  result.insert("lineSpacingIndex", lineSpacingIndex);

  static const QStringList alignmentIds{
      "radioBTN_LEFTALIGN", "radioBTN_RIGHTALIGN",
      "radioBTN_CENTERALIGN", "radioBTN_JUSTIFYALIGN"};
  QStringList alignmentLabels;
  int alignmentIndex = -1;
  for (int index = 0; index < alignmentIds.size(); ++index) {
    const auto control = findControl(dialog, alignmentIds.at(index));
    const auto label = control.value("text").toString();
    if (control.value("type") != "radiobutton" ||
        control.value("enabled") != true || !safeText(label) ||
        !control.value("checked").isBool())
      return fail(QStringLiteral("LibreOffice omitted Paragraph alignment control %1")
                      .arg(alignmentIds.at(index)));
    alignmentLabels.append(label);
    if (control.value("checked").toBool()) {
      if (alignmentIndex >= 0)
        return fail("LibreOffice returned multiple Paragraph alignments");
      alignmentIndex = index;
    }
  }
  if (alignmentIndex < 0)
    return fail("LibreOffice did not return a current Paragraph alignment");
  result.insert("alignmentLabels", alignmentLabels);
  result.insert("alignmentIndex", alignmentIndex);

  const auto hyphenationSection = findControl(dialog, "LabelHyphenation");
  const auto hyphenationSectionLabel =
      hyphenationSection.value("text").toString();
  const auto hyphenateAutomatically = findControl(dialog, "checkAuto");
  const auto hyphenateAutomaticallyLabel =
      hyphenateAutomatically.value("text").toString();
  if (hyphenationSection.value("type") != "fixedtext" ||
      hyphenationSection.value("enabled") != true ||
      !safeText(hyphenationSectionLabel) ||
      hyphenateAutomatically.value("type") != "checkbox" ||
      hyphenateAutomatically.value("enabled") != true ||
      !hyphenateAutomatically.value("checked").isBool() ||
      !safeText(hyphenateAutomaticallyLabel))
    return fail("LibreOffice omitted the Paragraph hyphenation contract");
  result.insert("hyphenationSectionLabel", hyphenationSectionLabel);
  result.insert("hyphenateAutomaticallyLabel", hyphenateAutomaticallyLabel);
  result.insert("hyphenateAutomatically",
                hyphenateAutomatically.value("checked").toBool());

  const auto breakSection = findControl(dialog, "label3");
  const auto breakSectionLabel = breakSection.value("text").toString();
  const auto breakInsert = findControl(dialog, "checkInsert");
  const auto breakInsertLabel = breakInsert.value("text").toString();
  const bool breakEnabled = breakInsert.value("checked").toBool();
  const auto breakTypeLabelControl = findControl(dialog, "labelType");
  const auto breakTypeLabel = breakTypeLabelControl.value("text").toString();
  const auto breakType = findControl(dialog, "comboBreakType");
  const auto breakTypes =
      stringEntries(breakType.value("entries").toArray(), 4);
  const auto breakTypeSelected = breakType.value("selectedEntries").toArray();
  bool breakTypeOk = false;
  const int breakTypeIndex =
      breakTypeSelected.size() == 1 && breakTypeSelected.first().isString()
          ? breakTypeSelected.first().toString().toInt(&breakTypeOk)
          : -1;
  const auto breakPositionLabelControl = findControl(dialog, "labelPosition");
  const auto breakPositionLabel =
      breakPositionLabelControl.value("text").toString();
  const auto breakPosition = findControl(dialog, "comboBreakPosition");
  const auto breakPositions =
      stringEntries(breakPosition.value("entries").toArray(), 4);
  const auto breakPositionSelected =
      breakPosition.value("selectedEntries").toArray();
  bool breakPositionOk = false;
  const int breakPositionIndex =
      breakPositionSelected.size() == 1 &&
              breakPositionSelected.first().isString()
          ? breakPositionSelected.first().toString().toInt(&breakPositionOk)
          : -1;
  if (breakSection.value("type") != "fixedtext" ||
      breakSection.value("enabled") != true || !safeText(breakSectionLabel) ||
      breakInsert.value("type") != "checkbox" ||
      breakInsert.value("enabled") != true ||
      !breakInsert.value("checked").isBool() || !safeText(breakInsertLabel) ||
      breakTypeLabelControl.value("type") != "fixedtext" ||
      breakTypeLabelControl.value("labelFor") != "comboBreakType" ||
      !breakTypeLabelControl.value("enabled").isBool() ||
      !safeText(breakTypeLabel) || breakType.value("type") != "listbox" ||
      !breakType.value("enabled").isBool() || breakTypes.size() != 2 ||
      !breakTypeOk || breakTypeIndex < 0 ||
      breakTypeIndex >= breakTypes.size() ||
      breakPositionLabelControl.value("type") != "fixedtext" ||
      breakPositionLabelControl.value("labelFor") != "comboBreakPosition" ||
      !breakPositionLabelControl.value("enabled").isBool() ||
      !safeText(breakPositionLabel) ||
      breakPosition.value("type") != "listbox" ||
      !breakPosition.value("enabled").isBool() || breakPositions.size() != 2 ||
      !breakPositionOk || breakPositionIndex < 0 ||
      breakPositionIndex >= breakPositions.size() ||
      breakTypeLabelControl.value("enabled").toBool() != breakEnabled ||
      breakType.value("enabled").toBool() != breakEnabled ||
      breakPositionLabelControl.value("enabled").toBool() != breakEnabled ||
      breakPosition.value("enabled").toBool() != breakEnabled)
    return fail("LibreOffice omitted the Paragraph break contract");
  result.insert("breakSectionLabel", breakSectionLabel);
  result.insert("breakInsertLabel", breakInsertLabel);
  result.insert("breakEnabled", breakEnabled);
  result.insert("breakTypeLabel", breakTypeLabel);
  result.insert("breakTypes", breakTypes);
  result.insert("breakTypeIndex", breakTypeIndex);
  result.insert("breakPositionLabel", breakPositionLabel);
  result.insert("breakPositions", breakPositions);
  result.insert("breakPositionIndex", breakPositionIndex);

  static const QStringList textFlowIds{
      "checkSplitPara", "checkKeepPara", "checkOrphan", "checkWidow"};
  static const QStringList textFlowKeys{
      "allowSplitParagraph", "keepWithNextParagraph", "orphanControl",
      "widowControl"};
  QStringList textFlowLabels;
  for (int index = 0; index < textFlowIds.size(); ++index) {
    const auto control = findControl(dialog, textFlowIds.at(index));
    const auto label = control.value("text").toString();
    if (control.value("type") != "checkbox" ||
        !control.value("enabled").isBool() || !safeText(label) ||
        !control.value("checked").isBool())
      return fail(QStringLiteral("LibreOffice omitted Paragraph Text Flow control %1")
                      .arg(textFlowIds.at(index)));
    textFlowLabels.append(label);
    result.insert(textFlowKeys.at(index), control.value("checked").toBool());
  }
  const auto textFlowSection = findControl(dialog, "labelOptions");
  const auto textFlowSectionLabel = textFlowSection.value("text").toString();
  if (textFlowSection.value("type") != "fixedtext" ||
      textFlowSection.value("enabled") != true ||
      !safeText(textFlowSectionLabel))
    return fail("LibreOffice omitted the Paragraph Text Flow section label");
  result.insert("textFlowLabels", textFlowLabels);
  result.insert("textFlowSectionLabel", textFlowSectionLabel);

  const auto tabs = findControl(dialog, "tabcontrol");
  const auto tabValues = tabs.value("tabs").toArray();
  static const QStringList expectedTabs{
      "labelTP_PARA_STD", "labelTP_PARA_ALIGN", "textflow",
      "labelTP_PARA_ASIAN", "labelTP_NUMPARA", "labelTP_TABULATOR",
      "labelTP_DROPCAPS", "labelTP_BORDER", "area", "transparence"};
  QStringList tabLabels;
  if (tabs.value("selected").toInt(-1) < 1 ||
      tabs.value("selected").toInt(-1) > expectedTabs.size() ||
      tabValues.size() != expectedTabs.size())
    return fail("LibreOffice returned an unsupported Paragraph tab contract");
  for (int index = 0; index < tabValues.size(); ++index) {
    const auto tab = tabValues.at(index).toObject();
    const auto label = tab.value("text").toString();
    if (tab.value("id").toInt(-1) != index + 1 ||
        tab.value("name").toString() != expectedTabs.at(index) ||
        !safeText(label))
      return fail("LibreOffice returned an unsupported Paragraph tab contract");
    tabLabels.append(label);
  }
  result.insert("tabLabels", tabLabels);
  result.insert("unit", QStringLiteral("in"));
  if (const auto stops = paragraphTabStopData(dialog); !stops.isEmpty())
    result.insert("tabStops", stops);
  if (const auto spacing = proportionalSpacingData(dialog); !spacing.isEmpty())
    result.insert("proportionalSpacing", spacing);
  if (const auto spacing = absoluteSpacingData(dialog, lineSpacingIndex);
      !spacing.isEmpty())
    result.insert("absoluteSpacing", spacing);
  if (!paragraphIndentDataValid(result))
    return fail("LibreOffice returned invalid Paragraph indent values");
  if (error)
    error->clear();
  return result;
}

bool paragraphIndentDataValid(const QVariantMap &data) {
  const bool hasTabStops = data.contains("tabStops");
  const bool hasProportional = data.contains("proportionalSpacing");
  const bool hasAbsolute = data.contains("absoluteSpacing");
  if (data.size() != 40 + int(hasTabStops) + int(hasProportional) + int(hasAbsolute) ||
      (hasAbsolute && !absoluteSpacingDataValid(data.value("absoluteSpacing").toMap())) ||
      (hasProportional && !proportionalSpacingDataValid(
          data.value("proportionalSpacing").toMap())) ||
      (hasTabStops &&
       !paragraphTabStopDataValid(data.value("tabStops").toMap())) ||
      data.value("unit") != QStringLiteral("in") ||
      !listValid(data.value("lineSpacings").toStringList(), 8) ||
      !listValid(data.value("alignmentLabels").toStringList(), 4) ||
      !safeText(data.value("hyphenationSectionLabel").toString()) ||
      !safeText(data.value("hyphenateAutomaticallyLabel").toString()) ||
      !safeText(data.value("breakSectionLabel").toString()) ||
      !safeText(data.value("breakInsertLabel").toString()) ||
      !safeText(data.value("breakTypeLabel").toString()) ||
      !listValid(data.value("breakTypes").toStringList(), 2) ||
      !safeText(data.value("breakPositionLabel").toString()) ||
      !listValid(data.value("breakPositions").toStringList(), 2) ||
      !listValid(data.value("textFlowLabels").toStringList(), 4) ||
      !safeText(data.value("textFlowSectionLabel").toString()) ||
      !listValid(data.value("tabLabels").toStringList(), 10))
    return false;
  for (const auto key : {"beforeText", "afterText", "firstLine",
                         "beforeMin", "beforeMax", "afterMin", "afterMax",
                         "firstMin", "firstMax", "aboveParagraph",
                         "aboveMin", "aboveMax", "belowParagraph",
                         "belowMin", "belowMax"})
    if (!finiteNumber(data, key))
      return false;
  for (const auto prefix : {"before", "after", "first", "above", "below"}) {
    const QString stem = QString::fromLatin1(prefix);
    const QString valueKey = stem == "first" ? "firstLine" :
        (stem == "above" || stem == "below" ? stem + "Paragraph" :
                                                stem + "Text");
    const double value = data.value(valueKey).toDouble();
    const double minimum = data.value(stem + "Min").toDouble();
    const double maximum = data.value(stem + "Max").toDouble();
    if (minimum > maximum || value < minimum - 0.0001 ||
        value > maximum + 0.0001)
      return false;
  }
  bool indexOk = false;
  const int lineSpacingIndex = data.value("lineSpacingIndex").toInt(&indexOk);
  const auto lineSpacings = data.value("lineSpacings").toStringList();
  if (!indexOk || lineSpacingIndex < 0 ||
      lineSpacingIndex >= lineSpacings.size() ||
      data.value("lineSpacing").toString() != lineSpacings.at(lineSpacingIndex))
    return false;
  bool alignmentOk = false;
  const int alignmentIndex = data.value("alignmentIndex").toInt(&alignmentOk);
  if (!alignmentOk || alignmentIndex < 0 || alignmentIndex >= 4)
    return false;
  bool breakTypeOk = false, breakPositionOk = false;
  const int breakTypeIndex = data.value("breakTypeIndex").toInt(&breakTypeOk);
  const int breakPositionIndex =
      data.value("breakPositionIndex").toInt(&breakPositionOk);
  if (!breakTypeOk || breakTypeIndex < 0 || breakTypeIndex >= 2 ||
      !breakPositionOk || breakPositionIndex < 0 || breakPositionIndex >= 2)
    return false;
  for (const auto key : {"hyphenateAutomatically", "breakEnabled",
                         "allowSplitParagraph",
                         "keepWithNextParagraph", "orphanControl",
                         "widowControl"})
    if (data.value(QString::fromLatin1(key)).metaType().id() != QMetaType::Bool)
      return false;
  return true;
}

bool paragraphIndentCataloguesEqual(const QVariantMap &left,
                                    const QVariantMap &right) {
  if (!paragraphIndentDataValid(left) || !paragraphIndentDataValid(right))
    return false;
  for (const auto key : {"beforeMin", "beforeMax", "afterMin", "afterMax",
                         "firstMin", "firstMax", "aboveMin", "aboveMax",
                         "belowMin", "belowMax", "lineSpacings",
                         "alignmentLabels", "hyphenationSectionLabel",
                         "hyphenateAutomaticallyLabel", "breakSectionLabel",
                         "breakInsertLabel", "breakTypeLabel", "breakTypes",
                         "breakPositionLabel", "breakPositions", "textFlowLabels",
                         "textFlowSectionLabel", "tabLabels", "unit"})
    if (left.value(QString::fromLatin1(key)) !=
        right.value(QString::fromLatin1(key)))
      return false;
  return true;
}

bool paragraphIndentValuesEqual(const QVariantMap &left,
                                const QVariantMap &right,
                                bool compareTabStops) {
  if (!paragraphIndentDataValid(left) || !paragraphIndentDataValid(right) ||
      (compareTabStops && left.value("tabStops") != right.value("tabStops")) ||
      (left.value("lineSpacingIndex").toInt() == ProportionalSpacingIndex &&
       right.value("lineSpacingIndex").toInt() == ProportionalSpacingIndex &&
       left.value("proportionalSpacing") != right.value("proportionalSpacing")) ||
      (hasAbsoluteLineSpacing(left.value("lineSpacingIndex").toInt()) &&
       left.value("lineSpacingIndex") == right.value("lineSpacingIndex") &&
       left.value("absoluteSpacing") != right.value("absoluteSpacing")))
    return false;
  for (const auto key : {"beforeText", "afterText", "firstLine",
                         "aboveParagraph", "belowParagraph"})
    if (qAbs(left.value(key).toDouble() - right.value(key).toDouble()) > 0.005)
      return false;
  return left.value("lineSpacingIndex") == right.value("lineSpacingIndex") &&
      left.value("alignmentIndex") == right.value("alignmentIndex") &&
      left.value("hyphenateAutomatically") ==
          right.value("hyphenateAutomatically") &&
      left.value("breakEnabled") == right.value("breakEnabled") &&
      left.value("breakTypeIndex") == right.value("breakTypeIndex") &&
      left.value("breakPositionIndex") == right.value("breakPositionIndex") &&
      left.value("allowSplitParagraph") == right.value("allowSplitParagraph") &&
      left.value("keepWithNextParagraph") ==
          right.value("keepWithNextParagraph") &&
      left.value("orphanControl") == right.value("orphanControl") &&
      left.value("widowControl") == right.value("widowControl");
}

QVariantMap paragraphWithAddedTabStop(const QVariantMap &data,
                                      int positionHundredths) {
  if (!paragraphIndentDataValid(data))
    return {};
  auto tabStops = data.value("tabStops").toMap();
  auto positions = tabStops.value("positions").toList();
  if (tabStops.isEmpty() || positions.size() >= 64 ||
      positionHundredths <= 0 ||
      positionHundredths > tabStops.value("maximumHundredths").toInt())
    return {};
  const auto insertionPoint = std::lower_bound(
      positions.begin(), positions.end(), positionHundredths,
      [](const QVariant &position, int value) {
        return position.toInt() < value;
      });
  if (insertionPoint != positions.end() &&
      insertionPoint->toInt() == positionHundredths)
    return {};
  positions.insert(insertionPoint, positionHundredths);
  tabStops.insert("positions", positions);
  auto target = data;
  target.insert("tabStops", tabStops);
  return target;
}

QVariantMap paragraphWithRemovedTabStop(const QVariantMap &data,
                                        int positionHundredths) {
  if (!paragraphIndentDataValid(data))
    return {};
  auto tabs = data.value("tabStops").toMap();
  auto positions = tabs.value("positions").toList();
  if (!tabs.contains("removeLabel") || !positions.removeOne(positionHundredths))
    return {};
  tabs.insert("positions", positions);
  auto target = data;
  target.insert("tabStops", tabs);
  return target;
}

bool paragraphTabDeletionControlMatches(const QJsonObject &control,
                                        const QVariantMap &expectedTabs) {
  if (!paragraphTabStopDataValid(expectedTabs))
    return false;
  const auto actual = tabStopPositions(
      control, expectedTabs.value("maximumHundredths").toInt());
  return actual && *actual == expectedTabs.value("positions").toList();
}

QVariantMap paragraphWithProportionalSpacing(const QVariantMap &data,
                                             int requestedPercent) {
  if (!paragraphIndentDataValid(data))
    return {};
  auto spacing = data.value("proportionalSpacing").toMap();
  if (spacing.isEmpty() || requestedPercent < spacing.value("minimum").toInt() ||
      requestedPercent > spacing.value("maximum").toInt())
    return {};
  const auto preset = std::find(PresetSpacingPercents.begin(),
                                PresetSpacingPercents.end(), requestedPercent);
  const int index = int(preset - PresetSpacingPercents.begin());
  auto target = data;
  // Writer presents these exact percentages as the existing presets on reopen.
  if (index == ProportionalSpacingIndex) {
    spacing.insert("percent", requestedPercent);
    target.insert("proportionalSpacing", spacing);
  }
  target.insert("lineSpacingIndex", index);
  target.insert("lineSpacing", data.value("lineSpacings").toStringList().at(index));
  return target;
}

QVariantMap paragraphWithAbsoluteSpacing(const QVariantMap &data, int index,
                                           int requestedHundredths) {
  if (!paragraphIndentDataValid(data) ||
      (index != MinimumLineSpacingIndex && index != FixedLineSpacingIndex))
    return {};
  auto spacing = data.value("absoluteSpacing").toMap();
  if (spacing.isEmpty() || requestedHundredths < spacing.value("minimum").toInt() ||
      requestedHundredths > spacing.value("maximum").toInt() ||
      (index == FixedLineSpacingIndex && requestedHundredths == 0))
    return {};
  spacing.insert("hundredths", requestedHundredths);
  auto target = data;
  target.insert("absoluteSpacing", spacing);
  target.insert("lineSpacingIndex", index);
  target.insert("lineSpacing", data.value("lineSpacings").toStringList().at(index));
  return target;
}

QList<QByteArray> paragraphIndentDialogActions(const QVariantMap &expected,
                                                const QVariantMap &target) {
  if (!paragraphIndentCataloguesEqual(expected, target))
    return {};
  const bool otherValuesEqual = paragraphIndentValuesEqual(expected, target);
  if (expected.value("tabStops") != target.value("tabStops")) {
    const auto before =
        expected.value("tabStops").toMap().value("positions").toList();
    const auto after =
        target.value("tabStops").toMap().value("positions").toList();
    if (!otherValuesEqual)
      return {};
    if (before.size() == after.size() + 1) {
      const auto removal = std::mismatch(
          before.begin(), before.end(), after.begin(), after.end());
      const auto position = removal.first->toInt();
      if (paragraphWithRemovedTabStop(expected, position) != target)
        return {};
      return {action("tabcontrol", "tabcontrol", "selecttab", "5"),
              action("ED_TABPOS", "edit", "change", tabPositionText(position)),
              action("buttonBTN_DEL", "pushbutton", "click", QString())};
    }
    if (after.size() != before.size() + 1)
      return {};
    const auto addition =
        std::mismatch(before.begin(), before.end(), after.begin());
    const int position = addition.second->toInt();
    if (paragraphWithAddedTabStop(expected, position) != target)
      return {};
    // The pinned Writer FillItemSet accepts the pending position on OK.
    // Sending New as well is a different native path.
    return {action("tabcontrol", "tabcontrol", "selecttab", "5"),
            action("ED_TABPOS", "edit", "change", tabPositionText(position))};
  }
  if (otherValuesEqual)
    return {};
  QList<QByteArray> result;
  const auto previousSpacing = expected.value("proportionalSpacing").toMap();
  const auto requestedSpacing = target.value("proportionalSpacing").toMap();
  const int spacingIndex = target.value("lineSpacingIndex").toInt();
  const bool spacingModeChanged =
      expected.value("lineSpacingIndex") != target.value("lineSpacingIndex");
  const bool percentageChanged = spacingIndex == ProportionalSpacingIndex &&
      (spacingModeChanged || previousSpacing != requestedSpacing);
  if (percentageChanged) {
    const auto spacingRequest = paragraphWithProportionalSpacing(
        expected, requestedSpacing.value("percent").toInt());
    if (spacingRequest.value("lineSpacingIndex").toInt() != spacingIndex ||
        spacingRequest.value("proportionalSpacing").toMap() != requestedSpacing)
      return {};
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "0"));
  }
  const auto previousAbsolute = expected.value("absoluteSpacing").toMap();
  const auto requestedAbsolute = target.value("absoluteSpacing").toMap();
  const bool absoluteChanged = hasAbsoluteLineSpacing(spacingIndex) &&
      (spacingModeChanged || previousAbsolute != requestedAbsolute);
  if (absoluteChanged) {
    const auto request = paragraphWithAbsoluteSpacing(
        expected, spacingIndex, requestedAbsolute.value("hundredths", -1).toInt());
    if (request.isEmpty() ||
        request.value("absoluteSpacing").toMap() != requestedAbsolute)
      return {};
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "0"));
  }
  const auto appendField = [&](const char *id, const char *key) {
    if (qAbs(expected.value(QString::fromLatin1(key)).toDouble() -
             target.value(QString::fromLatin1(key)).toDouble()) <= 0.005)
      return;
    const auto value = QStringLiteral("%1\u2033").arg(
        target.value(QString::fromLatin1(key)).toDouble(), 0, 'f', 2);
    result.append(action(QString::fromLatin1(id), "spinfield", "change", value));
  };
  appendField("spinED_LEFTINDENT", "beforeText");
  appendField("spinED_RIGHTINDENT", "afterText");
  appendField("spinED_FLINEINDENT", "firstLine");
  appendField("spinED_TOPDIST", "aboveParagraph");
  appendField("spinED_BOTTOMDIST", "belowParagraph");
  if (spacingModeChanged) {
    if (spacingIndex < 0 || spacingIndex > FixedLineSpacingIndex ||
        spacingIndex == LeadingLineSpacingIndex)
      return {};
    result.append(action("comboLB_LINEDIST", "combobox", "selected",
                         QStringLiteral("%1;%2")
                             .arg(spacingIndex)
                             .arg(target.value("lineSpacing").toString())));
  }
  if (percentageChanged) {
    result.append(action("spinED_LINEDISTPERCENT", "spinfield", "change",
                         QString::number(requestedSpacing.value("percent").toInt()) + '%'));
  }
  if (absoluteChanged) {
    result.append(action("spinED_LINEDISTMETRIC", "spinfield", "change",
                         lineSpacingLength(requestedAbsolute.value("hundredths").toInt())));
  }
  if (expected.value("alignmentIndex") != target.value("alignmentIndex")) {
    static const QStringList alignmentIds{
        "radioBTN_LEFTALIGN", "radioBTN_RIGHTALIGN",
        "radioBTN_CENTERALIGN", "radioBTN_JUSTIFYALIGN"};
    const int index = target.value("alignmentIndex").toInt();
    if (index < 0 || index >= alignmentIds.size())
      return {};
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "1"));
    result.append(action(alignmentIds.at(index), "radiobutton", "change",
                         "true"));
  }
  const bool hyphenationChanged =
      expected.value("hyphenateAutomatically") !=
      target.value("hyphenateAutomatically");
  const bool breakEnabledChanged =
      expected.value("breakEnabled") != target.value("breakEnabled");
  const bool breakTypeChanged = expected.value("breakTypeIndex") !=
      target.value("breakTypeIndex");
  const bool breakPositionChanged = expected.value("breakPositionIndex") !=
      target.value("breakPositionIndex");
  const bool allowSplitChanged =
      expected.value("allowSplitParagraph") !=
      target.value("allowSplitParagraph");
  const auto appendTextFlow = [&](const char *id, const char *key) {
    if (expected.value(QString::fromLatin1(key)) ==
        target.value(QString::fromLatin1(key)))
      return;
    result.append(action(QString::fromLatin1(id), "checkbox", "change",
                         target.value(QString::fromLatin1(key)).toBool()
                             ? "true" : "false"));
  };
  const bool textFlowChanged = hyphenationChanged || breakEnabledChanged ||
      breakTypeChanged || breakPositionChanged || allowSplitChanged ||
      expected.value("keepWithNextParagraph") !=
          target.value("keepWithNextParagraph") ||
      expected.value("orphanControl") != target.value("orphanControl") ||
      expected.value("widowControl") != target.value("widowControl");
  if (textFlowChanged) {
    result.append(action("tabcontrol", "tabcontrol", "selecttab", "2"));
    appendTextFlow("checkAuto", "hyphenateAutomatically");
    if (breakEnabledChanged && target.value("breakEnabled").toBool())
      appendTextFlow("checkInsert", "breakEnabled");
    if (target.value("breakEnabled").toBool()) {
      const auto appendBreakChoice = [&](const char *id, const char *indexKey,
                                         const char *valuesKey) {
        if (expected.value(QString::fromLatin1(indexKey)) ==
            target.value(QString::fromLatin1(indexKey)))
          return;
        const int index = target.value(QString::fromLatin1(indexKey)).toInt();
        const auto values =
            target.value(QString::fromLatin1(valuesKey)).toStringList();
        result.append(
            action(QString::fromLatin1(id), "combobox", "selected",
                   QStringLiteral("%1;%2").arg(index).arg(values.at(index))));
      };
      appendBreakChoice("comboBreakType", "breakTypeIndex", "breakTypes");
      appendBreakChoice("comboBreakPosition", "breakPositionIndex",
                        "breakPositions");
    }
    if (breakEnabledChanged && !target.value("breakEnabled").toBool())
      appendTextFlow("checkInsert", "breakEnabled");
    // LibreOffice disables orphan/widow controls while paragraph splitting is
    // off. Enable splitting before editing them, or disable it only after all
    // dependent changes have been applied.
    if (allowSplitChanged && target.value("allowSplitParagraph").toBool())
      appendTextFlow("checkSplitPara", "allowSplitParagraph");
    appendTextFlow("checkKeepPara", "keepWithNextParagraph");
    appendTextFlow("checkOrphan", "orphanControl");
    appendTextFlow("checkWidow", "widowControl");
    if (allowSplitChanged && !target.value("allowSplitParagraph").toBool())
      appendTextFlow("checkSplitPara", "allowSplitParagraph");
  }
  return result;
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
  actions.clear();
  paragraphBefore.clear();
  actionIndex = 0;
  undoBefore = redoBefore = cursorBefore = selectionBefore = -1;
  tabDeletionConfirmed = false;
  mutationStarted = responseSent = dialogClosed = finishQueued = false;
  phase = Phase::None;
}

} // namespace lm
