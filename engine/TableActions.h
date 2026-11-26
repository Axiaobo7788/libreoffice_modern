#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
namespace lm {
// Writer25.8 SDI defines these direct operations without arguments. This is the
// bounded native allowlist, not another UI command registry.
inline bool isTableStructureCommand(const QString &uno) {
  return uno == ".uno:InsertRowsBefore" || uno == ".uno:InsertRowsAfter" ||
         uno == ".uno:InsertColumnsBefore" || uno == ".uno:InsertColumnsAfter" ||
         uno == ".uno:DeleteRows" || uno == ".uno:DeleteColumns" ||
         uno == ".uno:DeleteTable";
}
// Writer 25.8 _tabsh.sdi defines these direct selection operations without
// arguments. Availability comes from the guarded cell context, because all
// four slots use NoState and expose no reliable command-values getter.
inline bool isTableSelectionCommand(const QString &uno) {
  return uno == ".uno:EntireCell" || uno == ".uno:EntireRow" ||
         uno == ".uno:EntireColumn" || uno == ".uno:SelectTable";
}
inline bool isSplitTableCellCommand(const QString &uno) {
  return uno == ".uno:SplitCell";
}
enum class SplitTableMode : int {
  BorderCopy = 1,
  ContentCopy = 2,
  BoxAttrCopy = 3,
  BoxAttrAllCopy = 4,
};
inline bool isValidSplitTableMode(int mode) {
  return mode >= static_cast<int>(SplitTableMode::BorderCopy) &&
         mode <= static_cast<int>(SplitTableMode::BoxAttrAllCopy);
}
inline bool isSplitTableCommand(const QString &uno) {
  return uno == ".uno:SplitTable";
}
inline QByteArray splitTableArguments(int mode) {
  if (!isValidSplitTableMode(mode))
    return {};
  return QJsonDocument(QJsonObject{
      {"Type", QJsonObject{{"type", "unsigned short"}, {"value", mode}}}})
      .toJson(QJsonDocument::Compact);
}
// Writer 25.8.3.2's single-cell border popup exposes these eight arrangements.
// The command uses SvxBoxItem/SvxBoxInfoItem's QueryValue representation:
// []any containing BorderLine2 structs and scalar flag/distance members.
inline bool isTableBorderPreset(const QString &preset) {
  return preset == "none" || preset == "left" || preset == "right" ||
         preset == "left-right" || preset == "top" ||
         preset == "bottom" || preset == "top-bottom" ||
         preset == "outer";
}
inline QByteArray tableBorderArguments(const QString &preset) {
  if (!isTableBorderPreset(preset))
    return {};
  enum Edge { Left = 0x1, Right = 0x2, Top = 0x4, Bottom = 0x8 };
  int edges = 0;
  if (preset == "left" || preset == "left-right" || preset == "outer")
    edges |= Left;
  if (preset == "right" || preset == "left-right" || preset == "outer")
    edges |= Right;
  if (preset == "top" || preset == "top-bottom" || preset == "outer")
    edges |= Top;
  if (preset == "bottom" || preset == "top-bottom" || preset == "outer")
    edges |= Bottom;
  const auto scalar = [](const char *type, int value) {
    return QJsonObject{{"type", type}, {"value", value}};
  };
  const auto line = [&](bool present) {
    return QJsonObject{
        {"type", "com.sun.star.table.BorderLine2"},
        {"value",
         QJsonObject{{"Color", scalar("long", 0)},
                     {"InnerLineWidth", scalar("short", 0)},
                     {"OuterLineWidth", scalar("short", present ? 15 : 0)},
                     {"LineDistance", scalar("short", 0)},
                     {"LineStyle", scalar("short", present ? 0 : -1)},
                     {"LineWidth",
                      scalar("unsigned long", present ? 15 : 0)}}}};
  };
  QJsonArray outer;
  outer.append(line(edges & Left));
  outer.append(line(edges & Right));
  outer.append(line(edges & Bottom));
  outer.append(line(edges & Top));
  for (int i = 0; i < 5; ++i)
    outer.append(scalar("long", 0));
  int valid = 0x40; // DISTANCE is always valid in the official popup.
  if (edges & Top)
    valid |= 0x01;
  if (edges & Bottom)
    valid |= 0x02;
  if (edges & Left)
    valid |= 0x04;
  if (edges & Right)
    valid |= 0x08;
  if (preset == "none")
    valid = 0x7f; // Clear outer and both inner lines.
  const QJsonArray inner{line(false), line(false), scalar("short", 0),
                         scalar("short", valid), scalar("long", 0)};
  return QJsonDocument(
             QJsonObject{{"OuterBorder",
                          QJsonObject{{"type", "[]any"}, {"value", outer}}},
                         {"InnerBorder",
                          QJsonObject{{"type", "[]any"}, {"value", inner}}}})
      .toJson(QJsonDocument::Compact);
}
// Writer 25.8.3.2's TableCellBackgroundColor controller dispatches one
// TableCellBackgroundColor.Color long. 24-bit RGB and the official No Fill
// sentinel are the complete bounded contract; selection-state reporting is
// intentionally separate because pinned LOK does not restore the saved cell
// colour through this callback after reopen/Redo.
inline QString canonicalTableCellBackground(const QString &input) {
  if (input == "none")
    return input;
  if (input.size() != 7 || input.front() != '#')
    return {};
  for (qsizetype i = 1; i < input.size(); ++i) {
    const auto c = input.at(i).toLower();
    if (!c.isDigit() && (c < 'a' || c > 'f'))
      return {};
  }
  return input.toLower();
}
inline QByteArray tableCellBackgroundArguments(const QString &input) {
  const auto value = canonicalTableCellBackground(input);
  if (value.isEmpty())
    return {};
  bool ok = value == "none";
  const int color = ok ? -1 : value.mid(1).toInt(&ok, 16);
  if (!ok)
    return {};
  return QJsonDocument(QJsonObject{
      {"TableCellBackgroundColor.Color",
       QJsonObject{{"type", "long"}, {"value", color}}}})
      .toJson(QJsonDocument::Compact);
}
// Writer 25.8.3.2 maps these argument-free slots directly to
// text::VertOrientation::{NONE,CENTER,BOTTOM}. Pinned LOK does not expose
// their current bool state, so this helper validates dispatch identity only.
inline QString tableCellVerticalAlignmentUno(const QString &alignment) {
  if (alignment == "top")
    return ".uno:CellVertTop";
  if (alignment == "center")
    return ".uno:CellVertCenter";
  if (alignment == "bottom")
    return ".uno:CellVertBottom";
  return {};
}
inline bool isTableCellVerticalAlignmentCommand(const QString &uno) {
  return uno == ".uno:CellVertTop" || uno == ".uno:CellVertCenter" ||
         uno == ".uno:CellVertBottom";
}
inline bool isTableMutationStateCommand(const QString &uno) {
  return isTableStructureCommand(uno) || isSplitTableCellCommand(uno) ||
         isSplitTableCommand(uno);
}
}
