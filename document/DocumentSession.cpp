#include "engine/writer/formatting/TableLayoutCellContext.h"
#include "DocumentSession.h"
#include "engine/writer/SaveCopyFormat.h"
#include "engine/writer/DocumentProperties.h"
#include "engine/BookmarkActions.h"
#include "engine/SectionActions.h"
#include "engine/HyperlinkActions.h"
#include "engine/ReferenceActions.h"
#include "engine/CommentActions.h"
#include "engine/CommentCatalogue.h"
#include "engine/RedlineActions.h"
#include "engine/RedlineCatalogue.h"
#include "engine/writer/review/RedlineDecisionWorkerState.h"
#include "engine/PageNavigation.h"
#include "engine/TileInvalidation.h"
#include "engine/TableActions.h"
#include "engine/writer/formatting/TableDistributeRowsActions.h"
#include "engine/ImageActions.h"
#include "engine/LiteralSearch.h"
#include "engine/ListActions.h"
#include "engine/writer/formatting/ListStructureActions.h"
#include "engine/LanguageSelection.h"
#include "engine/writer/formatting/ParagraphIndentState.h"
#include "engine/writer/formatting/PageColumnsState.h"
#include "engine/writer/formatting/CharacterFormatState.h"
#include "engine/KitCharacterState.h"
#include "engine/writer/history/UndoRedoHistory.h"
#include <LibreOfficeKit/LibreOfficeKitEnums.h>
#include <QClipboard>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QScopedValueRollback>
#include <QSet>
#include <QTimer>
#include <algorithm>
#include <filesystem>
#include <cmath>
#include <limits>
namespace lm {
namespace {
bool validUserFacingSingleLineText(const QString &text) {
  if (text.isEmpty() || text.size() > 256)
    return false;
  for (qsizetype i = 0; i < text.size(); ++i) {
    const auto character = text.at(i);
    if (character.category() == QChar::Other_Control ||
        character == QChar::LineSeparator ||
        character == QChar::ParagraphSeparator ||
        (character.isHighSurrogate() &&
         (i + 1 >= text.size() || !text.at(++i).isLowSurrogate())) ||
        character.isLowSurrogate())
      return false;
  }
  return true;
}
bool isWellFormedUnoCommand(const QString &uno, const QByteArray &args) {
  if (uno.size() <= 5 || !uno.startsWith(QStringLiteral(".uno:")) ||
      args.contains('\0'))
    return false;
  for (qsizetype i = 5; i < uno.size(); ++i) {
    const ushort u = uno.at(i).unicode();
    const bool ok = (u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') ||
                    (u >= '0' && u <= '9') || u == '_';
    if (!ok)
      return false;
  }
  if (!args.isEmpty()) {
    QJsonParseError parseError{};
    const auto parsed = QJsonDocument::fromJson(args, &parseError);
    if (parseError.error != QJsonParseError::NoError || !parsed.isObject())
      return false;
    const auto parseHex4 = [&args](qsizetype pos, quint16 &out) -> bool {
      if (args.size() - pos < 4)
        return false;
      quint16 value = 0;
      for (qsizetype k = 0; k < 4; ++k) {
        const unsigned char c = static_cast<unsigned char>(args.at(pos + k));
        quint16 digit = 0;
        if (c >= '0' && c <= '9')
          digit = static_cast<quint16>(c - '0');
        else if (c >= 'A' && c <= 'F')
          digit = static_cast<quint16>(10 + (c - 'A'));
        else if (c >= 'a' && c <= 'f')
          digit = static_cast<quint16>(10 + (c - 'a'));
        else
          return false;
        value = static_cast<quint16>((value << 4) | digit);
      }
      out = value;
      return true;
    };
    bool inString = false;
    for (qsizetype i = 0; i < args.size();) {
      const unsigned char ch = static_cast<unsigned char>(args.at(i));
      if (!inString) {
        if (ch == '"') {
          inString = true;
        } else if (ch == '.') {
          const bool prevDigit =
              i > 0 && args.at(i - 1) >= '0' && args.at(i - 1) <= '9';
          const bool nextDigit =
              i + 1 < args.size() && args.at(i + 1) >= '0' &&
              args.at(i + 1) <= '9';
          if (!prevDigit || !nextDigit)
            return false;
        }
        ++i;
        continue;
      }
      if (ch < 0x20)
        return false;
      if (ch == '"') {
        inString = false;
        ++i;
        continue;
      }
      if (ch == '\\') {
        if (i + 1 >= args.size())
          return false;
        const unsigned char esc = static_cast<unsigned char>(args.at(i + 1));
        if (esc != 'u') {
          if (esc != '"' && esc != '\\' && esc != '/' && esc != 'b' &&
              esc != 'f' && esc != 'n' && esc != 'r' && esc != 't')
            return false;
          i += 2;
          continue;
        }
        quint16 u1 = 0;
        if (!parseHex4(i + 2, u1))
          return false;
        if (u1 >= 0xDC00 && u1 <= 0xDFFF)
          return false;
        if (u1 >= 0xD800 && u1 <= 0xDBFF) {
          if (args.size() - i < 12 || args.at(i + 6) != '\\' ||
              args.at(i + 7) != 'u')
            return false;
          quint16 u2 = 0;
          if (!parseHex4(i + 8, u2) || u2 < 0xDC00 || u2 > 0xDFFF)
            return false;
          i += 12;
          continue;
        }
        i += 6;
        continue;
      }
      ++i;
    }
    if (inString)
      return false;
  }
  return true;
}
bool isTextCaseCommand(const QString &uno) {
  return uno == ".uno:ChangeCaseToUpper" ||
      uno == ".uno:ChangeCaseToLower" ||
      uno == ".uno:ChangeCaseRotateCase" ||
      uno == ".uno:ChangeCaseToSentenceCase" ||
      uno == ".uno:ChangeCaseToTitleCase" ||
      uno == ".uno:ChangeCaseToToggleCase";
}
bool isTextCaseCommandCi(const QString &uno, const QString &lowered) {
  return isTextCaseCommand(uno) ||
      lowered == ".uno:changecasetoupper" ||
      lowered == ".uno:changecasetolower" ||
      lowered == ".uno:changecaserotatecase" ||
      lowered == ".uno:changecasetosentencecase" ||
      lowered == ".uno:changecasetotitlecase" ||
      lowered == ".uno:changecasetotogglecase";
}
bool isListActionCommandCi(const QString &uno, const QString &lowered) {
  return isListActionCommand(uno) || lowered == ".uno:removebullets" ||
         lowered == ".uno:numberingstart" ||
         lowered == ".uno:continuenumbering";
}
bool isListStructureCommandCi(const QString &uno, const QString &lowered) {
  return isListStructureCommand(uno) || lowered == ".uno:incrementlevel" ||
         lowered == ".uno:decrementlevel" ||
         lowered == ".uno:incrementsublevels" ||
         lowered == ".uno:decrementsublevels" ||
         lowered == ".uno:insertneutralparagraph";
}
bool isTableSelectionCommandCi(const QString &uno, const QString &lowered) {
  return isTableSelectionCommand(uno) || lowered == ".uno:entirecell" ||
         lowered == ".uno:entirerow" || lowered == ".uno:entirecolumn" ||
         lowered == ".uno:selecttable";
}
bool isSplitTableCellCommandCi(const QString &uno, const QString &lowered) {
  return isSplitTableCellCommand(uno) || lowered == ".uno:splitcell";
}
bool isSplitTableCommandCi(const QString &uno, const QString &lowered) {
  return isSplitTableCommand(uno) || lowered == ".uno:splittable";
}
bool isTableDistributeRowsCommandCi(const QString &uno,
                                    const QString &lowered) {
  return isTableDistributeRowsCommand(uno) ||
         lowered == ".uno:distributerows";
}
bool isTableDistributeColumnsCommandCi(const QString &uno,
                                       const QString &lowered) {
  return isTableDistributeColumnsCommand(uno) ||
         lowered == ".uno:distributecolumns";
}
bool isTableMergeCommandCi(const QString &uno, const QString &lowered) {
  return isTableMergeCommand(uno) || lowered == ".uno:mergetable";
}
bool isTableCellVerticalAlignmentCommandCi(const QString &uno,
                                           const QString &lowered) {
  return isTableCellVerticalAlignmentCommand(uno) ||
         lowered == ".uno:cellverttop" || lowered == ".uno:cellvertcenter" ||
         lowered == ".uno:cellvertbottom";
}
bool isImageWrapCommandCi(const QString &uno, const QString &lowered) {
  return isImageWrapCommand(uno) || lowered == ".uno:wrapoff" ||
         lowered == ".uno:wrapon" || lowered == ".uno:wrapideal" ||
         lowered == ".uno:wrapleft" || lowered == ".uno:wrapright" ||
         lowered == ".uno:wrapthrough";
}
bool isImageAnchorCommandCi(const QString &uno, const QString &lowered) {
  return isImageAnchorCommand(uno) || lowered == ".uno:setanchortopara" ||
         lowered == ".uno:setanchoratchar" ||
         lowered == ".uno:setanchortochar";
}
bool isImageArrangeCommandCi(const QString &uno, const QString &lowered) {
  return isImageArrangeCommand(uno) || lowered == ".uno:bringtofront" ||
         lowered == ".uno:objectforwardone" ||
         lowered == ".uno:objectbackone" || lowered == ".uno:sendtoback";
}
bool isImageAlignCommandCi(const QString &uno, const QString &lowered) {
  return isImageAlignCommand(uno) || lowered == ".uno:objectalignleft" ||
         lowered == ".uno:aligncenter" || lowered == ".uno:objectalignright" ||
         lowered == ".uno:alignup" || lowered == ".uno:alignmiddle" ||
         lowered == ".uno:aligndown";
}
bool isTableStructureCommandCi(const QString &uno, const QString &lowered) {
  return isTableStructureCommand(uno) ||
         lowered == ".uno:insertrowsbefore" ||
         lowered == ".uno:insertrowsafter" ||
         lowered == ".uno:insertcolumnsbefore" ||
         lowered == ".uno:insertcolumnsafter" ||
         lowered == ".uno:deleterows" || lowered == ".uno:deletecolumns" ||
         lowered == ".uno:deletetable";
}
} // namespace
QString DocumentSession::localizedFormatPaintbrushError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "The document changed before Clone Formatting was updated"))
    return tr("The document changed before Clone Formatting was updated");
  if (message == QStringLiteral(
                     "Clone Formatting target rejected before mutation: stale document"))
    return tr("Clone Formatting target rejected before mutation: stale document");
  if (message == QStringLiteral(
                     "Clone Formatting requires the typed state API"))
    return tr("Clone Formatting requires the typed state API");
  if (message == QStringLiteral(
                     "Clone Formatting requires an available writable native state"))
    return tr("Clone Formatting requires an available writable native state");
  if (message == QStringLiteral(
                     "Clone Formatting requires observable document history"))
    return tr("Clone Formatting requires observable document history");
  if (message == QStringLiteral(
                     "Clone Formatting activation unexpectedly changed document history"))
    return tr("Clone Formatting activation unexpectedly changed document history");
  if (message == QStringLiteral(
                     "Clone Formatting did not change the selected target"))
    return tr("Clone Formatting did not change the selected target");
  if (message == QStringLiteral(
                     "Clone Formatting target was rejected before mutation"))
    return tr("Clone Formatting target was rejected before mutation");
  if (message == QStringLiteral("Clone Formatting pointer sequence is stale"))
    return tr("Clone Formatting pointer sequence is stale");
  if (message == QStringLiteral(
                     "Clone Formatting state update timed out; reopen before retrying"))
    return tr("Clone Formatting state update timed out; reopen before retrying");
  if (message == QStringLiteral(
                     "Clone Formatting application timed out; unsaved state remains protected"))
    return tr("Clone Formatting application timed out; unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedImageResizeError(
    const QString &message) const {
  if (message == QStringLiteral("Malformed image-resize result"))
    return tr("Malformed image-resize result");
  if (message == QStringLiteral(
                     "The document changed before image resizing"))
    return tr("The document changed before image resizing");
  if (message == QStringLiteral(
                     "The selected image changed or its native resize handle is unavailable"))
    return tr(
        "The selected image changed or its native resize handle is unavailable");
  if (message == QStringLiteral(
                     "Choose a different image size inside the document canvas"))
    return tr("Choose a different image size inside the document canvas");
  if (message == QStringLiteral(
                     "Image resizing requires a verified writable document"))
    return tr("Image resizing requires a verified writable document");
  if (message == QStringLiteral(
                     "Image resizing could not establish native history state"))
    return tr("Image resizing could not establish native history state");
  if (message == QStringLiteral(
                     "Image-resize document context disappeared; unsaved state remains protected"))
    return tr(
        "Image-resize document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral("The selected image size did not change"))
    return tr("The selected image size did not change");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm image resizing; unsaved state remains protected"))
    return tr(
        "LibreOffice did not confirm image resizing; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Image resizing timed out; reopen before retrying. Unsaved state remains protected"))
    return tr(
        "Image resizing timed out; reopen before retrying. Unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedSortError(const QString &message) const {
  if (message.isEmpty())
    return {};
  if (message == QStringLiteral(
                     "Sort timed out; reopen before retrying. Unsaved state remains protected"))
    return tr(
        "Sort timed out; reopen before retrying. Unsaved state remains protected");
  if (message.contains(QStringLiteral("tracked changes"),
                       Qt::CaseInsensitive))
    return tr("Sort is unavailable while tracked changes are present");
  if (message == QStringLiteral(
                     "LibreOffice returned an unsupported Sort dialog contract") ||
      message == QStringLiteral(
                     "LibreOffice closed Sort before confirming the requested direction") ||
      message == QStringLiteral(
                     "LibreOffice opened an unexpected dialog for Sort"))
    return tr("LibreOffice did not expose a supported Sort dialog");
  if (message == QStringLiteral("LibreOffice did not sort the native selection") ||
      message == QStringLiteral("Sort rejected before mutation") ||
      message == QStringLiteral("LibreOffice left Sort unchanged"))
    return tr("LibreOffice did not change the selected content");
  if (message.startsWith(QStringLiteral("Sort requires")) ||
      message.startsWith(QStringLiteral("Table Sort requires")) ||
      message.startsWith(QStringLiteral("Paragraph Sort requires")) ||
      message.startsWith(QStringLiteral("Sort selection")) ||
      message == QStringLiteral("Sort is unavailable for this request") ||
      message.startsWith(QStringLiteral("The native selection changed")))
    return tr("Sort requires the current verified selection; choose it again");
  if (message.contains(QStringLiteral("unsaved state remains protected")) ||
      message.startsWith(QStringLiteral("Malformed Sort")) ||
      message == QStringLiteral(
                     "Sort could not establish native history state"))
    return tr(
        "LibreOffice could not confirm Sort; unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedTableOfContentsUpdateError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "The document changed before the table of contents was updated"))
    return tr("The document changed before the table of contents was updated");
  if (message == QStringLiteral(
                     "Table-of-contents update rejected before mutation"))
    return tr("Table-of-contents update rejected before mutation");
  if (message == QStringLiteral(
                     "Table-of-contents update rejected before mutation: stale document"))
    return tr("Table-of-contents update rejected before mutation: stale document");
  if (message == QStringLiteral(
                     "Table-of-contents update is unavailable in the current native context"))
    return tr("Table-of-contents update is unavailable in the current native context");
  if (message == QStringLiteral(
                     "The cursor is no longer inside the current table of contents"))
    return tr("The cursor is no longer inside the current table of contents");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed table-of-contents update receipt; unsaved state remains protected"))
    return tr("LibreOffice returned a malformed table-of-contents update receipt; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Table-of-contents document context disappeared; unsaved state remains protected"))
    return tr("Table-of-contents document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice rejected table-of-contents update"))
    return tr("LibreOffice rejected table-of-contents update");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm table-of-contents update; unsaved state remains protected"))
    return tr("LibreOffice did not confirm table-of-contents update; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Table-of-contents update timed out; unsaved state remains protected"))
    return tr("Table-of-contents update timed out; unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedFieldsUpdateError(
    const QString &message) const {
  if (message == QStringLiteral("Malformed field-update result"))
    return tr("Malformed field-update result");
  if (message == QStringLiteral(
                     "The document changed before its fields were updated"))
    return tr("The document changed before its fields were updated");
  if (message == QStringLiteral("Field update rejected before mutation"))
    return tr("Field update rejected before mutation");
  if (message == QStringLiteral(
                     "Field update rejected before mutation: stale document"))
    return tr("Field update rejected before mutation: stale document");
  if (message == QStringLiteral(
                     "Field update is unavailable in the current native context"))
    return tr("Field update is unavailable in the current native context");
  if (message == QStringLiteral(
                     "LibreOffice did not expose reliable field-update history state"))
    return tr("LibreOffice did not expose reliable field-update history state");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed field-update receipt; unsaved state remains protected"))
    return tr("LibreOffice returned a malformed field-update receipt; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Field update changed native Undo/Redo history unexpectedly; unsaved state remains protected"))
    return tr("Field update changed native Undo/Redo history unexpectedly; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Field-update document context disappeared; unsaved state remains protected"))
    return tr("Field-update document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Field update timed out; unsaved state remains protected"))
    return tr("Field update timed out; unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedTableOfContentsRemovalError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "The document changed before the table of contents was removed"))
    return tr("The document changed before the table of contents was removed");
  if (message == QStringLiteral(
                     "Table-of-contents removal rejected before mutation"))
    return tr("Table-of-contents removal rejected before mutation");
  if (message == QStringLiteral(
                     "Table-of-contents removal rejected before mutation: stale document"))
    return tr("Table-of-contents removal rejected before mutation: stale document");
  if (message == QStringLiteral(
                     "Table-of-contents removal is unavailable in the current native context"))
    return tr("Table-of-contents removal is unavailable in the current native context");
  if (message == QStringLiteral(
                     "The cursor is no longer inside the current table of contents"))
    return tr("The cursor is no longer inside the current table of contents");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed table-of-contents removal receipt; unsaved state remains protected"))
    return tr("LibreOffice returned a malformed table-of-contents removal receipt; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Table-of-contents document context disappeared; unsaved state remains protected"))
    return tr("Table-of-contents document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice rejected table-of-contents removal"))
    return tr("LibreOffice rejected table-of-contents removal");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm table-of-contents removal; unsaved state remains protected"))
    return tr("LibreOffice did not confirm table-of-contents removal; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Table-of-contents removal timed out; unsaved state remains protected"))
    return tr("Table-of-contents removal timed out; unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedTableOfContentsEditError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "The document changed before the table of contents was edited"))
    return tr("The document changed before the table of contents was edited");
  if (message == QStringLiteral(
                     "Table-of-contents edit rejected before mutation"))
    return tr("Table-of-contents edit rejected before mutation");
  if (message == QStringLiteral(
                     "Table-of-contents edit rejected before mutation: stale document"))
    return tr("Table-of-contents edit rejected before mutation: stale document");
  if (message == QStringLiteral(
                     "Table-of-contents edit is unavailable in the current native context"))
    return tr("Table-of-contents edit is unavailable in the current native context");
  if (message == QStringLiteral(
                     "The cursor is no longer inside the current table of contents"))
    return tr("The cursor is no longer inside the current table of contents");
  if (message == QStringLiteral(
                     "LibreOffice returned an unsupported table-of-contents edit dialog contract"))
    return tr("LibreOffice returned an unsupported table-of-contents edit dialog contract");
  if (message == QStringLiteral(
                     "Table-of-contents document context disappeared; unsaved state remains protected"))
    return tr("Table-of-contents document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice rejected table-of-contents edit"))
    return tr("LibreOffice rejected table-of-contents edit");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm table-of-contents edit; unsaved state remains protected"))
    return tr("LibreOffice did not confirm table-of-contents edit; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Table-of-contents edit timed out; unsaved state remains protected"))
    return tr("Table-of-contents edit timed out; unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedBookmarkDeletionError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "The document changed before bookmark deletion"))
    return tr("The document changed before bookmark deletion");
  if (message == QStringLiteral(
                     "Bookmark deletion requires the current writable bookmark list and native document context"))
    return tr("Bookmark deletion requires the current writable bookmark list and native document context");
  if (message == QStringLiteral(
                     "The bookmark list changed; choose the bookmark again"))
    return tr("The bookmark list changed; choose the bookmark again");
  if (message == QStringLiteral(
                     "The selected bookmark is no longer available"))
    return tr("The selected bookmark is no longer available");
  if (message == QStringLiteral(
                     "Bookmark deletion requires observable native edit history"))
    return tr("Bookmark deletion requires observable native edit history");
  if (message == QStringLiteral(
                     "Bookmark deletion rejected before mutation") ||
      message == QStringLiteral(
                     "Bookmark deletion rejected before mutation: stale document"))
    return tr("Bookmark deletion rejected before mutation");
  if (message == QStringLiteral(
                     "LibreOffice rejected bookmark deletion without changing the document"))
    return tr("LibreOffice rejected bookmark deletion without changing the document");
  if (message == QStringLiteral(
                     "LibreOffice did not delete this bookmark"))
    return tr("LibreOffice did not delete this bookmark");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm bookmark deletion; unsaved state remains protected"))
    return tr("LibreOffice did not confirm bookmark deletion; unsaved state remains protected");
  const QString ambiguousPrefix = QStringLiteral(
      "LibreOffice did not confirm bookmark deletion; unsaved state remains protected (");
  if (message.startsWith(ambiguousPrefix) && message.endsWith(u')')) {
    return tr("LibreOffice did not confirm bookmark deletion; unsaved state remains protected (%1)")
        .arg(message.mid(ambiguousPrefix.size(),
                         message.size() - ambiguousPrefix.size() - 1));
  }
  if (message == QStringLiteral(
                     "Bookmark deletion timed out; reopen before retrying. Unsaved state remains protected"))
    return tr("Bookmark deletion timed out; reopen before retrying. Unsaved state remains protected");
  if (message == QStringLiteral(
                     "Bookmark deletion cancelled because the document changed"))
    return tr("Bookmark deletion cancelled because the document changed");
  return localizedBookmarkNavigationError(message);
}
QString DocumentSession::localizedBookmarkNavigationError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "The document changed before bookmark navigation"))
    return tr("The document changed before bookmark navigation");
  if (message == QStringLiteral(
                     "Bookmark navigation requires the current bookmark list and native document context"))
    return tr("Bookmark navigation requires the current bookmark list and native document context");
  if (message == QStringLiteral(
                     "The bookmark list changed; choose the bookmark again"))
    return tr("The bookmark list changed; choose the bookmark again");
  if (message == QStringLiteral(
                     "The selected bookmark is no longer available"))
    return tr("The selected bookmark is no longer available");
  if (message == QStringLiteral(
                     "Bookmark navigation changed history unexpectedly or lost native context"))
    return tr("Bookmark navigation changed history unexpectedly or lost native context");
  if (message == QStringLiteral(
                     "The bookmark list changed during navigation"))
    return tr("The bookmark list changed during navigation");
  if (message == QStringLiteral(
                     "LibreOffice did not expose bookmark navigation geometry"))
    return tr("LibreOffice did not expose bookmark navigation geometry");
  if (message == QStringLiteral(
                     "LibreOffice moved to a different bookmark"))
    return tr("LibreOffice moved to a different bookmark");
  if (message == QStringLiteral(
                     "Bookmark navigation timed out; reopen before retrying"))
    return tr("Bookmark navigation timed out; reopen before retrying");
  if (message == QStringLiteral(
                     "LibreOffice returned an unavailable bookmark catalogue"))
    return tr("LibreOffice returned an unavailable bookmark catalogue");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed bookmark catalogue"))
    return tr("LibreOffice returned a malformed bookmark catalogue");
  if (message == QStringLiteral(
                     "LibreOffice bookmark catalogue exceeds the entry budget"))
    return tr("LibreOffice bookmark catalogue exceeds the entry budget");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed bookmark identity"))
    return tr("LibreOffice returned a malformed bookmark identity");
  if (message == QStringLiteral(
                     "LibreOffice returned an unavailable current bookmark"))
    return tr("LibreOffice returned an unavailable current bookmark");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed current bookmark"))
    return tr("LibreOffice returned a malformed current bookmark");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed current bookmark identity"))
    return tr("LibreOffice returned a malformed current bookmark identity");
  return message;
}
QString DocumentSession::localizedSectionRenameError(
    const QString &message) const {
  return localizedSectionError(message);
}
QString DocumentSession::localizedSectionRemovalError(
    const QString &message) const {
  return localizedSectionError(message);
}
QString DocumentSession::localizedRedlineDecisionError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "Reject but Track requires a selected tracked insertion or deletion"))
    return tr("Reject but Track requires a selected tracked insertion or deletion");
  if (message == QStringLiteral(
                     "Reject but Track supports only tracked insertions and deletions"))
    return tr("Reject but Track supports only tracked insertions and deletions");
  if (message == QStringLiteral(
                     "Reject but Track operates on one selected tracked change"))
    return tr("Reject but Track operates on one selected tracked change");
  if (message == QStringLiteral(
                     "Reject but Track timed out; reopen before retrying. Unsaved state remains protected"))
    return tr("Reject but Track timed out; reopen before retrying. Unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice rejected the tracked-change decision without changing the document"))
    return tr("LibreOffice rejected the tracked-change decision without changing the document");
  if (message == QStringLiteral(
                     "Tracked-change decision requires the current writable revision list"))
    return tr("Tracked-change decision requires the current writable revision list");
  if (message == QStringLiteral(
                     "No tracked changes are available for this decision"))
    return tr("No tracked changes are available for this decision");
  if (message == QStringLiteral(
                     "Tracked-change identity is unavailable or malformed"))
    return tr("Tracked-change identity is unavailable or malformed");
  if (message == QStringLiteral(
                     "The selected tracked change is no longer available"))
    return tr("The selected tracked change is no longer available");
  if (message == QStringLiteral(
                     "Tracked-change decision requires the current document epoch and intent"))
    return tr("Tracked-change decision requires the current document epoch and intent");
  if (message == QStringLiteral(
                     "Tracked-change decision requires a writable native document"))
    return tr("Tracked-change decision requires a writable native document");
  if (message == QStringLiteral(
                     "Tracked-change decision conflicts with another native operation"))
    return tr("Tracked-change decision conflicts with another native operation");
  if (message == QStringLiteral(
                     "The revision list changed; choose the change again"))
    return tr("The revision list changed; choose the change again");
  if (message == QStringLiteral(
                     "Tracked-change decision requires observable native identity and history"))
    return tr("Tracked-change decision requires observable native identity and history");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed tracked-change receipt; unsaved state remains protected"))
    return tr("LibreOffice returned a malformed tracked-change receipt; unsaved state remains protected");
  if (message == QStringLiteral("Malformed tracked-change decision result"))
    return tr("Malformed tracked-change decision result");
  if (message == QStringLiteral(
                     "The document changed before the tracked-change decision"))
    return tr("The document changed before the tracked-change decision");
  if (message == QStringLiteral(
                     "Tracked-change decision rejected before mutation: stale document"))
    return tr("Tracked-change decision rejected before mutation: stale document");
  if (message == QStringLiteral(
                     "Tracked-change decision rejected before mutation"))
    return tr("Tracked-change decision rejected before mutation");
  if (message == QStringLiteral(
                     "Tracked-change actions require the typed tracked-change API"))
    return tr("Tracked-change actions require the typed tracked-change API");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm Reject but Track; unsaved state remains protected") ||
      message.startsWith(QStringLiteral(
          "LibreOffice did not confirm Reject but Track; unsaved state remains protected (")))
    return tr("LibreOffice did not confirm Reject but Track; unsaved state remains protected");
  return message;
}
QString DocumentSession::localizedImageArrangeError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "Image arrangement timed out; reopen before retrying. Unsaved state remains protected"))
    return tr("Image arrangement timed out; reopen before retrying. Unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed image-arrange receipt; unsaved state remains protected"))
    return tr("LibreOffice returned a malformed image-arrange receipt; unsaved state remains protected");
  if (message == QStringLiteral(
                     "The selected image changed or image arrangement is unavailable"))
    return tr("The selected image changed or image arrangement is unavailable");
  if (message == QStringLiteral(
                     "Image arrangement requires a verified writable document"))
    return tr("Image arrangement requires a verified writable document");
  if (message == QStringLiteral(
                     "The native image arrange action is unavailable"))
    return tr("The native image arrange action is unavailable");
  if (message == QStringLiteral(
                     "Image arrangement could not establish native history state"))
    return tr("Image arrangement could not establish native history state");
  if (message == QStringLiteral(
                     "Image-arrange document context disappeared; unsaved state remains protected"))
    return tr("Image-arrange document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm image arrangement; unsaved state remains protected"))
    return tr("LibreOffice did not confirm image arrangement; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice left the image stacking order unchanged"))
    return tr("LibreOffice left the image stacking order unchanged");
  if (message == QStringLiteral(
                     "The document changed before image arrangement"))
    return tr("The document changed before image arrangement");
  if (message == QStringLiteral("Use the validated image arrange API"))
    return tr("Use the validated image arrange API");
  if (message == QStringLiteral("Malformed image-arrange result"))
    return tr("Malformed image-arrange result");
  return message;
}
QString DocumentSession::localizedImageAlignError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "Image alignment timed out; reopen before retrying. Unsaved state remains protected"))
    return tr("Image alignment timed out; reopen before retrying. Unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed image-align receipt; unsaved state remains protected"))
    return tr("LibreOffice returned a malformed image-align receipt; unsaved state remains protected");
  if (message == QStringLiteral(
                     "The selected image changed or image alignment is unavailable"))
    return tr("The selected image changed or image alignment is unavailable");
  if (message == QStringLiteral(
                     "As Character images do not support horizontal alignment"))
    return tr("As Character images do not support horizontal alignment");
  if (message == QStringLiteral(
                     "Image alignment requires a verified writable document"))
    return tr("Image alignment requires a verified writable document");
  if (message == QStringLiteral(
                     "Image alignment could not establish native history state"))
    return tr("Image alignment could not establish native history state");
  if (message == QStringLiteral(
                     "Image-align document context disappeared; unsaved state remains protected"))
    return tr("Image-align document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm image alignment; unsaved state remains protected"))
    return tr("LibreOffice did not confirm image alignment; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice left the image alignment unchanged"))
    return tr("LibreOffice left the image alignment unchanged");
  if (message == QStringLiteral(
                     "The document changed before image alignment"))
    return tr("The document changed before image alignment");
  if (message == QStringLiteral("Use the validated image align API"))
    return tr("Use the validated image align API");
  if (message == QStringLiteral("Malformed image-align result"))
    return tr("Malformed image-align result");
  return message;
}
QString DocumentSession::localizedTableDistributeRowsError(
    const QString &message) const {
  if (message == QStringLiteral(
                     "Distribute Rows Evenly timed out; reopen before retrying. Unsaved state remains protected"))
    return tr(
        "Distribute Rows Evenly timed out; reopen before retrying. Unsaved state remains protected");
  if (message == QStringLiteral(
                     "Malformed Distribute Rows Evenly result; unsaved state remains protected"))
    return tr(
        "Malformed Distribute Rows Evenly result; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice returned a malformed Distribute Rows Evenly receipt; unsaved state remains protected"))
    return tr(
        "LibreOffice returned a malformed Distribute Rows Evenly receipt; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Distribute Rows Evenly document context disappeared; unsaved state remains protected"))
    return tr(
        "Distribute Rows Evenly document context disappeared; unsaved state remains protected");
  if (message == QStringLiteral(
                     "LibreOffice left the table row heights unchanged"))
    return tr("LibreOffice left the table row heights unchanged");
  if (message == QStringLiteral(
                     "LibreOffice did not confirm Distribute Rows Evenly; unsaved state remains protected"))
    return tr(
        "LibreOffice did not confirm Distribute Rows Evenly; unsaved state remains protected");
  if (message == QStringLiteral(
                     "Distribute Rows Evenly requires a writable single-level table with at least two selected rows"))
    return tr(
        "Distribute Rows Evenly requires a writable single-level table with at least two selected rows");
  if (message == QStringLiteral(
                     "The table context changed before Distribute Rows Evenly was sent"))
    return tr(
        "The table context changed before Distribute Rows Evenly was sent");
  if (message == QStringLiteral(
                     "The document changed before Distribute Rows Evenly"))
    return tr("The document changed before Distribute Rows Evenly");
  if (message == QStringLiteral(
                     "Distribute Rows Evenly could not establish native history state"))
    return tr(
        "Distribute Rows Evenly could not establish native history state");
  if (message == QStringLiteral(
                     "Distribute Rows Evenly is still pending"))
    return tr("Distribute Rows Evenly is still pending");
  if (message == QStringLiteral(
                     "Distribute Rows Evenly requires the typed table-context API"))
    return tr(
        "Use the typed Distribute Rows Evenly API; raw dispatch is unavailable");
  if (message == QStringLiteral(
                     "Distribute Columns Evenly is disabled (PARKED native Undo defect)"))
    return tr(
        "Distribute Columns Evenly is unavailable; raw dispatch is disabled");
  if (message == QStringLiteral(
                     "Merge Table is disabled (PARKED native modal and Undo blocker)"))
    return tr("Merge Table is unavailable; raw dispatch is disabled");
  return message;
}
DocumentSession::DocumentSession(RuntimeConfig config, QObject *parent)
    : QObject(parent), m_latest(std::make_shared<std::atomic<quint64>>(0)) {
  m_bookmarkState = new BookmarkSessionState(this);
  m_viewLayoutState = new ViewLayoutSessionState(this);
  m_selectionModeState = new SelectionModeSessionState(this);
  m_onlineAutoFormatState = new OnlineAutoFormatSessionState(this);
  m_redlineDecisionState = new RedlineDecisionSessionState(this);
  connect(m_redlineDecisionState->deadline, &QTimer::timeout, this, [this] {
    if (!m_redlineDecisionState->pending())
      return;
    const auto epoch = m_epoch;
    const auto generation = m_redlineDecisionState->generation;
    const auto id = m_redlineDecisionState->id;
    const auto action = m_redlineDecisionState->action;
    const auto problem = action == RedlineDecisionAction::Reinstate
        ? tr("Reject but Track timed out; reopen before retrying. Unsaved state remains protected")
        : QStringLiteral(
              "Tracked-change decision timed out; reopen before retrying. Unsaved state remains protected");
    m_redlineDecisionState->finish(problem, true);
    m_error = problem;
    emit changed();
    if (action == RedlineDecisionAction::Reinstate)
      emit redlineReinstateFinished(epoch, generation, id, false, problem);
    else
      emit redlineDecisionFinished(
          epoch, generation, id, action == RedlineDecisionAction::Accept,
          false, problem);
  });
  m_sectionState = new SectionSessionState(this);
  m_paragraphIndentState = new ParagraphIndentSessionState(this);
  m_tableLayoutState = new TableLayoutSessionState(this);
  connect(m_tableLayoutState->deadline, &QTimer::timeout, this, [this] {
    failTableLayout(tr("Table Properties timed out; reopen before retrying"));
  });
  m_tableSplitState = new TableSplitSessionState(this);
  connect(m_tableSplitState->deadline, &QTimer::timeout, this, [this] {
    if (!m_tableSplitState->intent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_tableSplitState->contextGeneration;
    const int mode = m_tableSplitState->mode;
    const auto intent = m_tableSplitState->intent;
    const auto problem = tr(
        "Split Table timed out; reopen before retrying. Unsaved state remains protected");
    m_tableSplitState->quarantine(intent, problem);
    m_error = problem;
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit splitTableFinished(epoch, generation, mode, false, problem);
  });
  m_tableDistributeRowsState = new TableDistributeRowsSessionState(this);
  connect(m_tableDistributeRowsState->deadline, &QTimer::timeout, this, [this] {
    if (!m_tableDistributeRowsState->intent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_tableDistributeRowsState->contextGeneration;
    const auto intent = m_tableDistributeRowsState->intent;
    const auto problem = tr(
        "Distribute Rows Evenly timed out; reopen before retrying. Unsaved state remains protected");
    m_tableDistributeRowsState->quarantine(intent, problem);
    m_error = problem;
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit tableDistributeRowsFinished(epoch, generation, false, false, problem);
  });
  m_pageColumnsState = new PageColumnsSessionState(this);
  m_characterFormatState = new CharacterFormatSessionState(this);
  connect(m_characterFormatState->selectionDeadline, &QTimer::timeout, this,
          [this] {
            auto *state = m_characterFormatState;
            if (!state->selectionTicket)
              return;
            state->selectionTicket = state->selectionContextGeneration = 0;
            state->selectionData.clear();
            state->selectionError = tr(
                "Writer character selection state timed out");
            clearCharacterSelectionState();
          });
  m_indexEntryState = std::make_unique<IndexEntrySessionState>();
  m_indexEntryState->deadline = new QTimer(this);
  m_indexEntryState->deadline->setSingleShot(true);
  m_spellingState = new SpellingSessionState(this);
  m_thesaurusState = new ThesaurusSessionState(this);
  m_hyperlinkState = new HyperlinkSessionState(this);
  m_referenceState = new ReferenceSessionState(this);
  m_currentFieldUpdateState = new CurrentFieldUpdateSessionState(this);
  connect(m_currentFieldUpdateState->deadline, &QTimer::timeout, this,
          [this] {
            if (!m_currentFieldUpdateState->ticket)
              return;
            const auto epoch = m_epoch;
            const auto generation = m_currentFieldUpdateState->generation;
            const auto problem = tr(
                "Update Selected Field timed out; reopen before retrying");
            m_currentFieldUpdateState->finish(problem, true);
            m_error = problem;
            emit changed();
            emit currentFieldUpdateFinished(epoch, generation, false, false,
                                            problem);
          });
  connect(m_indexEntryState->deadline, &QTimer::timeout, this, [this] {
    if (!m_indexEntryState->intent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_indexEntryState->contextGeneration;
    const auto selected = m_indexEntryState->selectedText;
    m_indexEntryState->intent = m_indexEntryState->contextGeneration = 0;
    m_indexEntryState->selectedText.clear();
    m_indexEntryState->blocked = true;
    m_indexEntryState->error = m_error = tr(
        "Index entry insertion timed out; reopen before retrying. Unsaved state remains protected");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit indexEntryFinished(epoch, generation, selected, false,
                            m_indexEntryState->error);
  });
  connect(m_hyperlinkState->insertionDeadline, &QTimer::timeout, this,
          [this] {
            if (!m_hyperlinkState->insertionIntent)
              return;
            const auto epoch = m_epoch;
            const auto generation =
                m_hyperlinkState->insertionContextGeneration;
            const auto text = m_hyperlinkState->insertionText;
            const auto url = m_hyperlinkState->insertionUrl;
            const QString problem =
                "Hyperlink insertion timed out; reopen before retrying. Unsaved state remains protected";
            m_hyperlinkState->finishInsertion(problem, true);
            m_error = problem;
            emit changed();
            emit hyperlinkInsertionFinished(epoch, generation, text, url,
                                             false, problem);
          });
  connect(m_referenceState->deadline, &QTimer::timeout, this, [this] {
    if (!m_referenceState->intent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_referenceState->contextGeneration;
    const auto target = m_referenceState->target;
    const QString problem =
        "Cross-reference insertion timed out; reopen before retrying. Unsaved state remains protected";
    m_referenceState->finish(problem, true);
    m_error = problem;
    emit changed();
    emit referenceInsertionFinished(epoch, generation, target, false, problem);
  });
  connect(m_bookmarkState->insertionDeadline, &QTimer::timeout, this,
          [this] {
            if (!m_bookmarkState->insertionIntent)
              return;
            const auto epoch = m_epoch;
            const auto name = m_bookmarkState->insertionName;
            const QString problem =
                "Bookmark insertion timed out; reopen before retrying";
            m_bookmarkState->finishInsertion(problem, true);
            m_error = problem;
            emit changed();
            emit bookmarkInsertionFinished(epoch, name, false, problem);
          });
  connect(m_sectionState->insertionDeadline, &QTimer::timeout, this,
          [this] {
            if (!m_sectionState->insertionIntent)
              return;
            const auto epoch = m_epoch;
            const auto name = m_sectionState->insertionName;
            const QString problem =
                tr("Section insertion timed out; reopen before retrying");
            m_sectionState->finishInsertion(problem, true);
            m_error = problem;
            emit changed();
            emit sectionInsertionFinished(epoch, name, {}, false, problem);
          });
  m_pageDeadline = new QTimer(this);
  m_pageDeadline->setSingleShot(true);
  connect(m_pageDeadline, &QTimer::timeout, this, [this] {
    if (!m_pageTicket) return;
    const auto epoch = m_epoch, ticket = m_pageTicket; const auto page = m_requestedPage;
    const QString error = "Page navigation timed out; reopen before retrying";
    m_pageTicket = 0; m_pageBlocked = true; m_pageError = error;
    emit changed();
    if (epoch == m_epoch) emit pageNavigationFinished(epoch, ticket, page, {}, error);
  });
  m_findDeadline = new QTimer(this);
  m_findDeadline->setSingleShot(true);
  connect(m_findDeadline, &QTimer::timeout, this, [this] {
    if (!m_findTicket) return;
    const auto epoch = m_epoch, ticket = m_findTicket;
    const bool findAll = m_pendingFindAll;
    const QString error = "Find timed out; reopen the document before retrying";
    m_findTicket = 0; m_pendingFindText.clear();
    m_pendingFindAll = false;
    m_pendingFindRegularExpression = false;
    m_findBlocked = true; m_findError = error;
    emit changed();
    if (epoch == m_epoch) {
      if (findAll) emit findAllFinished(epoch, ticket, 0, {}, error);
      else emit findFinished(epoch, ticket, false, {}, {}, error);
    }
  });
  m_literalReplaceDeadline = new QTimer(this);
  m_literalReplaceDeadline->setSingleShot(true);
  connect(m_literalReplaceDeadline, &QTimer::timeout, this, [this] {
    if (!m_literalReplaceIntent) return;
    const auto epoch = m_epoch;
    const auto matchTicket = m_literalReplaceSourceMatchTicket;
    const bool replaceAll = m_literalReplaceAll;
    m_literalReplaceIntent = m_literalReplaceSourceMatchTicket = 0;
    m_literalReplaceSearch.clear(); m_literalReplacement.clear();
    m_literalReplaceBackward = m_literalReplaceMatchCase =
        m_literalReplaceWholeWords = m_literalReplaceMatchDiacritics =
        m_literalReplaceRegularExpression = false;
    m_literalReplaceAll = false;
    m_literalReplaceBlocked = true;
    m_literalReplaceError =
        "Literal replacement timed out; unsaved state remains protected";
    m_findMatchTicket = m_findMatchContextGeneration = 0;
    m_findMatchText.clear(); m_findMatchSelected.clear();
    m_findMatchRegularExpression = false;
    m_findMatchAwaitingContext = false;
    emit changed();
    if (epoch == m_epoch) {
      if (replaceAll)
        emit literalReplaceAllFinished(epoch, false, m_literalReplaceError);
      else
        emit literalReplaceFinished(epoch, matchTicket, false, false, {}, {},
                                    m_literalReplaceError);
    }
  });
  m_textCaseDeadline = new QTimer(this);
  m_textCaseDeadline->setSingleShot(true);
  connect(m_textCaseDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTextCaseIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTextCaseContextGeneration;
    const auto command = m_pendingTextCaseCommand;
    m_pendingTextCaseIntent = m_pendingTextCaseContextGeneration = 0;
    m_pendingTextCaseCommand.clear();
    m_textCaseBlocked = true;
    m_textCaseError = m_error =
        "Text-case conversion timed out; unsaved state remains protected";
    emit changed();
    emit textCaseFinished(epoch, generation, command, false, m_textCaseError);
  });
  m_listActionDeadline = new QTimer(this);
  m_listActionDeadline->setSingleShot(true);
  connect(m_listActionDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingListActionIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingListActionContextGeneration;
    const auto command = m_pendingListActionCommand;
    m_pendingListActionIntent = m_pendingListActionContextGeneration = 0;
    m_pendingListActionCommand.clear();
    m_listActionBlocked = true;
    m_listActionError = m_error =
        "List action timed out; unsaved state remains protected";
    emit changed();
    emit listActionFinished(epoch, generation, command, false,
                            m_listActionError);
  });
  m_listStructureState = new ListStructureSessionState(this);
  connect(m_listStructureState->deadline, &QTimer::timeout, this, [this] {
    if (!m_listStructureState->pending())
      return;
    const auto epoch = m_epoch;
    const auto generation = m_listStructureState->contextGeneration;
    const auto uno = m_listStructureState->uno;
    const auto intent = m_listStructureState->intent;
    const QString problem = tr(
        "List structure action timed out; reopen before retrying. Unsaved state remains protected");
    m_listStructureState->quarantine(intent, problem);
    m_error = problem;
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit listStructureFinished(epoch, generation, uno, false, false, problem);
  });
  m_fontSizeStepDeadline = new QTimer(this);
  m_fontSizeStepDeadline->setSingleShot(true);
  connect(m_fontSizeStepDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingFontSizeStepIntent)
      return;
    finishFontSizeStep(
        false,
        tr("Font-size adjustment timed out; unsaved state remains protected. Reopen before retrying"),
        true);
  });
  m_paragraphStyleDeadline = new QTimer(this);
  m_paragraphStyleDeadline->setSingleShot(true);
  connect(m_paragraphStyleDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingParagraphStyleIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingParagraphStyleContextGeneration;
    const auto styleName = m_pendingParagraphStyle;
    m_pendingParagraphStyleIntent =
        m_pendingParagraphStyleContextGeneration = 0;
    m_pendingParagraphStyle.clear();
    m_paragraphStyleUpdateBlocked = true;
    m_paragraphStyleUpdateError = m_error =
        "Paragraph-style update timed out; unsaved state remains protected";
    emit changed();
    emit paragraphStyleUpdateFinished(epoch, generation, styleName, false,
                                      m_paragraphStyleUpdateError);
  });
  m_paragraphStyleCreationDeadline = new QTimer(this);
  m_paragraphStyleCreationDeadline->setSingleShot(true);
  connect(m_paragraphStyleCreationDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingParagraphStyleCreationIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingParagraphStyleCreationContextGeneration;
    const auto styleName = m_pendingParagraphStyleCreation;
    m_pendingParagraphStyleCreationIntent =
        m_pendingParagraphStyleCreationContextGeneration = 0;
    m_pendingParagraphStyleCreation.clear();
    m_paragraphStyleCreationBlocked = true;
    m_paragraphStyleCreationError = m_error =
        "Paragraph-style creation timed out; unsaved state remains protected";
    emit changed();
    emit paragraphStyleCreationFinished(
        epoch, generation, styleName, false, m_paragraphStyleCreationError);
  });
  m_paragraphStyleDeletionDeadline = new QTimer(this);
  m_paragraphStyleDeletionDeadline->setSingleShot(true);
  connect(m_paragraphStyleDeletionDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingParagraphStyleDeletionIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation =
        m_pendingParagraphStyleDeletionCatalogueGeneration;
    const auto styleName = m_pendingParagraphStyleDeletion;
    m_pendingParagraphStyleDeletionIntent =
        m_pendingParagraphStyleDeletionCatalogueGeneration = 0;
    m_pendingParagraphStyleDeletion.clear();
    m_paragraphStyleDeletionBlocked = true;
    m_paragraphStyleDeletionError = m_error =
        "Paragraph-style deletion timed out; unsaved state remains protected";
    emit changed();
    emit paragraphStyleDeletionFinished(
        epoch, generation, styleName, false, m_paragraphStyleDeletionError);
  });
  m_languageDeadline = new QTimer(this);
  m_languageDeadline->setSingleShot(true);
  connect(m_languageDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingLanguageIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingLanguageContextGeneration;
    const auto scope = m_pendingLanguageScope;
    const auto language = m_pendingLanguageName;
    m_pendingLanguageIntent = m_pendingLanguageContextGeneration = 0;
    m_pendingLanguageScope.clear();
    m_pendingLanguageName.clear();
    m_languageSelectionBlocked = true;
    m_languageSelectionError = m_error =
        "Language selection timed out; unsaved state remains protected";
    emit changed();
    emit languageSelectionFinished(epoch, generation, scope, language, false,
                                   m_languageSelectionError);
  });
  m_specialCharacterDeadline = new QTimer(this);
  m_specialCharacterDeadline->setSingleShot(true);
  connect(m_specialCharacterDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingSpecialCharacterIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingSpecialCharacterContextGeneration;
    const auto symbols = m_pendingSpecialCharacterSymbols;
    const auto fontName = m_pendingSpecialCharacterFontName;
    m_pendingSpecialCharacterIntent =
        m_pendingSpecialCharacterContextGeneration = 0;
    m_pendingSpecialCharacterSymbols.clear();
    m_pendingSpecialCharacterFontName.clear();
    m_specialCharacterBlocked = true;
    m_specialCharacterError = m_error =
        "Special-character insertion timed out; unsaved state remains protected";
    emit changed();
    emit specialCharacterFinished(epoch, generation, symbols, fontName, false,
                                  m_specialCharacterError);
  });
  m_tableOfContentsDeadline = new QTimer(this);
  m_tableOfContentsDeadline->setSingleShot(true);
  connect(m_tableOfContentsDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableOfContentsIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTableOfContentsContextGeneration;
    m_pendingTableOfContentsIntent =
        m_pendingTableOfContentsContextGeneration = 0;
    m_tableOfContentsBlocked = true;
    m_tableOfContentsError = m_error =
        "Table-of-contents insertion timed out; reopen before retrying. Unsaved state remains protected";
    emit changed();
    emit tableOfContentsFinished(epoch, generation, false,
                                 m_tableOfContentsError);
  });
  m_tableCaptionDeadline = new QTimer(this);
  m_tableCaptionDeadline->setSingleShot(true);
  connect(m_tableCaptionDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableCaptionIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTableCaptionContextGeneration;
    const auto tableGeneration =
        m_pendingTableCaptionTableContextGeneration;
    const auto caption = m_pendingTableCaptionText;
    m_pendingTableCaptionIntent = m_pendingTableCaptionContextGeneration =
        m_pendingTableCaptionTableContextGeneration = 0;
    m_pendingTableCaptionText.clear();
    m_tableCaptionBlocked = true;
    m_tableCaptionError = m_error = tr(
        "Caption insertion timed out; reopen before retrying. Unsaved state remains protected");
    // A late native dialog response could still mutate the helper document.
    // Fence this epoch and retain the unresolved edit guard until an explicit
    // reopen replaces the helper; never accept a late result as current state.
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit tableCaptionFinished(epoch, generation, tableGeneration, caption,
                              false, m_tableCaptionError);
  });
  m_imageCaptionDeadline = new QTimer(this);
  m_imageCaptionDeadline->setSingleShot(true);
  connect(m_imageCaptionDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingImageCaptionIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingImageCaptionGraphicGeneration;
    const auto id = m_pendingImageCaptionGraphicId;
    const auto caption = m_pendingImageCaptionText;
    m_pendingImageCaptionIntent =
        m_pendingImageCaptionGraphicGeneration = 0;
    m_pendingImageCaptionGraphicId.clear();
    m_pendingImageCaptionText.clear();
    m_imageCaptionBlocked = true;
    m_imageCaptionError = m_error = tr(
        "Caption insertion timed out; reopen before retrying. Unsaved state remains protected");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit imageCaptionFinished(epoch, generation, id, caption, false,
                              m_imageCaptionError);
  });
  m_tableOfContentsUpdateDeadline = new QTimer(this);
  m_tableOfContentsUpdateDeadline->setSingleShot(true);
  connect(m_tableOfContentsUpdateDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableOfContentsUpdateIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation =
        m_pendingTableOfContentsUpdateContextGeneration;
    m_pendingTableOfContentsUpdateIntent =
        m_pendingTableOfContentsUpdateContextGeneration = 0;
    m_tableOfContentsUpdateBlocked = true;
    m_tableOfContentsUpdateError = m_error = tr(
        "Table-of-contents update timed out; reopen before retrying. Unsaved state remains protected");
    emit changed();
    emit tableOfContentsUpdateFinished(epoch, generation, false,
                                       m_tableOfContentsUpdateError);
  });
  m_fieldsUpdateDeadline = new QTimer(this);
  m_fieldsUpdateDeadline->setSingleShot(true);
  connect(m_fieldsUpdateDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingFieldsUpdateIntent)
      return;
    const auto epoch = m_epoch;
    m_pendingFieldsUpdateIntent = 0;
    m_fieldsUpdateBlocked = true;
    m_fieldsUpdateError = m_error = tr(
        "Field update timed out; reopen before retrying. Unsaved state remains protected");
    emit changed();
    emit fieldsUpdateFinished(epoch, false, m_fieldsUpdateError);
  });
  m_tableOfContentsRemovalDeadline = new QTimer(this);
  m_tableOfContentsRemovalDeadline->setSingleShot(true);
  connect(m_tableOfContentsRemovalDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableOfContentsRemovalIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation =
        m_pendingTableOfContentsRemovalContextGeneration;
    m_pendingTableOfContentsRemovalIntent =
        m_pendingTableOfContentsRemovalContextGeneration = 0;
    m_tableOfContentsRemovalBlocked = true;
    m_tableOfContentsRemovalError = m_error = tr(
        "Table-of-contents removal timed out; reopen before retrying. Unsaved state remains protected");
    emit changed();
    emit tableOfContentsRemovalFinished(epoch, generation, false,
                                        m_tableOfContentsRemovalError);
  });
  m_tableOfContentsEditDeadline = new QTimer(this);
  m_tableOfContentsEditDeadline->setSingleShot(true);
  connect(m_tableOfContentsEditDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableOfContentsEditIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTableOfContentsEditContextGeneration;
    const auto title = m_pendingTableOfContentsEditTitle;
    m_pendingTableOfContentsEditIntent =
        m_pendingTableOfContentsEditContextGeneration = 0;
    m_pendingTableOfContentsEditTitle.clear();
    m_tableOfContentsEditBlocked = true;
    m_tableOfContentsEditError = m_error = tr(
        "Table-of-contents edit timed out; reopen before retrying. Unsaved state remains protected");
    emit changed();
    emit tableOfContentsEditFinished(epoch, generation, title, false,
                                    m_tableOfContentsEditError);
  });
  connect(m_sectionState->renameDeadline, &QTimer::timeout, this, [this] {
    if (!m_sectionState->renameIntent)
      return;
    const auto epoch = m_epoch;
    const auto name = m_sectionState->renameName;
    m_sectionState->resetRename();
    m_sectionState->renameBlocked = true;
    // The helper owns a later operation deadline.  A request can therefore
    // still be queued or have an open native dialog when this UI deadline
    // expires.  Quarantine the entire session before releasing the visible
    // pending state: reopening goes through the bounded stop/restart path and
    // cannot race a late rename with Save or another edit.
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    m_sectionState->renameError = m_error = localizedSectionRenameError(
        "Section rename timed out; unsaved state remains protected");
    emit changed();
    emit sectionRenameFinished(epoch, {}, name, false, m_sectionState->renameError);
  });
  connect(m_sectionState->removalDeadline, &QTimer::timeout, this, [this] {
    if (!m_sectionState->removalIntent)
      return;
    const auto epoch = m_epoch;
    m_sectionState->resetRemoval();
    m_sectionState->removalBlocked = true;
    // The native dialog may already have staged removal before either the
    // commit or history receipt reaches this process.  Do not permit Save or
    // another edit to race a late completion from the helper.
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    m_sectionState->removalError = m_error = localizedSectionRemovalError(
        "Section removal timed out; unsaved state remains protected");
    emit changed();
    emit sectionRemovalFinished(epoch, false, m_sectionState->removalError);
  });
  m_formulaObjectDeadline = new QTimer(this);
  m_formulaObjectDeadline->setSingleShot(true);
  connect(m_formulaObjectDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingFormulaObjectIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingFormulaObjectContextGeneration;
    m_pendingFormulaObjectIntent =
        m_pendingFormulaObjectContextGeneration = 0;
    m_formulaObjectBlocked = true;
    m_formulaObjectError = m_error =
        "Formula Object insertion timed out; reopen before retrying. Unsaved state remains protected";
    emit changed();
    emit formulaObjectFinished(epoch, generation, false,
                               m_formulaObjectError);
  });
  m_tableSelectionDeadline = new QTimer(this);
  m_tableSelectionDeadline->setSingleShot(true);
  connect(m_tableSelectionDeadline, &QTimer::timeout, this, [this] {
    if (!m_tableSelectionTicket) return;
    const auto epoch = m_epoch, ticket = m_tableSelectionTicket;
    m_tableSelectionTicket = 0; m_tableSelectionCommand.clear(); m_tableSelectionBlocked = true;
    m_tableSelectionError = "Table selection timed out; reopen before retrying";
    emit changed();
    if (epoch == m_epoch)
      emit tableSelectionFinished(epoch, ticket, false, m_tableSelectionError);
  });
  m_imageAnchorDeadline = new QTimer(this);
  m_imageAnchorDeadline->setSingleShot(true);
  connect(m_imageAnchorDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingImageAnchorIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingImageAnchorGraphicGeneration;
    const auto id = m_pendingImageAnchorGraphicId;
    const auto uno = m_pendingImageAnchorCommand;
    m_pendingImageAnchorIntent = m_pendingImageAnchorGraphicGeneration = 0;
    m_pendingImageAnchorGraphicId.clear();
    m_pendingImageAnchorCommand.clear();
    m_imageAnchorBlocked = true;
    m_imageAnchorError = m_error =
        "Image anchoring timed out; reopen before retrying. Unsaved state remains protected";
    emit changed();
    emit imageAnchorFinished(epoch, generation, id, uno, false,
                             m_imageAnchorError);
  });
  m_imageArrangeState = new ImageArrangeSessionState(this);
  connect(m_imageArrangeState->deadline, &QTimer::timeout, this, [this] {
    if (!m_imageArrangeState->pending())
      return;
    const auto epoch = m_epoch;
    const auto intent = m_imageArrangeState->intent;
    const auto generation = m_imageArrangeState->generation;
    const auto id = m_imageArrangeState->id;
    const auto uno = m_imageArrangeState->uno;
    const auto problem = tr(
        "Image arrangement timed out; reopen before retrying. Unsaved state remains protected");
    m_imageArrangeState->quarantine(intent, problem);
    m_error = problem;
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit imageArrangeFinished(epoch, generation, id, uno, false, false,
                              problem);
  });
  m_imageAlignState = new ImageAlignSessionState(this);
  connect(m_imageAlignState->deadline, &QTimer::timeout, this, [this] {
    if (!m_imageAlignState->pending())
      return;
    const auto epoch = m_epoch;
    const auto intent = m_imageAlignState->intent;
    const auto generation = m_imageAlignState->generation;
    const auto id = m_imageAlignState->id;
    const auto uno = m_imageAlignState->uno;
    const auto problem = tr(
        "Image alignment timed out; reopen before retrying. Unsaved state remains protected");
    m_imageAlignState->quarantine(intent, problem);
    m_error = problem;
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit imageAlignFinished(epoch, generation, id, uno, false, false,
                            problem);
  });
  m_imageReplacementDeadline = new QTimer(this);
  m_imageReplacementDeadline->setSingleShot(true);
  connect(m_imageReplacementDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingImageReplacementIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingImageReplacementGraphicGeneration;
    const auto id = m_pendingImageReplacementGraphicId;
    m_pendingImageReplacementIntent =
        m_pendingImageReplacementGraphicGeneration = 0;
    m_pendingImageReplacementGraphicId.clear();
    m_imageReplacementBlocked = true;
    m_imageReplacementError = m_error =
        "Image replacement timed out; reopen before retrying. Unsaved state remains protected";
    emit changed();
    emit imageReplacementFinished(epoch, generation, id, false,
                                  m_imageReplacementError);
  });
  m_splitTableCellDeadline = new QTimer(this);
  m_splitTableCellDeadline->setSingleShot(true);
  connect(m_splitTableCellDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingSplitCellIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingSplitCellContextGeneration;
    const int amount = m_pendingSplitCellAmount;
    const bool horizontal = m_pendingSplitCellHorizontal;
    const bool proportional = m_pendingSplitCellProportional;
    m_pendingSplitCellIntent = m_pendingSplitCellContextGeneration = 0;
    m_pendingSplitCellAmount = 0;
    m_pendingSplitCellHorizontal = true;
    m_pendingSplitCellProportional = false;
    m_splitTableCellBlocked = true;
    m_splitTableCellError = m_error =
        "Split Cells timed out; reopen before retrying. Unsaved state remains protected";
    emit changed();
    emit splitTableCellFinished(epoch, generation, amount, horizontal,
                                proportional, false,
                                m_splitTableCellError);
  });
  m_tableBorderDeadline = new QTimer(this);
  m_tableBorderDeadline->setSingleShot(true);
  connect(m_tableBorderDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableBorderIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTableBorderContextGeneration;
    const auto preset = m_pendingTableBorderPreset;
    m_pendingTableBorderIntent = m_pendingTableBorderContextGeneration = 0;
    m_pendingTableBorderPreset.clear();
    m_tableBorderBlocked = true;
    m_tableBorderError = m_error =
        "Table Borders timed out; reopen before retrying. Unsaved state remains protected";
    emit changed();
    emit tableBorderFinished(epoch, generation, preset, false,
                             m_tableBorderError);
  });
  m_tableCellBackgroundDeadline = new QTimer(this);
  m_tableCellBackgroundDeadline->setSingleShot(true);
  connect(m_tableCellBackgroundDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableCellBackgroundIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTableCellBackgroundContextGeneration;
    const auto color = m_pendingTableCellBackgroundColor;
    m_pendingTableCellBackgroundIntent =
        m_pendingTableCellBackgroundContextGeneration = 0;
    m_pendingTableCellBackgroundColor.clear();
    m_tableCellBackgroundBlocked = true;
    m_tableCellBackgroundError = m_error =
        "Cell Background timed out; reopen before retrying. Unsaved state remains protected";
    emit changed();
    emit tableCellBackgroundFinished(epoch, generation, color, false,
                                     m_tableCellBackgroundError);
  });
  m_tableCellVerticalAlignmentDeadline = new QTimer(this);
  m_tableCellVerticalAlignmentDeadline->setSingleShot(true);
  connect(m_tableCellVerticalAlignmentDeadline, &QTimer::timeout, this,
          [this] {
            if (!m_pendingTableCellVerticalAlignmentIntent)
              return;
            const auto epoch = m_epoch;
            const auto generation =
                m_pendingTableCellVerticalAlignmentContextGeneration;
            const auto alignment = m_pendingTableCellVerticalAlignment;
            m_pendingTableCellVerticalAlignmentIntent =
                m_pendingTableCellVerticalAlignmentContextGeneration = 0;
            m_pendingTableCellVerticalAlignment.clear();
            m_tableCellVerticalAlignmentBlocked = true;
            m_tableCellVerticalAlignmentError = m_error =
                "Cell vertical alignment timed out; reopen before retrying. Unsaved state remains protected";
            emit changed();
            emit tableCellVerticalAlignmentFinished(
                epoch, generation, alignment, false,
                m_tableCellVerticalAlignmentError);
          });
  m_tableToTextDeadline = new QTimer(this);
  m_tableToTextDeadline->setSingleShot(true);
  connect(m_tableToTextDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTableToTextIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTableToTextContextGeneration;
    const auto delimiter = m_pendingTableToTextDelimiter;
    m_quarantinedTableToTextIntent = m_pendingTableToTextIntent;
    m_pendingTableToTextIntent =
        m_pendingTableToTextContextGeneration = 0;
    m_pendingTableToTextDelimiter.clear();
    m_pendingTableToTextWasDirty = false;
    m_pendingTableToTextWasConfirmedDirty = false;
    m_pendingTableToTextValidatedHistoryBoundary = false;
    m_pendingTableToTextNoMutationObserved = false;
    m_pendingTableToTextDirtyReason.clear();
    m_tableToTextBlocked = true;
    m_tableToTextError = m_error = tr(
        "Table to Text timed out; reopen before retrying. Unsaved state remains protected");
    // The helper may still execute the queued conversion. Keep its edit
    // intent and fence this epoch until a bounded reopen replaces the helper.
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit tableToTextFinished(epoch, generation, delimiter, false,
                             m_tableToTextError);
  });
  m_textToTableCaptureDeadline = new QTimer(this);
  m_textToTableCaptureDeadline->setSingleShot(true);
  connect(m_textToTableCaptureDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTextToTableCaptureTicket)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTextToTableCaptureGeneration;
    const auto ticket = m_pendingTextToTableCaptureTicket;
    clearTextToTablePreparation();
    m_textToTableBlocked = true;
    m_textToTableError = m_error = tr(
        "Text to Table selection capture timed out; choose it again after reopening");
    emit changed();
    emit textToTablePrepared(epoch, generation, ticket, false,
                             m_textToTableError);
  });
  m_textToTableDeadline = new QTimer(this);
  m_textToTableDeadline->setSingleShot(true);
  connect(m_textToTableDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingTextToTableIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingTextToTableContextGeneration;
    const auto ticket = m_pendingTextToTableSelectionTicket;
    m_quarantinedTextToTableIntent = m_pendingTextToTableIntent;
    clearTextToTableConversion();
    m_textToTableBlocked = true;
    m_textToTableError = m_error = tr(
        "Text to Table timed out; reopen before retrying. Unsaved state remains protected");
    // The helper may still execute the queued mutation. Retain its edit intent
    // and fence the epoch until a bounded reopen replaces the helper.
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit textToTableFinished(epoch, generation, ticket, false,
                             m_textToTableError);
  });
  m_sortCaptureDeadline = new QTimer(this);
  m_sortCaptureDeadline->setSingleShot(true);
  connect(m_sortCaptureDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingSortCaptureTicket)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingSortCaptureGeneration;
    const auto ticket = m_pendingSortCaptureTicket;
    const auto mode = m_pendingSortCaptureMode;
    clearSortPreparation();
    m_sortBlocked = true;
    m_sortError = m_error = tr(
        "Sort selection capture timed out; choose it again after reopening");
    emit changed();
    emit sortSelectionPrepared(epoch, generation, ticket, mode, false,
                               m_sortError);
  });
  m_sortDeadline = new QTimer(this);
  m_sortDeadline->setSingleShot(true);
  connect(m_sortDeadline, &QTimer::timeout, this, [this] {
    if (!m_pendingSortIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_pendingSortContextGeneration;
    const auto ticket = m_pendingSortSelectionTicket;
    const auto mode = m_pendingSortMode;
    const bool descending = m_pendingSortDescending;
    m_quarantinedSortIntent = m_pendingSortIntent;
    clearSortOperation();
    m_sortBlocked = true;
    m_sortError = m_error = tr(
        "Sort timed out; reopen before retrying. Unsaved state remains protected");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit sortSelectionFinished(epoch, generation, ticket, mode, descending,
                               false, m_sortError);
  });
  m_wordCount.deadline = new QTimer(this);
  m_wordCount.deadline->setSingleShot(true);
  connect(m_wordCount.deadline, &QTimer::timeout, this, [this] {
    if (m_wordCount.closing) {
      m_wordCount.liveTicket = 0;
      m_wordCount.closing = false;
      m_wordCount.blocked = true;
      m_wordCount.error = m_error =
          tr("Word Count could not close safely; reopen before retrying");
      emit changed();
      return;
    }
    if (!m_wordCount.ticket)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_wordCount.contextGeneration;
    const auto ticket = m_wordCount.ticket;
    if (m_wordCount.requestedLive)
      m_wordCount.expiredLiveTicket = ticket;
    m_wordCount.ticket = m_wordCount.contextGeneration = 0;
    m_wordCount.requestedLive = false;
    m_wordCount.blocked = true;
    m_wordCount.error = m_error = tr(
        "Word Count timed out; reopen before retrying");
    emit changed();
    emit wordCountFinished(epoch, generation, ticket, {}, false,
                           m_wordCount.error);
  });
  connect(m_spellingState->deadline, &QTimer::timeout, this, [this] {
    const auto epoch = m_epoch;
    if (m_spellingState->ticket) {
      const auto generation = m_spellingState->contextGeneration;
      const auto ticket = m_spellingState->ticket;
      m_spellingState->ticket = m_spellingState->contextGeneration = 0;
      m_spellingState->blocked = true;
      m_spellingState->error = m_error = tr(
          "Spelling timed out; reopen before retrying");
      emit changed();
      emit spellingDialogPrepared(epoch, generation, ticket, {}, false,
                                  m_spellingState->error);
      return;
    }
    if (!m_spellingState->intent)
      return;
    const auto generation = m_spellingState->pendingContextGeneration;
    const auto preparationTicket =
        m_spellingState->preparationTicket;
    m_spellingState->intent = 0;
    m_spellingState->preparationTicket = 0;
    m_spellingState->pendingContextGeneration = 0;
    m_spellingState->preparedTicket =
        m_spellingState->preparedContextGeneration = 0;
    m_spellingState->preparedData.clear();
    m_spellingState->blocked = true;
    m_spellingState->error = m_error = tr(
        "Spelling correction timed out; unsaved state remains protected");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit spellingSuggestionApplied(epoch, generation, preparationTicket,
                                   false, m_spellingState->error);
  });
  connect(m_thesaurusState->deadline, &QTimer::timeout, this, [this] {
    const auto epoch = m_epoch;
    if (m_thesaurusState->ticket) {
      const auto generation = m_thesaurusState->contextGeneration;
      const auto ticket = m_thesaurusState->ticket;
      m_thesaurusState->reset();
      m_thesaurusState->blocked = true;
      m_thesaurusState->error = m_error = tr(
          "Thesaurus timed out; reopen before retrying");
      emit changed();
      emit thesaurusPrepared(epoch, generation, ticket, {}, false,
                             m_thesaurusState->error);
      return;
    }
    if (!m_thesaurusState->intent)
      return;
    const auto generation = m_thesaurusState->contextGeneration;
    const auto preparationTicket = m_thesaurusState->preparationTicket;
    m_thesaurusState->reset();
    m_thesaurusState->blocked = true;
    m_thesaurusState->error = m_error = tr(
        "Thesaurus replacement timed out; unsaved state remains protected");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit thesaurusAlternativeApplied(epoch, generation, preparationTicket,
                                     false, m_thesaurusState->error);
  });
  m_documentPropertiesDeadline = new QTimer(this);
  m_documentPropertiesDeadline->setSingleShot(true);
  connect(m_documentPropertiesDeadline, &QTimer::timeout, this, [this] {
    const auto epoch = m_epoch;
    if (m_documentPropertiesTicket) {
      const auto generation = m_documentPropertiesContextGeneration;
      const auto ticket = m_documentPropertiesTicket;
      m_documentPropertiesTicket = m_documentPropertiesContextGeneration = 0;
      m_documentPropertiesBlocked = true;
      m_documentPropertiesError = m_error = tr(
          "Document Properties timed out; reopen before retrying");
      emit changed();
      emit documentPropertiesPrepared(epoch, generation, ticket, {}, false,
                                      m_documentPropertiesError);
      return;
    }
    if (!m_pendingDocumentPropertiesIntent)
      return;
    const auto generation = m_pendingDocumentPropertiesContextGeneration;
    const auto ticket = m_pendingDocumentPropertiesPreparationTicket;
    m_documentPropertiesBlocked = true;
    m_documentPropertiesError = m_error = tr(
        "Document Properties timed out; unsaved state remains protected. Reopen before retrying");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    m_pendingDocumentPropertiesIntent = 0;
    m_pendingDocumentPropertiesPreparationTicket = 0;
    m_pendingDocumentPropertiesContextGeneration = 0;
    m_pendingDocumentPropertiesData.clear();
    emit changed();
    emit documentPropertiesUpdated(epoch, generation, ticket, {}, false,
                                   m_documentPropertiesError);
  });
  connect(m_paragraphIndentState->deadline, &QTimer::timeout, this, [this] {
    const auto epoch = m_epoch;
    if (m_paragraphIndentState->ticket) {
      const auto generation = m_paragraphIndentState->contextGeneration;
      const auto ticket = m_paragraphIndentState->ticket;
      m_paragraphIndentState->ticket =
          m_paragraphIndentState->contextGeneration = 0;
      m_paragraphIndentState->blocked = true;
      m_paragraphIndentState->error = m_error =
          tr("Paragraph indents timed out; reopen before retrying");
      emit changed();
      emit paragraphIndentsPrepared(epoch, generation, ticket, {}, false,
                                    m_paragraphIndentState->error);
      return;
    }
    if (!m_paragraphIndentState->intent)
      return;
    const auto generation = m_paragraphIndentState->contextGeneration;
    const auto ticket = m_paragraphIndentState->preparationTicket;
    m_paragraphIndentState->blocked = true;
    m_paragraphIndentState->error = m_error = tr(
        "Paragraph indents timed out; unsaved state remains protected. Reopen before retrying");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    m_paragraphIndentState->intent = 0;
    m_paragraphIndentState->preparationTicket = 0;
    m_paragraphIndentState->targetData.clear();
    emit changed();
    emit paragraphIndentsUpdated(epoch, generation, ticket, {}, false,
                                 m_paragraphIndentState->error);
  });
  connect(m_pageColumnsState->deadline, &QTimer::timeout, this, [this] {
    const auto epoch = m_epoch;
    auto *state = m_pageColumnsState;
    if (state->ticket) {
      const auto generation = state->contextGeneration;
      const auto ticket = state->ticket;
      state->ticket = state->contextGeneration = 0;
      state->blocked = true;
      state->error = m_error =
          tr("Page columns timed out; reopen before retrying");
      emit changed();
      emit pageColumnsPrepared(epoch, generation, ticket, {}, false,
                               state->error);
      return;
    }
    if (!state->intent)
      return;
    const auto generation = state->contextGeneration;
    const auto ticket = state->preparationTicket;
    state->blocked = true;
    state->error = m_error = tr(
        "Page columns timed out; unsaved state remains protected. Reopen before retrying");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    state->intent = state->preparationTicket = 0;
    state->targetData.clear();
    emit changed();
    emit pageColumnsUpdated(epoch, generation, ticket, {}, false,
                            state->error);
  });
  connect(m_characterFormatState->deadline, &QTimer::timeout, this, [this] {
    const auto epoch = m_epoch;
    auto *state = m_characterFormatState;
    if (state->ticket) {
      const auto generation = state->contextGeneration;
      const auto ticket = state->ticket;
      state->ticket = state->contextGeneration = 0;
      state->blocked = true;
      state->error = m_error =
          tr("Character format timed out; reopen before retrying");
      emit changed();
      emit characterFormatPrepared(epoch, generation, ticket, {}, false,
                                   state->error);
      return;
    }
    if (!state->intent)
      return;
    const auto generation = state->contextGeneration;
    const auto ticket = state->preparationTicket;
    state->blocked = true;
    state->error = m_error = tr(
        "Character format timed out; unsaved state remains protected. Reopen before retrying");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    state->intent = state->preparationTicket = 0;
    state->targetData.clear();
    emit changed();
    emit characterFormatUpdated(epoch, generation, ticket, {}, false,
                                state->error);
  });
  m_commentNavigationDeadline = new QTimer(this);
  m_commentNavigationDeadline->setSingleShot(true);
  connect(m_commentNavigationDeadline, &QTimer::timeout, this, [this] {
    if (!m_commentNavigationTicket) return;
    const auto epoch = m_epoch, ticket = m_commentNavigationTicket;
    const auto id = m_pendingCommentNavigationId;
    m_commentNavigationTicket = 0;
    m_pendingCommentNavigationGeneration = 0;
    m_pendingCommentNavigationId.clear();
    m_commentNavigationBlocked = true;
    m_commentNavigationError =
        "Comment navigation timed out; reopen before retrying";
    emit changed();
    if (epoch == m_epoch)
      emit commentNavigationFinished(epoch, ticket, id, {},
                                     m_commentNavigationError);
  });
  connect(m_bookmarkState->deletionDeadline, &QTimer::timeout, this, [this] {
    if (!m_bookmarkState->deletionIntent)
      return;
    const auto epoch = m_epoch;
    const auto generation = m_bookmarkState->deletionGeneration;
    const auto name = m_bookmarkState->deletionName;
    const auto intent = m_bookmarkState->deletionIntent;
    m_bookmarkState->resetDeletion();
    m_bookmarkState->quarantinedDeletionIntent = intent;
    m_bookmarkState->deletionBlocked = true;
    m_bookmarkState->deletionError = m_error = localizedBookmarkDeletionError(
        QStringLiteral(
            "Bookmark deletion timed out; reopen before retrying. Unsaved state remains protected"));
    // The native command may still execute after the GUI deadline. Retain or
    // restore the edit guard, and fence the old helper until reopen establishes
    // a fresh document epoch.
    m_unconfirmedEdits.insert(intent);
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit bookmarkDeletionFinished(epoch, generation, name, false,
                                  m_bookmarkState->deletionError);
  });
  connect(m_bookmarkState->navigationDeadline, &QTimer::timeout, this, [this] {
    if (!m_bookmarkState->navigationTicket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_bookmarkState->navigationTicket;
    const auto generation = m_bookmarkState->navigationGeneration;
    const auto name = m_bookmarkState->navigationName;
    // The helper may still execute the queued exact-name navigation after the
    // GUI deadline.  Its cursor is therefore unknowable until bounded helper
    // teardown/reopen; do not accept an edit that could land at that late
    // target.  Existing dirty state remains protected by the recovery gate.
    quarantineBookmarkNavigation(
        tr("Bookmark navigation timed out; reopen before retrying"));
    emit changed();
    if (epoch == m_epoch)
      emit bookmarkNavigationFinished(
          epoch, ticket, name, generation, {}, 0, {},
          m_bookmarkState->navigationError);
  });
  m_redlineNavigationDeadline = new QTimer(this);
  m_redlineNavigationDeadline->setSingleShot(true);
  connect(m_redlineNavigationDeadline, &QTimer::timeout, this, [this] {
    if (!m_redlineNavigationTicket) return;
    const auto epoch = m_epoch, ticket = m_redlineNavigationTicket;
    const auto id = m_pendingRedlineNavigationId;
    m_redlineNavigationTicket = 0;
    m_pendingRedlineNavigationGeneration = 0;
    m_pendingRedlineNavigationId.clear();
    m_redlineNavigationBlocked = true;
    m_redlineNavigationError =
        "Tracked-change navigation timed out; reopen before retrying";
    emit changed();
    if (epoch == m_epoch)
      emit redlineNavigationFinished(epoch, ticket, id, {},
                                     m_redlineNavigationError);
  });
  m_trackedChangesVisibilityDeadline = new QTimer(this);
  m_trackedChangesVisibilityDeadline->setSingleShot(true);
  connect(m_trackedChangesVisibilityDeadline, &QTimer::timeout, this, [this] {
    if (!m_trackedChangesVisibilityTicket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_trackedChangesVisibilityTicket;
    const bool target = m_trackedChangesVisibilityTarget;
    m_trackedChangesVisibilityTicket = 0;
    m_trackedChangesVisibilityTarget = false;
    m_trackedChangesVisibilityBlocked = true;
    m_trackedChangesVisibilityError =
        "Tracked-change visibility timed out; reopen before retrying";
    emit changed();
    emit trackedChangesVisibilityFinished(
        epoch, ticket, target, m_trackedChangesVisibilityError);
  });
  m_formattingMarksDeadline = new QTimer(this);
  m_formattingMarksDeadline->setSingleShot(true);
  connect(m_formattingMarksDeadline, &QTimer::timeout, this, [this] {
    if (!m_formattingMarksTicket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_formattingMarksTicket;
    const bool target = m_formattingMarksTarget;
    m_formattingMarksTicket = 0;
    m_formattingMarksTarget = false;
    m_formattingMarksBlocked = true;
    m_formattingMarksError =
        "Formatting-marks update timed out; reopen before retrying";
    m_error = m_formattingMarksError;
    emit changed();
    emit formattingMarksFinished(epoch, ticket, target,
                                 m_formattingMarksError);
  });
  connect(m_viewLayoutState->deadline, &QTimer::timeout, this, [this] {
    if (!m_viewLayoutState->ticket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_viewLayoutState->ticket;
    const auto mode = m_viewLayoutState->target;
    const auto problem = tr(
        "Page view layout update timed out; reopen before retrying");
    m_viewLayoutState->finish({}, problem, true);
    m_error = problem;
    emit changed();
    emit viewLayoutFinished(epoch, ticket, mode, false, problem);
  });
  connect(m_selectionModeState->deadline, &QTimer::timeout, this, [this] {
    if (!m_selectionModeState->ticket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_selectionModeState->ticket;
    const int mode = m_selectionModeState->target;
    const auto problem = tr(
        "Selection mode update timed out; reopen before retrying");
    m_selectionModeState->finish(-1, problem, true);
    m_error = problem;
    emit changed();
    emit selectionModeFinished(epoch, ticket, mode, false, problem);
  });
  m_spellcheckDeadline = new QTimer(this);
  m_spellcheckDeadline->setSingleShot(true);
  connect(m_spellcheckDeadline, &QTimer::timeout, this, [this] {
    if (!m_spellcheckTicket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_spellcheckTicket;
    const bool target = m_spellcheckTarget;
    m_spellcheckTicket = 0;
    m_spellcheckTarget = false;
    m_spellcheckBlocked = true;
    m_spellcheckError =
        tr("Automatic spellcheck update timed out; reopen before retrying");
    m_error = m_spellcheckError;
    emit changed();
    emit spellcheckFinished(epoch, ticket, target, m_spellcheckError);
  });
  connect(m_onlineAutoFormatState->deadline, &QTimer::timeout, this, [this] {
    if (!m_onlineAutoFormatState->ticket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_onlineAutoFormatState->ticket;
    const bool target = m_onlineAutoFormatState->target;
    const auto problem = tr(
        "Automatic formatting while typing timed out; reopen before retrying");
    m_onlineAutoFormatState->finish(false, problem, true);
    m_error = problem;
    emit changed();
    emit onlineAutoFormatFinished(epoch, ticket, target, problem);
  });
  m_formatPaintbrushDeadline = new QTimer(this);
  m_formatPaintbrushDeadline->setSingleShot(true);
  connect(m_formatPaintbrushDeadline, &QTimer::timeout, this, [this] {
    if (!m_formatPaintbrushTicket)
      return;
    const auto epoch = m_epoch;
    const auto ticket = m_formatPaintbrushTicket;
    const bool target = m_formatPaintbrushTarget;
    m_formatPaintbrushTicket = 0;
    m_formatPaintbrushTarget = false;
    m_formatPaintbrushBlocked = true;
    m_formatPaintbrushError = tr(
        "Clone Formatting state update timed out; reopen before retrying");
    m_error = m_formatPaintbrushError;
    emit changed();
    emit formatPaintbrushStateFinished(epoch, ticket, target,
                                       m_formatPaintbrushError);
  });
  qRegisterMetaType<TileBatch>();
  m_engine = new LibreOfficeEngine(std::move(config), m_latest);
  m_engine->moveToThread(&m_thread);
  connect(m_engine, &LibreOfficeEngine::processStarted, this,
          [this](qint64 pid) {
            m_processId = pid;
            emit changed();
          });
  connect(&m_thread, &QThread::finished, m_engine, &QObject::deleteLater);
  connect(m_engine, &LibreOfficeEngine::initialized, this, [this](quint64 e) {
    if (e == m_epoch && !m_ready) {
      m_engineInitialized = true;
      m_lifecycle = Ready;
      emit changed();
    }
  });
  connect(m_engine, &LibreOfficeEngine::literalSearchCapabilities, this,
          [this](quint64 epoch, bool wholeWords, bool scopedReplace,
                 bool scopedFindAll, bool matchDiacritics,
                 bool regularExpression, bool regularExpressionReplace,
                 bool scopedRegularExpression) {
            if (epoch != m_epoch)
              return;
            m_wholeWordSearchEpoch = wholeWords ? epoch : 0;
            m_diacriticSearchEpoch = matchDiacritics ? epoch : 0;
            m_regularExpressionSearchEpoch = regularExpression ? epoch : 0;
            m_regularExpressionReplaceEpoch =
                regularExpressionReplace ? epoch : 0;
            m_scopedReplaceEpoch = scopedReplace ? epoch : 0;
            m_scopedFindAllEpoch = scopedFindAll ? epoch : 0;
            m_scopedRegularExpressionEpoch =
                scopedRegularExpression ? epoch : 0;
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::opened, this,
          [this](quint64 epoch, QSize size, int pages, double ms,
                 const QString &version, bool readOnly, const QStringList &fonts,
                 const QString &fontError, const QStringList &styles,
                 const QString &styleError,
                 const QStringList &characterStyles,
                 const QString &characterStyleError,
                 bool dictionaryAvailable) {
            if (epoch != m_epoch)
              return;
            m_ready = true; m_physicalPageCount = pages >= 1 && pages <= 65535 ? pages : 0;
            m_fontFamilies = fonts;
            m_fontCatalogueError = fontError;
            m_paragraphStyles = styles;
            m_styleCatalogueError = styleError;
            m_characterStyles = characterStyles;
            m_characterStyleCatalogueError = characterStyleError;
            m_spellcheckDictionaryAvailable = dictionaryAvailable;
            ++m_paragraphStyleCatalogueGeneration;
            m_loadReadOnly = readOnly;
            m_readOnly = m_loadReadOnly || m_viewReadOnly;
            if (m_readOnly) {
              m_listStructureState->clearObservedState();
              m_tableDistributeRowsState->clearObservedState();
            }
            m_lifecycle = DocumentOpen;
            m_size = size;
            m_openMs = ms;
            m_readyMs = m_openClock.nsecsElapsed() / 1e6;
            m_version = version;
            // The pinned Writer 25.8 SwViewOption default is Automatic.
            // Subsequent user changes are confirmed by the typed transaction.
            m_viewLayoutState->establishDefault();
            emit changed();
            emit invalidated();
          });
  connect(m_engine, &LibreOfficeEngine::failed, this,
          [this](quint64 epoch, const QString &error) {
            if (epoch != m_epoch)
              return;
            const bool copyOutputUnknown =
                copyPending() || m_copyOutputStateUnknown;
            m_error = error;
            m_ready = false;
            m_undoHistory.clear();
            m_redoHistory.clear();
            m_undoRedoHistoryGeneration = 0;
            m_undoRedoHistoryError = error;
            const auto viewLayoutTicket = m_viewLayoutState->ticket;
            const auto viewLayoutTarget = m_viewLayoutState->target;
            m_viewLayoutState->failDisconnected(error);
            const auto selectionModeTicket = m_selectionModeState->ticket;
            const int selectionModeTarget = m_selectionModeState->target;
            m_selectionModeState->failDisconnected(error);
            const auto onlineAutoFormatTicket = m_onlineAutoFormatState->ticket;
            const bool onlineAutoFormatTarget = m_onlineAutoFormatState->target;
            m_onlineAutoFormatState->failDisconnected(error);
            const auto pageTicket = m_pageTicket; const auto page = m_requestedPage;
            m_pageDeadline->stop(); m_pageTicket = 0; m_pageBlocked = true; m_pageError = error;
            m_physicalPageCount = m_currentPhysicalPage = 0;
            m_currentPhysicalPageExtent = {};
            m_viewportGeneration = 0;
            m_visiblePageGeometryGeneration = 0;
            m_requestedVisibleArea = {};
            m_visiblePageGeometryKnown = false;
            m_visiblePhysicalPageCount = m_visiblePhysicalPage = 0;
            m_visiblePhysicalPageExtent = {};
            m_visiblePhysicalPages.clear();
            m_visiblePageStatus.clear();
            m_visiblePageGeometryError = error;
            const auto findTicket = m_findTicket;
            const bool findAll = m_pendingFindAll;
            m_findDeadline->stop(); m_findTicket = 0; m_pendingFindText.clear();
            m_pendingFindAll = false;
            m_pendingFindRegularExpression = false;
            m_scopedRegularExpressionEpoch = 0;
            m_findBlocked = true; m_findError = error;
            const auto literalReplaceMatchTicket =
                m_literalReplaceSourceMatchTicket;
            const bool literalReplaceAll = m_literalReplaceAll;
            m_literalReplaceDeadline->stop();
            m_literalReplaceIntent = m_literalReplaceSourceMatchTicket = 0;
            m_literalReplaceSearch.clear(); m_literalReplacement.clear();
            m_literalReplaceBackward = m_literalReplaceMatchCase =
                m_literalReplaceWholeWords = m_literalReplaceMatchDiacritics =
                m_literalReplaceRegularExpression = false;
            m_literalReplaceAll = false;
            m_literalReplaceBlocked = true; m_literalReplaceError = error;
            m_findMatchTicket = m_findMatchContextGeneration = 0;
            m_findMatchText.clear(); m_findMatchSelected.clear();
            m_findMatchRegularExpression = false;
            m_findMatchAwaitingContext = false;
            const auto tableSelectionTicket = m_tableSelectionTicket;
            m_tableSelectionDeadline->stop(); m_tableSelectionTicket = 0;
            m_tableSelectionCommand.clear();
            m_tableSelectionBlocked = true; m_tableSelectionError = error;
            const auto bookmarkNavigationTicket =
                m_bookmarkState->navigationTicket;
            const auto bookmarkNavigationGeneration =
                m_bookmarkState->navigationGeneration;
            const auto bookmarkNavigationName =
                m_bookmarkState->navigationName;
            const auto bookmarkDeletionIntent =
                m_bookmarkState->deletionIntent;
            const auto bookmarkDeletionGeneration =
                m_bookmarkState->deletionGeneration;
            const auto bookmarkDeletionName = m_bookmarkState->deletionName;
            const auto commentNavigationTicket = m_commentNavigationTicket;
            const auto commentNavigationId = m_pendingCommentNavigationId;
            m_commentNavigationDeadline->stop();
            m_commentNavigationTicket = 0;
            m_pendingCommentNavigationGeneration = 0;
            m_pendingCommentNavigationId.clear();
            m_commentNavigationBlocked = true;
            m_commentNavigationError = error;
            const auto commentDeletionIntent = m_pendingCommentDeletionIntent;
            const auto commentDeletionGeneration = m_pendingCommentDeletionGeneration;
            const auto commentDeletionId = m_pendingCommentDeletionId;
            m_pendingCommentDeletionIntent = 0;
            m_pendingCommentDeletionGeneration = 0;
            m_pendingCommentDeletionId.clear();
            m_commentDeletionBlocked = true;
            m_commentDeletionError = error;
            m_selectedCommentId.clear();
            m_comments.clear();
            m_commentCatalogueGeneration = 0;
            m_commentCatalogueError = error;
            const auto redlineNavigationTicket = m_redlineNavigationTicket;
            const auto redlineNavigationId = m_pendingRedlineNavigationId;
            m_redlineNavigationDeadline->stop();
            m_redlineNavigationTicket = 0;
            m_pendingRedlineNavigationGeneration = 0;
            m_pendingRedlineNavigationId.clear();
            m_redlineNavigationBlocked = true;
            m_redlineNavigationError = error;
            const auto redlineDecisionIntent = m_redlineDecisionState->intent;
            const auto redlineDecisionGeneration =
                m_redlineDecisionState->generation;
            const auto redlineDecisionId = m_redlineDecisionState->id;
            const auto redlineDecisionAction = m_redlineDecisionState->action;
            m_redlineDecisionState->failDisconnected(error);
            m_selectedRedlineId.clear();
            m_redlines.clear();
            m_redlineCatalogueGeneration = 0;
            m_redlineCatalogueError = error;
            const auto trackedChangesVisibilityTicket =
                m_trackedChangesVisibilityTicket;
            const bool trackedChangesVisibilityTarget =
                m_trackedChangesVisibilityTarget;
            m_trackedChangesVisibilityDeadline->stop();
            m_trackedChangesVisibilityTicket = 0;
            m_trackedChangesVisibilityKnown = false;
            m_trackedChangesVisible = false;
            m_trackedChangesVisibilityTarget = false;
            m_trackedChangesVisibilityBlocked = true;
            m_trackedChangesVisibilityError = error;
            const auto formattingMarksTicket = m_formattingMarksTicket;
            const bool formattingMarksTarget = m_formattingMarksTarget;
            m_formattingMarksDeadline->stop();
            m_formattingMarksTicket = 0;
            m_formattingMarksKnown = false;
            m_formattingMarksVisible = false;
            m_formattingMarksTarget = false;
            m_formattingMarksBlocked = true;
            m_formattingMarksError = error;
            const auto spellcheckTicket = m_spellcheckTicket;
            const bool spellcheckTarget = m_spellcheckTarget;
            m_spellcheckDeadline->stop();
            m_spellcheckTicket = 0;
            m_spellcheckDictionaryAvailable = false;
            m_spellcheckKnown = false;
            m_spellcheckEnabled = false;
            m_spellcheckTarget = false;
            m_spellcheckBlocked = true;
            m_spellcheckError = error;
            const auto formatPaintbrushTicket = m_formatPaintbrushTicket;
            const bool formatPaintbrushTarget = m_formatPaintbrushTarget;
            const auto formatPaintbrushIntent =
                m_formatPaintbrushMouseIntent;
            m_formatPaintbrushDeadline->stop();
            m_formatPaintbrushTicket = 0;
            m_formatPaintbrushMouseIntent = 0;
            m_formatPaintbrushKnown = false;
            m_formatPaintbrushActive = false;
            m_formatPaintbrushTarget = false;
            m_formatPaintbrushBlocked = true;
            m_formatPaintbrushError = error;
            const auto imageAnchorIntent = m_pendingImageAnchorIntent;
            const auto imageAnchorGeneration =
                m_pendingImageAnchorGraphicGeneration;
            const auto imageAnchorId = m_pendingImageAnchorGraphicId;
            const auto imageAnchorCommand = m_pendingImageAnchorCommand;
            m_imageAnchorDeadline->stop();
            m_pendingImageAnchorIntent =
                m_pendingImageAnchorGraphicGeneration = 0;
            m_pendingImageAnchorGraphicId.clear();
            m_pendingImageAnchorCommand.clear();
            m_imageAnchorBlocked = true;
            m_imageAnchorError = error;
            const auto imageArrangeIntent = m_imageArrangeState->intent;
            const auto imageArrangeGeneration =
                m_imageArrangeState->generation;
            const auto imageArrangeId = m_imageArrangeState->id;
            const auto imageArrangeCommand = m_imageArrangeState->uno;
            m_imageArrangeState->failDisconnected(error);
            const auto imageAlignIntent = m_imageAlignState->intent;
            const auto imageAlignGeneration =
                m_imageAlignState->generation;
            const auto imageAlignId = m_imageAlignState->id;
            const auto imageAlignCommand = m_imageAlignState->uno;
            m_imageAlignState->failDisconnected(error);
            const auto imageReplacementIntent =
                m_pendingImageReplacementIntent;
            const auto imageReplacementGeneration =
                m_pendingImageReplacementGraphicGeneration;
            const auto imageReplacementId =
                m_pendingImageReplacementGraphicId;
            m_imageReplacementDeadline->stop();
            m_pendingImageReplacementIntent =
                m_pendingImageReplacementGraphicGeneration = 0;
            m_pendingImageReplacementGraphicId.clear();
            m_imageReplacementBlocked = true;
            m_imageReplacementError = error;
            const auto imageResizeIntent = m_pendingImageResizeIntent;
            const auto imageResizeGeneration =
                m_pendingImageResizeGraphicGeneration;
            const auto imageResizeId = m_pendingImageResizeGraphicId;
            const auto imageResizeBounds = m_graphicBounds;
            m_pendingImageResizeIntent =
                m_pendingImageResizeGraphicGeneration = 0;
            m_pendingImageResizeGraphicId.clear();
            m_pendingImageResizeHandle = 0;
            m_pendingImageResizeStart = m_pendingImageResizeEnd = {};
            m_imageResizeBlocked = true;
            m_imageResizeError = error;
            const auto noteIntent = m_pendingNoteIntent;
            const auto noteContextGeneration =
                m_pendingNoteContextGeneration;
            const bool plainTextContentControlPending =
                m_pendingNoteCommand ==
                ".uno:InsertPlainTextContentControl";
            m_tableCommandsEnabled.clear();
            cancelImageCopy();
            m_writerGraphicId.clear();
            m_graphicBounds = {};
            m_graphicHandles.clear();
            m_graphicRotation = 0;
            m_imageWrapEnabled.clear();
            m_pageBreakEnabled = m_pageBreakPending = false; m_pendingPageBreakIntent = 0;
            m_columnBreakEnabled = m_pageNumberFieldEnabled = m_pageCountFieldEnabled = m_fixedDateFieldEnabled = m_titleFieldEnabled =
                m_footnoteEnabled = m_endnoteEnabled =
                    m_plainTextContentControlEnabled = m_notePending = false;
            m_pendingNoteIntent = m_pendingNoteContextGeneration = 0;
            m_pendingNoteCommand.clear();
            const auto bookmarkIntent = m_bookmarkState->insertionIntent;
            const auto bookmarkName = m_bookmarkState->insertionName;
            m_bookmarkState->failDisconnected(error);
            const auto sectionIntent = m_sectionState->insertionIntent;
            const auto sectionName = m_sectionState->insertionName;
            const auto sectionRenameIntent = m_sectionState->renameIntent;
            const auto sectionRenameName = m_sectionState->renameName;
            const auto sectionRemovalIntent = m_sectionState->removalIntent;
            m_sectionState->failDisconnected(error);
            const auto hyperlinkIntent = m_hyperlinkState->insertionIntent;
            const auto hyperlinkGeneration = m_hyperlinkState->insertionContextGeneration;
            const auto hyperlinkText = m_hyperlinkState->insertionText;
            const auto hyperlinkUrl = m_hyperlinkState->insertionUrl;
            const auto hyperlinkOpenRequest = m_hyperlinkState->openRequestId;
            const auto hyperlinkOpenUrl = m_hyperlinkState->openUrl;
            m_hyperlinkState->failDisconnected(
                error, hyperlinkOpenRequest
                    ? tr("The hyperlink request was cancelled because LibreOffice disconnected")
                    : QString());
            const auto textCaseIntent = m_pendingTextCaseIntent;
            const auto textCaseGeneration = m_pendingTextCaseContextGeneration;
            const auto textCaseCommand = m_pendingTextCaseCommand;
            m_textCaseDeadline->stop();
            m_pendingTextCaseIntent = m_pendingTextCaseContextGeneration = 0;
            m_pendingTextCaseCommand.clear();
            m_textCaseBlocked = true;
            m_textCaseError = error;
            const auto listActionIntent = m_pendingListActionIntent;
            const auto listActionGeneration =
                m_pendingListActionContextGeneration;
            const auto listActionCommand = m_pendingListActionCommand;
            m_listActionDeadline->stop();
            m_pendingListActionIntent =
                m_pendingListActionContextGeneration = 0;
            m_pendingListActionCommand.clear();
            m_listActionBlocked = true;
            m_listActionError = error;
            const auto listStructureIntent = m_listStructureState->intent;
            const auto listStructureGeneration =
                m_listStructureState->contextGeneration;
            const auto listStructureCommand = m_listStructureState->uno;
            m_listStructureState->failDisconnected(error);
            const auto fontSizeStepIntent = m_pendingFontSizeStepIntent;
            const auto fontSizeStepGeneration =
                m_pendingFontSizeStepContextGeneration;
            const auto fontSizeStepCommand = m_pendingFontSizeStepCommand;
            const auto fontSizeStepTarget = m_pendingFontSizeStepTarget;
            m_fontSizeStepDeadline->stop();
            m_pendingFontSizeStepIntent = 0;
            m_pendingFontSizeStepContextGeneration = 0;
            m_pendingFontSizeStepCommand.clear();
            m_pendingFontSizeStepTarget = 0.0;
            m_fontSizeStepResultConfirmed = false;
            m_fontSizeStepTargetObserved = false;
            m_fontSizeStepBlocked = true;
            m_fontSizeStepError = error;
            m_fontHeightKnown = false;
            m_fontHeightPoints = 0.0;
            m_fontHeightContextGeneration = 0;
            const auto paragraphStyleIntent =
                m_pendingParagraphStyleIntent;
            const auto paragraphStyleGeneration =
                m_pendingParagraphStyleContextGeneration;
            const auto paragraphStyleName = m_pendingParagraphStyle;
            m_paragraphStyleDeadline->stop();
            m_pendingParagraphStyleIntent =
                m_pendingParagraphStyleContextGeneration = 0;
            m_pendingParagraphStyle.clear();
            m_paragraphStyleUpdateBlocked = true;
            m_paragraphStyleUpdateError = error;
            const auto paragraphStyleCreationIntent =
                m_pendingParagraphStyleCreationIntent;
            const auto paragraphStyleCreationGeneration =
                m_pendingParagraphStyleCreationContextGeneration;
            const auto paragraphStyleCreationName =
                m_pendingParagraphStyleCreation;
            m_paragraphStyleCreationDeadline->stop();
            m_pendingParagraphStyleCreationIntent =
                m_pendingParagraphStyleCreationContextGeneration = 0;
            m_pendingParagraphStyleCreation.clear();
            m_paragraphStyleCreationBlocked = true;
            m_paragraphStyleCreationError = error;
            const auto paragraphStyleDeletionIntent =
                m_pendingParagraphStyleDeletionIntent;
            const auto paragraphStyleDeletionGeneration =
                m_pendingParagraphStyleDeletionCatalogueGeneration;
            const auto paragraphStyleDeletionName =
                m_pendingParagraphStyleDeletion;
            m_paragraphStyleDeletionDeadline->stop();
            m_pendingParagraphStyleDeletionIntent =
                m_pendingParagraphStyleDeletionCatalogueGeneration = 0;
            m_pendingParagraphStyleDeletion.clear();
            m_paragraphStyleDeletionBlocked = true;
            m_paragraphStyleDeletionError = error;
            const auto languageIntent = m_pendingLanguageIntent;
            const auto languageGeneration =
                m_pendingLanguageContextGeneration;
            const auto languageScope = m_pendingLanguageScope;
            const auto languageName = m_pendingLanguageName;
            m_languageDeadline->stop();
            m_pendingLanguageIntent =
                m_pendingLanguageContextGeneration = 0;
            m_pendingLanguageScope.clear();
            m_pendingLanguageName.clear();
            m_languageSelectionBlocked = true;
            m_languageSelectionError = error;
            const auto specialCharacterIntent = m_pendingSpecialCharacterIntent;
            const auto specialCharacterGeneration =
                m_pendingSpecialCharacterContextGeneration;
            const auto specialCharacterSymbols = m_pendingSpecialCharacterSymbols;
            const auto specialCharacterFontName = m_pendingSpecialCharacterFontName;
            m_specialCharacterDeadline->stop();
            m_pendingSpecialCharacterIntent =
                m_pendingSpecialCharacterContextGeneration = 0;
            m_pendingSpecialCharacterSymbols.clear();
            m_pendingSpecialCharacterFontName.clear();
            m_specialCharacterBlocked = true;
            m_specialCharacterError = error;
            const auto tableOfContentsIntent =
                m_pendingTableOfContentsIntent;
            const auto tableOfContentsGeneration =
                m_pendingTableOfContentsContextGeneration;
            m_tableOfContentsDeadline->stop();
            m_tableOfContentsEnabled = false;
            m_pendingTableOfContentsIntent =
                m_pendingTableOfContentsContextGeneration = 0;
            m_tableOfContentsBlocked = true;
            m_tableOfContentsError = error;
            const auto indexEntryIntent = m_indexEntryState->intent;
            const auto indexEntryGeneration =
                m_indexEntryState->contextGeneration;
            const auto indexEntryText = m_indexEntryState->selectedText;
            m_indexEntryState->deadline->stop();
            m_indexEntryState->enabled = false;
            m_indexEntryState->intent =
                m_indexEntryState->contextGeneration = 0;
            m_indexEntryState->selectedText.clear();
            m_indexEntryState->blocked = true;
            m_indexEntryState->error = error;
            const auto tableCaptionIntent = m_pendingTableCaptionIntent;
            const auto tableCaptionGeneration =
                m_pendingTableCaptionContextGeneration;
            const auto tableCaptionTableGeneration =
                m_pendingTableCaptionTableContextGeneration;
            const auto tableCaptionText = m_pendingTableCaptionText;
            m_tableCaptionDeadline->stop();
            m_tableCaptionEnabled = false;
            m_pendingTableCaptionIntent =
                m_pendingTableCaptionContextGeneration =
                    m_pendingTableCaptionTableContextGeneration = 0;
            m_pendingTableCaptionText.clear();
            m_tableCaptionBlocked = true;
            m_tableCaptionError = error;
            const auto imageCaptionIntent = m_pendingImageCaptionIntent;
            const auto imageCaptionGeneration =
                m_pendingImageCaptionGraphicGeneration;
            const auto imageCaptionId = m_pendingImageCaptionGraphicId;
            const auto imageCaptionText = m_pendingImageCaptionText;
            m_imageCaptionDeadline->stop();
            m_pendingImageCaptionIntent =
                m_pendingImageCaptionGraphicGeneration = 0;
            m_pendingImageCaptionGraphicId.clear();
            m_pendingImageCaptionText.clear();
            m_imageCaptionBlocked = true;
            m_imageCaptionError = error;
            const auto tableOfContentsUpdateIntent =
                m_pendingTableOfContentsUpdateIntent;
            const auto tableOfContentsUpdateGeneration =
                m_pendingTableOfContentsUpdateContextGeneration;
            m_tableOfContentsUpdateDeadline->stop();
            m_tableOfContentsUpdateEnabled = false;
            m_pendingTableOfContentsUpdateIntent =
                m_pendingTableOfContentsUpdateContextGeneration = 0;
            m_tableOfContentsUpdateBlocked = true;
            m_tableOfContentsUpdateError = error;
            const auto fieldsUpdateIntent = m_pendingFieldsUpdateIntent;
            m_fieldsUpdateDeadline->stop();
            m_pendingFieldsUpdateIntent = 0;
            m_fieldsUpdateBlocked = true;
            m_fieldsUpdateError = error;
            const auto tableOfContentsRemovalIntent =
                m_pendingTableOfContentsRemovalIntent;
            const auto tableOfContentsRemovalGeneration =
                m_pendingTableOfContentsRemovalContextGeneration;
            m_tableOfContentsRemovalDeadline->stop();
            m_pendingTableOfContentsRemovalIntent =
                m_pendingTableOfContentsRemovalContextGeneration = 0;
            m_tableOfContentsRemovalBlocked = true;
            m_tableOfContentsRemovalError = error;
            const auto tableOfContentsEditIntent =
                m_pendingTableOfContentsEditIntent;
            const auto tableOfContentsEditGeneration =
                m_pendingTableOfContentsEditContextGeneration;
            const auto tableOfContentsEditTitle =
                m_pendingTableOfContentsEditTitle;
            m_tableOfContentsEditDeadline->stop();
            m_pendingTableOfContentsEditIntent =
                m_pendingTableOfContentsEditContextGeneration = 0;
            m_pendingTableOfContentsEditTitle.clear();
            m_tableOfContentsEditBlocked = true;
            m_tableOfContentsEditError = error;
            const auto formulaObjectIntent = m_pendingFormulaObjectIntent;
            const auto formulaObjectGeneration =
                m_pendingFormulaObjectContextGeneration;
            m_formulaObjectDeadline->stop();
            m_pendingFormulaObjectIntent =
                m_pendingFormulaObjectContextGeneration = 0;
            m_formulaObjectBlocked = true;
            m_formulaObjectError = error;
            const auto documentInsertionIntent =
                m_pendingDocumentInsertionIntent;
            const auto documentInsertionName =
                m_pendingDocumentInsertionName;
            m_pendingDocumentInsertionIntent = 0;
            m_pendingDocumentInsertionName.clear();
            m_documentInsertionBlocked = true;
            m_documentInsertionError = error;
            const auto referenceIntent = m_referenceState->intent;
            const auto referenceGeneration = m_referenceState->contextGeneration;
            const auto referenceTarget = m_referenceState->target;
            m_referenceState->failDisconnected(error);
            const auto currentFieldUpdateTicket =
                m_currentFieldUpdateState->ticket;
            const auto currentFieldUpdateGeneration =
                m_currentFieldUpdateState->generation;
            m_currentFieldUpdateState->failDisconnected(error);
            const auto commentIntent = m_pendingCommentIntent;
            const auto commentGeneration = m_pendingCommentContextGeneration;
            const auto commentText = m_pendingCommentText;
            const auto commentAuthor = m_pendingCommentAuthor;
            m_commentEnabled = m_commentPending = false;
            m_commentBlocked = true;
            m_pendingCommentIntent = m_pendingCommentContextGeneration = 0;
            m_pendingCommentText.clear(); m_pendingCommentAuthor.clear();
            m_commentError = error;
            m_pendingWrapCommand.clear(); m_pendingWrapIntent = 0;
            m_pendingTableCommand.clear();
            m_pendingTableIntent = 0;
            const auto splitCellIntent = m_pendingSplitCellIntent;
            const auto splitCellGeneration =
                m_pendingSplitCellContextGeneration;
            const int splitCellAmount = m_pendingSplitCellAmount;
            const bool splitCellHorizontal = m_pendingSplitCellHorizontal;
            const bool splitCellProportional =
                m_pendingSplitCellProportional;
            m_splitTableCellDeadline->stop();
            m_pendingSplitCellIntent =
                m_pendingSplitCellContextGeneration = 0;
            m_pendingSplitCellAmount = 0;
            m_pendingSplitCellHorizontal = true;
            m_pendingSplitCellProportional = false;
            m_splitTableCellBlocked = true;
            m_splitTableCellError = error;
            const auto splitTableIntent = m_tableSplitState->intent;
            const auto splitTableGeneration =
                m_tableSplitState->contextGeneration;
            const int splitTableMode = m_tableSplitState->mode;
            m_tableSplitState->failDisconnected(error);
            const auto tableDistributeRowsIntent =
                m_tableDistributeRowsState->intent;
            const auto tableDistributeRowsGeneration =
                m_tableDistributeRowsState->contextGeneration;
            m_tableDistributeRowsState->failDisconnected(error);
            const auto tableBorderIntent = m_pendingTableBorderIntent;
            const auto tableBorderGeneration =
                m_pendingTableBorderContextGeneration;
            const auto tableBorderPreset = m_pendingTableBorderPreset;
            m_tableBorderDeadline->stop();
            m_pendingTableBorderIntent =
                m_pendingTableBorderContextGeneration = 0;
            m_pendingTableBorderPreset.clear();
            m_tableBorderBlocked = true;
            m_tableBorderError = error;
            const auto tableCellBackgroundIntent =
                m_pendingTableCellBackgroundIntent;
            const auto tableCellBackgroundGeneration =
                m_pendingTableCellBackgroundContextGeneration;
            const auto tableCellBackgroundColor =
                m_pendingTableCellBackgroundColor;
            m_tableCellBackgroundDeadline->stop();
            m_pendingTableCellBackgroundIntent =
                m_pendingTableCellBackgroundContextGeneration = 0;
            m_pendingTableCellBackgroundColor.clear();
            m_tableCellBackgroundBlocked = true;
            m_tableCellBackgroundError = error;
            const auto tableCellVerticalAlignmentIntent =
                m_pendingTableCellVerticalAlignmentIntent;
            const auto tableCellVerticalAlignmentGeneration =
                m_pendingTableCellVerticalAlignmentContextGeneration;
            const auto tableCellVerticalAlignment =
                m_pendingTableCellVerticalAlignment;
            m_tableCellVerticalAlignmentDeadline->stop();
            m_pendingTableCellVerticalAlignmentIntent =
                m_pendingTableCellVerticalAlignmentContextGeneration = 0;
            m_pendingTableCellVerticalAlignment.clear();
            m_tableCellVerticalAlignmentBlocked = true;
            m_tableCellVerticalAlignmentError = error;
            const auto tableToTextIntent = m_pendingTableToTextIntent;
            const auto tableToTextGeneration =
                m_pendingTableToTextContextGeneration;
            const auto tableToTextDelimiter = m_pendingTableToTextDelimiter;
            if (tableToTextIntent)
              m_quarantinedTableToTextIntent = tableToTextIntent;
            m_tableToTextDeadline->stop();
            m_pendingTableToTextIntent =
                m_pendingTableToTextContextGeneration = 0;
            m_pendingTableToTextDelimiter.clear();
            m_pendingTableToTextWasDirty = false;
            m_pendingTableToTextWasConfirmedDirty = false;
            m_pendingTableToTextValidatedHistoryBoundary = false;
            m_pendingTableToTextNoMutationObserved = false;
            m_pendingTableToTextDirtyReason.clear();
            m_tableToTextBlocked = true;
            m_tableToTextError = error;
            const auto textToTableCaptureTicket =
                m_pendingTextToTableCaptureTicket;
            const auto textToTableCaptureGeneration =
                m_pendingTextToTableCaptureGeneration;
            const auto textToTableIntent = m_pendingTextToTableIntent;
            const auto textToTableGeneration =
                m_pendingTextToTableContextGeneration;
            const auto textToTableSelectionTicket =
                m_pendingTextToTableSelectionTicket;
            if (textToTableIntent)
              m_quarantinedTextToTableIntent = textToTableIntent;
            clearTextToTablePreparation();
            clearTextToTableConversion();
            m_textToTableBlocked = true;
            m_textToTableError = error;
            const auto sortCaptureTicket = m_pendingSortCaptureTicket;
            const auto sortCaptureGeneration =
                m_pendingSortCaptureGeneration;
            const auto sortCaptureMode = m_pendingSortCaptureMode;
            const auto sortIntent = m_pendingSortIntent;
            const auto sortGeneration = m_pendingSortContextGeneration;
            const auto sortSelectionTicket = m_pendingSortSelectionTicket;
            const auto sortMode = m_pendingSortMode;
            const bool sortDescending = m_pendingSortDescending;
            const auto sortDisplayError = localizedSortError(error);
            if (sortIntent)
              m_quarantinedSortIntent = sortIntent;
            clearSortPreparation();
            clearSortOperation();
            m_sortBlocked = true;
            m_sortError = sortDisplayError;
            const auto wordCountTicket = m_wordCount.ticket;
            const auto wordCountGeneration = m_wordCount.contextGeneration;
            m_wordCount.deadline->stop();
            m_wordCount.ticket = m_wordCount.contextGeneration = 0;
            m_wordCount.liveTicket = m_wordCount.expiredLiveTicket = 0;
            m_wordCount.closing = m_wordCount.requestedLive = false;
            m_wordCount.blocked = true;
            m_wordCount.error = tr(
                "Word Count helper disconnected; reopen before retrying");
            const auto spellingDialogTicket = m_spellingState->ticket;
            const auto spellingDialogIntent =
                m_spellingState->intent;
            const auto spellingDialogGeneration = spellingDialogTicket
                ? m_spellingState->contextGeneration
                : m_spellingState->pendingContextGeneration;
            const auto spellingDialogPreparationTicket =
                m_spellingState->preparationTicket;
            m_spellingState->deadline->stop();
            m_spellingState->ticket = m_spellingState->contextGeneration = 0;
            m_spellingState->preparedTicket =
                m_spellingState->preparedContextGeneration = 0;
            m_spellingState->preparedData.clear();
            m_spellingState->intent = 0;
            m_spellingState->preparationTicket = 0;
            m_spellingState->pendingContextGeneration = 0;
            m_spellingState->blocked = true;
            m_spellingState->error = tr(
                "Spelling helper disconnected; reopen before retrying");
            const auto thesaurusTicket = m_thesaurusState->ticket;
            const auto thesaurusIntent = m_thesaurusState->intent;
            const auto thesaurusGeneration = m_thesaurusState->contextGeneration;
            const auto thesaurusPreparationTicket =
                m_thesaurusState->preparationTicket;
            m_thesaurusState->reset();
            m_thesaurusState->blocked = true;
            m_thesaurusState->error = tr(
                "Thesaurus helper disconnected; reopen before retrying");
            const auto documentPropertiesTicket =
                m_documentPropertiesTicket;
            const auto documentPropertiesIntent =
                m_pendingDocumentPropertiesIntent;
            const auto documentPropertiesGeneration =
                documentPropertiesTicket
                    ? m_documentPropertiesContextGeneration
                    : m_pendingDocumentPropertiesContextGeneration;
            const auto documentPropertiesPreparationTicket =
                m_pendingDocumentPropertiesPreparationTicket;
            m_documentPropertiesDeadline->stop();
            m_documentPropertiesTicket =
                m_documentPropertiesContextGeneration = 0;
            m_preparedDocumentPropertiesTicket =
                m_preparedDocumentPropertiesContextGeneration = 0;
            m_preparedDocumentPropertiesData.clear();
            m_pendingDocumentPropertiesIntent = 0;
            m_pendingDocumentPropertiesPreparationTicket = 0;
            m_pendingDocumentPropertiesContextGeneration = 0;
            m_pendingDocumentPropertiesData.clear();
            m_documentPropertiesBlocked = true;
            m_documentPropertiesError = tr(
                "Document Properties helper disconnected; reopen before retrying");
            const auto paragraphIndentTicket =
                m_paragraphIndentState->ticket;
            const auto paragraphIndentIntent =
                m_paragraphIndentState->intent;
            const auto paragraphIndentGeneration =
                m_paragraphIndentState->contextGeneration;
            const auto paragraphIndentPreparationTicket =
                m_paragraphIndentState->preparationTicket;
            m_paragraphIndentState->reset();
            m_paragraphIndentState->blocked = true;
            m_paragraphIndentState->error = tr(
                "Paragraph indents helper disconnected; reopen before retrying");
            auto *layout = m_tableLayoutState;
            const auto layoutPrepare = layout->preparation.pendingTicket();
            const auto layoutIntent = layout->intent;
            const auto layoutTicket = layout->preparationTicket;
            const auto layoutGeneration = layout->generation;
            layout->reset();
            layout->blocked = true;
            layout->error = tr("Table Properties helper disconnected; reopen before retrying");
            const auto pageColumnsTicket = m_pageColumnsState->ticket;
            const auto pageColumnsIntent = m_pageColumnsState->intent;
            const auto pageColumnsGeneration =
                m_pageColumnsState->contextGeneration;
            const auto pageColumnsPreparationTicket =
                m_pageColumnsState->preparationTicket;
            m_pageColumnsState->reset();
            m_pageColumnsState->blocked = true;
            m_pageColumnsState->error = tr(
                "Page columns helper disconnected; reopen before retrying");
            const auto characterFormatTicket =
                m_characterFormatState->ticket;
            const auto characterFormatIntent =
                m_characterFormatState->intent;
            const auto characterFormatGeneration =
                m_characterFormatState->contextGeneration;
            const auto characterFormatPreparationTicket =
                m_characterFormatState->preparationTicket;
            clearCharacterSelectionState();
            m_characterFormatState->reset();
            m_characterFormatState->blocked = true;
            m_characterFormatState->error = tr(
                "Character format helper disconnected; reopen before retrying");
            cancelRendering();
            m_flight.clear();
            m_flightTicket = 0;
            m_recoveryRequired = m_dirty;
            const bool pending = savePending();
            const bool copying = copyPending();
            const auto copyTarget = QUrl::fromLocalFile(m_copyPath);
            const bool exporting = exportPending();
            const auto exportTarget = QUrl::fromLocalFile(m_exportPath);
            const auto exportKind = m_exportKind;
            m_saveRequest = m_copyRequest = m_exportRequest = 0;
            m_exportKind = PortableExportKind::None;
            m_exportViewPdf = false;
            m_copyOutputStateUnknown = copyOutputUnknown;
            if (copyOutputUnknown)
              m_error = tr("%1; Save a Copy output file state is unknown")
                            .arg(error);
            if (m_lifecycle != TimedOut) {
              m_lifecycle = error.contains("timed out")      ? TimedOut
                            : error.startsWith("LOK helper") ? Crashed
                            : m_engineInitialized            ? Ready
                                                             : Stopped;
            }
            // Observers can reopen during a receipt. Finish failure state
            // before notifying them and keep the old target immutable.
            if (pageTicket) emit pageNavigationFinished(epoch, pageTicket, page, {}, error);
            if (findTicket) {
              if (findAll) emit findAllFinished(epoch, findTicket, 0, {}, error);
              else emit findFinished(epoch, findTicket, false, {}, {}, error);
            }
            if (literalReplaceAll)
              emit literalReplaceAllFinished(epoch, false, error);
            else if (literalReplaceMatchTicket)
              emit literalReplaceFinished(epoch, literalReplaceMatchTicket,
                                           false, false, {}, {}, error);
            if (tableSelectionTicket)
              emit tableSelectionFinished(epoch, tableSelectionTicket, false, error);
            if (bookmarkNavigationTicket)
              emit bookmarkNavigationFinished(
                  epoch, bookmarkNavigationTicket, bookmarkNavigationName,
                  bookmarkNavigationGeneration, {}, 0, {}, error);
            if (bookmarkDeletionIntent)
              emit bookmarkDeletionFinished(epoch, bookmarkDeletionGeneration,
                                             bookmarkDeletionName, false,
                                             error);
            if (commentNavigationTicket)
              emit commentNavigationFinished(epoch, commentNavigationTicket,
                                              commentNavigationId, {}, error);
            if (commentDeletionIntent)
              emit commentDeletionFinished(epoch, commentDeletionGeneration,
                                            commentDeletionId, false, error);
            if (redlineNavigationTicket)
              emit redlineNavigationFinished(epoch, redlineNavigationTicket,
                                              redlineNavigationId, {}, error);
            if (redlineDecisionIntent) {
              if (redlineDecisionAction == RedlineDecisionAction::Reinstate)
                emit redlineReinstateFinished(
                    epoch, redlineDecisionGeneration, redlineDecisionId,
                    false, error);
              else
                emit redlineDecisionFinished(
                    epoch, redlineDecisionGeneration, redlineDecisionId,
                    redlineDecisionAction == RedlineDecisionAction::Accept,
                    false, error);
            }
            if (trackedChangesVisibilityTicket)
              emit trackedChangesVisibilityFinished(
                  epoch, trackedChangesVisibilityTicket,
                  trackedChangesVisibilityTarget, error);
            if (formattingMarksTicket)
              emit formattingMarksFinished(epoch, formattingMarksTicket,
                                           formattingMarksTarget, error);
            if (viewLayoutTicket)
              emit viewLayoutFinished(epoch, viewLayoutTicket,
                                      viewLayoutTarget, false, error);
            if (selectionModeTicket)
              emit selectionModeFinished(epoch, selectionModeTicket,
                                         selectionModeTarget, false, error);
            if (spellcheckTicket)
              emit spellcheckFinished(epoch, spellcheckTicket,
                                      spellcheckTarget, error);
            if (onlineAutoFormatTicket)
              emit onlineAutoFormatFinished(epoch, onlineAutoFormatTicket,
                                            onlineAutoFormatTarget, error);
            if (formatPaintbrushTicket)
              emit formatPaintbrushStateFinished(
                  epoch, formatPaintbrushTicket, formatPaintbrushTarget,
                  error);
            if (formatPaintbrushIntent)
              emit formatPaintbrushApplyFinished(epoch, false, error);
            if (noteIntent && plainTextContentControlPending)
              emit plainTextContentControlFinished(
                  epoch, noteContextGeneration, false, error);
            if (bookmarkIntent)
              emit bookmarkInsertionFinished(epoch, bookmarkName, false, error);
            if (sectionIntent)
              emit sectionInsertionFinished(epoch, sectionName, {}, false,
                                            error);
            if (sectionRenameIntent)
              emit sectionRenameFinished(epoch, {}, sectionRenameName, false,
                                         error);
            if (sectionRemovalIntent)
              emit sectionRemovalFinished(epoch, false, error);
            if (hyperlinkIntent)
              emit hyperlinkInsertionFinished(epoch, hyperlinkGeneration,
                                               hyperlinkText, hyperlinkUrl,
                                               false, error);
            if (hyperlinkOpenRequest)
              emit hyperlinkOpenFinished(epoch, hyperlinkOpenRequest,
                                         hyperlinkOpenUrl, false,
                                         m_hyperlinkState->openError);
            if (textCaseIntent)
              emit textCaseFinished(epoch, textCaseGeneration,
                                    textCaseCommand, false, error);
            if (listActionIntent)
              emit listActionFinished(epoch, listActionGeneration,
                                      listActionCommand, false, error);
            if (listStructureIntent)
              emit listStructureFinished(epoch, listStructureGeneration,
                                         listStructureCommand, false, false,
                                         error);
            if (fontSizeStepIntent)
              emit fontSizeStepFinished(
                  epoch, fontSizeStepGeneration, fontSizeStepCommand,
                  fontSizeStepTarget, false, error);
            if (paragraphStyleIntent)
              emit paragraphStyleUpdateFinished(
                  epoch, paragraphStyleGeneration, paragraphStyleName, false,
                  error);
            if (paragraphStyleCreationIntent)
              emit paragraphStyleCreationFinished(
                  epoch, paragraphStyleCreationGeneration,
                  paragraphStyleCreationName, false, error);
            if (paragraphStyleDeletionIntent)
              emit paragraphStyleDeletionFinished(
                  epoch, paragraphStyleDeletionGeneration,
                  paragraphStyleDeletionName, false, error);
            if (languageIntent)
              emit languageSelectionFinished(
                  epoch, languageGeneration, languageScope, languageName,
                  false, error);
            if (imageAnchorIntent)
              emit imageAnchorFinished(
                  epoch, imageAnchorGeneration, imageAnchorId,
                  imageAnchorCommand, false, error);
            if (imageArrangeIntent)
              emit imageArrangeFinished(
                  epoch, imageArrangeGeneration, imageArrangeId,
                  imageArrangeCommand, false, false, error);
            if (imageAlignIntent)
              emit imageAlignFinished(
                  epoch, imageAlignGeneration, imageAlignId,
                  imageAlignCommand, false, false, error);
            if (imageReplacementIntent)
              emit imageReplacementFinished(
                  epoch, imageReplacementGeneration, imageReplacementId,
                  false, error);
            if (imageResizeIntent)
              emit imageResizeFinished(
                  epoch, imageResizeGeneration, imageResizeId,
                  imageResizeBounds, false, error);
            if (splitCellIntent)
              emit splitTableCellFinished(
                  epoch, splitCellGeneration, splitCellAmount,
                  splitCellHorizontal, splitCellProportional, false, error);
            if (splitTableIntent)
              emit splitTableFinished(epoch, splitTableGeneration,
                                      splitTableMode, false, error);
            if (tableDistributeRowsIntent)
              emit tableDistributeRowsFinished(
                  epoch, tableDistributeRowsGeneration, false, false, error);
            if (tableBorderIntent)
              emit tableBorderFinished(epoch, tableBorderGeneration,
                                       tableBorderPreset, false, error);
            if (tableCellBackgroundIntent)
              emit tableCellBackgroundFinished(
                  epoch, tableCellBackgroundGeneration,
                  tableCellBackgroundColor, false, error);
            if (tableCellVerticalAlignmentIntent)
              emit tableCellVerticalAlignmentFinished(
                  epoch, tableCellVerticalAlignmentGeneration,
                  tableCellVerticalAlignment, false, error);
            if (tableToTextIntent)
              emit tableToTextFinished(epoch, tableToTextGeneration,
                                       tableToTextDelimiter, false, error);
            if (textToTableCaptureTicket)
              emit textToTablePrepared(epoch, textToTableCaptureGeneration,
                                       textToTableCaptureTicket, false, error);
            if (textToTableIntent)
              emit textToTableFinished(epoch, textToTableGeneration,
                                       textToTableSelectionTicket, false,
                                       error);
            if (sortCaptureTicket)
              emit sortSelectionPrepared(epoch, sortCaptureGeneration,
                                         sortCaptureTicket, sortCaptureMode,
                                         false, sortDisplayError);
            if (sortIntent)
              emit sortSelectionFinished(epoch, sortGeneration,
                                         sortSelectionTicket, sortMode,
                                         sortDescending, false,
                                         sortDisplayError);
            if (wordCountTicket)
              emit wordCountFinished(epoch, wordCountGeneration,
                                     wordCountTicket, {}, false,
                                     m_wordCount.error);
            if (spellingDialogTicket)
              emit spellingDialogPrepared(
                  epoch, spellingDialogGeneration, spellingDialogTicket,
                  {}, false, m_spellingState->error);
            if (spellingDialogIntent)
              emit spellingSuggestionApplied(
                  epoch, spellingDialogGeneration,
                  spellingDialogPreparationTicket, false,
                  m_spellingState->error);
            if (thesaurusTicket)
              emit thesaurusPrepared(epoch, thesaurusGeneration,
                                     thesaurusTicket, {}, false,
                                     m_thesaurusState->error);
            if (thesaurusIntent)
              emit thesaurusAlternativeApplied(
                  epoch, thesaurusGeneration, thesaurusPreparationTicket,
                  false, m_thesaurusState->error);
            if (documentPropertiesTicket)
              emit documentPropertiesPrepared(
                  epoch, documentPropertiesGeneration,
                  documentPropertiesTicket, {}, false,
                  m_documentPropertiesError);
            if (documentPropertiesIntent)
              emit documentPropertiesUpdated(
                  epoch, documentPropertiesGeneration,
                  documentPropertiesPreparationTicket, {}, false,
                  m_documentPropertiesError);
            if (paragraphIndentTicket)
              emit paragraphIndentsPrepared(
                  epoch, paragraphIndentGeneration, paragraphIndentTicket,
                  {}, false, m_paragraphIndentState->error);
            if (paragraphIndentIntent)
              emit paragraphIndentsUpdated(
                  epoch, paragraphIndentGeneration,
                  paragraphIndentPreparationTicket, {}, false,
                  m_paragraphIndentState->error);
            if (layoutPrepare)
              emit tableLayoutPrepared(epoch, layoutGeneration, layoutPrepare, {}, false, layout->error);
            if (layoutIntent)
              emit tableLayoutUpdated(epoch, layoutGeneration, layoutTicket, {}, false, layout->error);
            if (pageColumnsTicket)
              emit pageColumnsPrepared(
                  epoch, pageColumnsGeneration, pageColumnsTicket, {}, false,
                  m_pageColumnsState->error);
            if (pageColumnsIntent)
              emit pageColumnsUpdated(
                  epoch, pageColumnsGeneration, pageColumnsPreparationTicket,
                  {}, false, m_pageColumnsState->error);
            if (characterFormatTicket)
              emit characterFormatPrepared(
                  epoch, characterFormatGeneration, characterFormatTicket,
                  {}, false, m_characterFormatState->error);
            if (characterFormatIntent)
              emit characterFormatUpdated(
                  epoch, characterFormatGeneration,
                  characterFormatPreparationTicket, {}, false,
                  m_characterFormatState->error);
            if (specialCharacterIntent)
              emit specialCharacterFinished(
                  epoch, specialCharacterGeneration, specialCharacterSymbols,
                  specialCharacterFontName, false, error);
            if (tableOfContentsIntent)
              emit tableOfContentsFinished(epoch, tableOfContentsGeneration,
                                            false, error);
            if (indexEntryIntent)
              emit indexEntryFinished(epoch, indexEntryGeneration,
                                      indexEntryText, false, error);
            if (tableCaptionIntent)
              emit tableCaptionFinished(
                  epoch, tableCaptionGeneration,
                  tableCaptionTableGeneration, tableCaptionText, false,
                  error);
            if (imageCaptionIntent)
              emit imageCaptionFinished(
                  epoch, imageCaptionGeneration, imageCaptionId,
                  imageCaptionText, false, error);
            if (tableOfContentsUpdateIntent)
              emit tableOfContentsUpdateFinished(
                  epoch, tableOfContentsUpdateGeneration, false, error);
            if (fieldsUpdateIntent)
              emit fieldsUpdateFinished(epoch, false, error);
            if (tableOfContentsRemovalIntent)
              emit tableOfContentsRemovalFinished(
                  epoch, tableOfContentsRemovalGeneration, false, error);
            if (tableOfContentsEditIntent)
              emit tableOfContentsEditFinished(
                  epoch, tableOfContentsEditGeneration,
                  tableOfContentsEditTitle, false, error);
            if (formulaObjectIntent)
              emit formulaObjectFinished(epoch, formulaObjectGeneration,
                                         false, error);
            if (documentInsertionIntent)
              emit documentInsertionFinished(epoch, documentInsertionName,
                                             false, error);
            if (referenceIntent)
              emit referenceInsertionFinished(epoch, referenceGeneration,
                                               referenceTarget, false, error);
            if (currentFieldUpdateTicket)
              emit currentFieldUpdateFinished(
                  epoch, currentFieldUpdateGeneration, false, false, error);
            if (commentIntent)
              emit commentInsertionFinished(epoch, commentGeneration,
                                            commentText, commentAuthor, false,
                                            error);
            if (exporting) {
              if (exportKind == PortableExportKind::Epub)
                emit exportedEpub(false, exportTarget);
              else if (exportKind == PortableExportKind::Html)
                emit exportedHtml(false, exportTarget);
              else
                emit exportedPdf(false, exportTarget);
            }
            if (copying) emit savedCopy(false, copyTarget);
            if (pending)
              emit saved(false);
            emit changed();
          });
  connect(
      m_engine, &LibreOfficeEngine::callback, this,
      [this](quint64 epoch, int type, const QByteArray &p) {
        // Once a helper is quarantined its same-epoch callbacks are late by
        // definition. They must not confirm/clear dirty state, change the
        // lifecycle, or otherwise rewrite the recovery boundary. Reopen
        // establishes a fresh epoch before callbacks are accepted again.
        if (epoch == m_epoch && !(m_recoveryRequired && !m_ready))
          handleCallback(type, p);
      },
      Qt::QueuedConnection);
  connect(m_engine, &LibreOfficeEngine::tiles, this,
          [this](quint64 epoch, quint64 ticket, quint64 revision,
                 const TileBatch &batch, double) {
            if (ticket != m_flightTicket)
              return;
            const auto flight = m_flight;
            m_flight.clear();
            m_flightTicket = 0;
            if (epoch == m_epoch && revision == m_revision && m_ready &&
                ticket == m_latest->load()) {
              for (const auto &tile : batch) {
                const auto expected = std::find_if(
                    flight.begin(), flight.end(), [&](const TileRequest &r) {
                      return r.key == tile.key && r.pixels == tile.image.size();
                    });
                if (expected == flight.end() ||
                    m_visibleImages.contains(tile.key)) {
                  m_error = "Malformed tile response; rendering stopped";
                  m_ready = false;
                  cancelRendering();
                  emit changed();
                  return;
                }
                m_visibleImages.insert(tile.key, tile.image);
                ++m_paintedTiles;
              }
              if (!batch.isEmpty() && m_firstTileMs < 0)
                m_firstTileMs = m_openClock.nsecsElapsed() / 1e6;
              emit tilesChanged();
            }
            pumpTiles();
          });
  connect(m_engine, &LibreOfficeEngine::physicalPageCountChanged, this,
          [this](quint64 epoch, int count, int current, QRectF extent) {
    if (epoch != m_epoch || !m_ready) return;
    const int pages = count >= 1 && count <= 65535 ? count : 0;
    const int page = current >= 1 && current <= pages ? current : 0;
    const bool validExtent = page > 0 && std::isfinite(extent.x()) &&
        std::isfinite(extent.y()) && std::isfinite(extent.width()) &&
        std::isfinite(extent.height()) && extent.x() >= 0 && extent.y() >= 0 &&
        extent.width() > 0 && extent.height() > 0 &&
        extent.right() <= m_size.width() && extent.bottom() <= m_size.height();
    if (!validExtent) extent = {};
    if (pages != m_physicalPageCount || page != m_currentPhysicalPage ||
        extent != m_currentPhysicalPageExtent) {
      m_physicalPageCount = pages;
      m_currentPhysicalPage = page;
      m_currentPhysicalPageExtent = extent;
      emit changed();
    }
  });
  connect(m_engine, &LibreOfficeEngine::visiblePageGeometry, this,
          [this](quint64 epoch, quint64 generation, int viewId, int count,
                 const QString &pageStatus, QRectF visible,
                 const QVariantList &pages,
                 const QString &error) {
    if (epoch != m_epoch || !m_ready || !generation ||
        generation != m_viewportGeneration)
      return;
    bool valid = error.isEmpty() && viewId >= 0 && count >= 1 &&
        count <= 65535 && visible == QRectF(m_requestedVisibleArea) &&
        !pageStatus.isEmpty() && pageStatus.size() <= 4096 &&
        pages.size() <= 256;
    int previous = 0;
    int primary = 0;
    QRectF primaryExtent;
    const QRectF documentBounds(0, 0, m_size.width(), m_size.height());
    for (const auto &value : pages) {
      if (!valid || value.metaType() != QMetaType::fromType<QVariantMap>()) {
        valid = false;
        break;
      }
      const auto page = value.toMap();
      const auto numberValue = page.value(QStringLiteral("number"));
      const auto boundsValue = page.value(QStringLiteral("bounds"));
      const auto printBoundsValue =
          page.value(QStringLiteral("printBounds"));
      const auto intersectionValue =
          page.value(QStringLiteral("intersection"));
      const int number = numberValue.toInt();
      const QRectF bounds = boundsValue.toRectF();
      const QRectF printBounds = printBoundsValue.toRectF();
      const QRectF intersection = intersectionValue.toRectF();
      const auto bounded = [](const QRectF &rect) {
        return std::isfinite(rect.x()) && std::isfinite(rect.y()) &&
            std::isfinite(rect.width()) && std::isfinite(rect.height()) &&
            rect.x() >= 0 && rect.y() >= 0 && rect.width() > 0 &&
            rect.height() > 0;
      };
      if (page.size() != 4 ||
          numberValue.metaType() != QMetaType::fromType<int>() ||
          boundsValue.metaType() != QMetaType::fromType<QRectF>() ||
          printBoundsValue.metaType() != QMetaType::fromType<QRectF>() ||
          intersectionValue.metaType() != QMetaType::fromType<QRectF>() ||
          number <= previous || number > count || !bounded(bounds) ||
          !bounded(printBounds) || !bounded(intersection) ||
          !documentBounds.contains(bounds) || !bounds.contains(printBounds) ||
          !bounds.contains(intersection) || !visible.contains(intersection) ||
          bounds.intersected(visible) != intersection) {
        valid = false;
        break;
      }
      if (!primary) {
        primary = number;
        primaryExtent = bounds;
      }
      previous = number;
    }
    if (!error.isEmpty() && error.size() > 4096)
      valid = false;
    const bool oldKnown = m_visiblePageGeometryKnown;
    const int oldCount = m_visiblePhysicalPageCount;
    const int oldPage = m_visiblePhysicalPage;
    const auto oldExtent = m_visiblePhysicalPageExtent;
    const auto oldPages = m_visiblePhysicalPages;
    const auto oldStatus = m_visiblePageStatus;
    const auto oldError = m_visiblePageGeometryError;
    if (valid) {
      m_visiblePageGeometryKnown = true;
      m_visiblePageGeometryGeneration = generation;
      m_visiblePhysicalPageCount = count;
      m_visiblePhysicalPage = primary;
      m_visiblePhysicalPageExtent = primaryExtent;
      m_visiblePhysicalPages = pages;
      m_visiblePageStatus = pageStatus;
      m_visiblePageGeometryError.clear();
    } else {
      m_visiblePageGeometryKnown = false;
      m_visiblePageGeometryGeneration = 0;
      m_visiblePhysicalPageCount = m_visiblePhysicalPage = 0;
      m_visiblePhysicalPageExtent = {};
      m_visiblePhysicalPages.clear();
      m_visiblePageStatus.clear();
      m_visiblePageGeometryError = error.isEmpty()
          ? QStringLiteral("Malformed visible-page geometry result")
          : error.left(4096);
    }
    if (oldKnown != m_visiblePageGeometryKnown ||
        oldCount != m_visiblePhysicalPageCount ||
        oldPage != m_visiblePhysicalPage ||
        oldExtent != m_visiblePhysicalPageExtent ||
        oldPages != m_visiblePhysicalPages ||
        oldStatus != m_visiblePageStatus ||
        oldError != m_visiblePageGeometryError)
      emit changed();
  });
  connect(m_engine, &LibreOfficeEngine::pageNavigationResult, this,
      [this](quint64 epoch, quint64 ticket, int page, int count, QRectF caret, QRectF extent, const QString &error) {
    if (epoch != m_epoch || !ticket || ticket != m_pageTicket || m_pageBlocked || !m_ready) return;
    const bool valid = page == m_requestedPage && count >= page && count <= 65535 &&
        caretInsidePage(caret, extent) && extent.x() >= 0 && extent.y() >= 0 &&
        std::isfinite(extent.width()) && std::isfinite(extent.height()) &&
        extent.right() <= m_size.width() && extent.bottom() <= m_size.height();
    const QString problem = error.size() > 4096 || (error.isEmpty() && !valid)
        ? QString("Malformed page navigation result") : error;
    m_pageDeadline->stop(); m_pageTicket = 0; m_pageError = problem;
    m_pageBlocked = problem.startsWith("Malformed") || problem.contains("timed out");
    if (problem.isEmpty()) {
      m_physicalPageCount = count;
      m_currentPhysicalPage = page;
      m_currentPhysicalPageExtent = extent;
    }
    emit changed();
    if (epoch == m_epoch) emit pageNavigationFinished(epoch, ticket, page, problem.isEmpty() ? caret : QRectF(), problem);
  });
  connect(m_engine, &LibreOfficeEngine::literalSearchResult, this,
          [this](quint64 epoch, quint64 ticket, bool found, const QString &selected, const QRectF &rectangle, const QString &error) {
            if (epoch != m_epoch || !ticket || ticket != m_findTicket ||
                m_pendingFindAll || m_findBlocked) return;
            m_findDeadline->stop();
            const bool geometryValid = std::isfinite(rectangle.x()) && std::isfinite(rectangle.y()) &&
                std::isfinite(rectangle.width()) && std::isfinite(rectangle.height()) &&
                rectangle.x() >= 0 && rectangle.y() >= 0 && rectangle.width() > 0 && rectangle.height() > 0 &&
                rectangle.right() <= m_size.width() && rectangle.bottom() <= m_size.height();
            const bool regularExpression = m_pendingFindRegularExpression;
            // The worker binds the native regex selection and geometry to
            // the requested pattern. A literal comparison is only valid
            // for literal Find.
            const bool selectionMatchesQuery = regularExpression ||
                literalSelectionMatches(selected, m_pendingFindText,
                                        m_pendingFindCase, m_pendingFindMatchDiacritics);
            const bool resultValid = found ? geometryValid && !selected.isEmpty() &&
                                                  selected.size() <= 8192 &&
                                                  selectionMatchesQuery
                                           : rectangle.isEmpty() && selected.isEmpty();
            const QString problem = error.size() > 4096 || !resultValid ? QString("Malformed Find result") : error;
            const auto query = m_pendingFindText;
            const bool backward = m_pendingFindBackward;
            const bool matchCase = m_pendingFindCase;
            const bool wholeWords = m_pendingFindWholeWords;
            const bool matchDiacritics = m_pendingFindMatchDiacritics;
            m_findTicket = 0; m_pendingFindText.clear();
            m_pendingFindAll = false;
            m_pendingFindRegularExpression = false;
            m_findError = problem; m_findBlocked = !problem.isEmpty();
            m_findMatchTicket = problem.isEmpty() && found &&
                !selected.contains('\n') && !selected.contains('\r')
                ? ticket : 0;
            m_findMatchText = m_findMatchTicket ? query : QString();
            m_findMatchSelected = m_findMatchTicket ? selected : QString();
            m_findMatchBackward = backward;
            m_findMatchCase = matchCase;
            m_findMatchWholeWords = wholeWords;
            m_findMatchDiacritics = matchDiacritics;
            m_findMatchRegularExpression = m_findMatchTicket && regularExpression;
            m_findMatchContextGeneration =
                m_findMatchTicket && currentTextSelection() == selected
                    ? m_textContextGeneration
                    : 0;
            m_findMatchAwaitingContext =
                m_findMatchTicket && !m_findMatchContextGeneration;
            emit changed();
            // A changed observer may close/reopen; keep the result's identity.
            if (epoch == m_epoch) emit findFinished(epoch, ticket, problem.isEmpty() && found,
                 problem.isEmpty() ? selected : QString(), problem.isEmpty() ? rectangle : QRectF(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::literalFindAllResult, this,
          [this](quint64 epoch, quint64 ticket, int count,
                 const QRectF &bounds, const QString &error,
                 bool rejectedBeforeSearch) {
            if (epoch != m_epoch || !ticket || ticket != m_findTicket ||
                !m_pendingFindAll || m_findBlocked)
              return;
            m_findDeadline->stop();
            const bool geometryValid =
                std::isfinite(bounds.x()) && std::isfinite(bounds.y()) &&
                std::isfinite(bounds.width()) &&
                std::isfinite(bounds.height()) && bounds.x() >= 0 &&
                bounds.y() >= 0 && bounds.width() > 0 &&
                bounds.height() > 0 && bounds.right() <= m_size.width() &&
                bounds.bottom() <= m_size.height();
            const bool successShape = count == 0
                ? bounds.isEmpty()
                : count > 0 && count <= 256 && geometryValid;
            const bool failureShape = !error.isEmpty() && count == 0 &&
                                      bounds.isEmpty();
            const bool resultValid = error.isEmpty()
                ? successShape && !rejectedBeforeSearch
                : failureShape;
            const bool safeRejection =
                rejectedBeforeSearch && resultValid && error.size() <= 4096;
            const QString problem = error.size() > 4096 || !resultValid
                ? QString("Malformed Find All result")
                : safeRejection ? tr("The selected range changed or cannot be verified")
                                : error;
            m_findTicket = 0;
            m_pendingFindText.clear();
            m_pendingFindAll = false;
            m_pendingFindRegularExpression = false;
            m_findError = problem;
            // Without an actual LOK dispatch, no uncorrelated native callbacks
            // can arrive later. Only a well-formed pre-dispatch rejection can
            // safely allow another search in this view.
            m_findBlocked = !problem.isEmpty() && !safeRejection;
            m_findMatchTicket = m_findMatchContextGeneration = 0;
            m_findMatchText.clear();
            m_findMatchSelected.clear();
            m_findMatchRegularExpression = false;
            m_findMatchAwaitingContext = false;
            emit changed();
            if (epoch == m_epoch)
              emit findAllFinished(epoch, ticket,
                                   problem.isEmpty() ? count : 0,
                                   problem.isEmpty() ? bounds : QRectF(),
                                   problem);
          });
  connect(m_engine, &LibreOfficeEngine::literalReplaceResult, this,
          [this](quint64 epoch, quint64 intent, quint64 matchTicket,
                 bool replaced, bool foundNext, const QString &selected,
                 const QRectF &rectangle, const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_literalReplaceIntent ||
                (m_literalReplaceAll
                     ? matchTicket != 0
                     : (!matchTicket ||
                        matchTicket != m_literalReplaceSourceMatchTicket)))
              return;
            const bool replaceAll = m_literalReplaceAll;
            const bool geometryValid =
                std::isfinite(rectangle.x()) &&
                std::isfinite(rectangle.y()) &&
                std::isfinite(rectangle.width()) &&
                std::isfinite(rectangle.height()) && rectangle.x() >= 0 &&
                rectangle.y() >= 0 && rectangle.width() > 0 &&
                rectangle.height() > 0 && rectangle.right() <= m_size.width() &&
                rectangle.bottom() <= m_size.height();
            const bool selectionMatchesQuery = m_literalReplaceRegularExpression ||
                literalSelectionMatches(
                    selected, m_literalReplaceSearch, m_literalReplaceMatchCase,
                    m_literalReplaceMatchDiacritics);
            const bool continuationValid = foundNext
                ? geometryValid && !selected.isEmpty() &&
                      selected.size() <= 8192 && selectionMatchesQuery
                : rectangle.isEmpty() && selected.isEmpty();
            const bool resultValid = replaceAll
                ? ((replaced && error.isEmpty()) || !replaced)
                : ((replaced && error.isEmpty()) ||
                   (!replaced && !error.isEmpty()));
            const bool resultShape = replaceAll
                ? !foundNext && selected.isEmpty() && rectangle.isEmpty()
                : continuationValid;
            const bool shapeValid = error.size() <= 4096 && resultShape &&
                resultValid;
            const QString problem = shapeValid
                ? error
                : QStringLiteral("Malformed literal replacement result");
            const auto query = m_literalReplaceSearch;
            const bool backward = m_literalReplaceBackward;
            const bool matchCase = m_literalReplaceMatchCase;
            const bool wholeWords = m_literalReplaceWholeWords;
            const bool matchDiacritics = m_literalReplaceMatchDiacritics;
            const bool regularExpression = m_literalReplaceRegularExpression;
            m_literalReplaceDeadline->stop();
            m_literalReplaceIntent = m_literalReplaceSourceMatchTicket = 0;
            m_literalReplaceSearch.clear(); m_literalReplacement.clear();
            m_literalReplaceBackward = m_literalReplaceMatchCase =
                m_literalReplaceWholeWords = m_literalReplaceMatchDiacritics =
                m_literalReplaceRegularExpression = false;
            m_literalReplaceAll = false;
            m_literalReplaceError = problem;
            m_literalReplaceBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              if (replaced) m_validatedHistoryBoundary = true;
            }
            m_findMatchTicket = !replaceAll && replaced &&
                problem.isEmpty() && foundNext &&
                !selected.contains('\n') && !selected.contains('\r')
                ? ++m_nextFindTicket : 0;
            m_findMatchText = m_findMatchTicket ? query : QString();
            m_findMatchSelected = m_findMatchTicket ? selected : QString();
            m_findMatchBackward = backward;
            m_findMatchCase = matchCase;
            m_findMatchWholeWords = wholeWords;
            m_findMatchDiacritics = matchDiacritics;
            m_findMatchRegularExpression = m_findMatchTicket && regularExpression;
            m_findMatchContextGeneration =
                m_findMatchTicket && currentTextSelection() == selected
                    ? m_textContextGeneration
                    : 0;
            m_findMatchAwaitingContext =
                m_findMatchTicket && !m_findMatchContextGeneration;
            m_error = problem;
            emit changed();
            if (epoch == m_epoch) {
              if (replaceAll)
                emit literalReplaceAllFinished(
                    epoch, replaced && problem.isEmpty(), problem);
              else
                emit literalReplaceFinished(
                    epoch, matchTicket, replaced && problem.isEmpty(),
                    replaced && problem.isEmpty() && foundNext,
                    replaced && problem.isEmpty() && foundNext ? selected
                                                               : QString(),
                    replaced && problem.isEmpty() && foundNext ? rectangle
                                                               : QRectF(),
                    problem);
            }
          });
  connect(m_engine, &LibreOfficeEngine::tableSelectionResult, this,
          [this](quint64 epoch, quint64 ticket, bool selected,
                 const QString &error) {
            if (epoch != m_epoch || !ticket || ticket != m_tableSelectionTicket)
              return;
            const bool valid = error.size() <= 4096 &&
                ((selected && error.isEmpty()) || (!selected && !error.isEmpty()));
            const QString problem = valid ? error : QString("Malformed table selection result");
            m_tableSelectionDeadline->stop(); m_tableSelectionTicket = 0;
            m_tableSelectionCommand.clear();
            m_tableSelectionError = problem;
            m_tableSelectionBlocked = problem.startsWith("Malformed") ||
                                      problem.contains("timed out");
            emit changed();
            if (epoch == m_epoch)
              emit tableSelectionFinished(epoch, ticket,
                                          problem.isEmpty() && selected, problem);
          });
  connect(m_engine, &LibreOfficeEngine::bookmarkInsertionResult, this,
          [this](quint64 epoch, quint64 intent, const QString &name,
                 bool inserted, const QString &error) {
            if (epoch != m_epoch ||
                !m_bookmarkState->matchesInsertion(intent, name))
              return;
            m_bookmarkState->finishInsertion(
                error, !inserted && (error.contains("catalogue") ||
                                     error.contains("did not expose")));
            m_error = error;
            emit changed();
            emit bookmarkInsertionFinished(epoch, name, inserted, error);
          });
  connect(m_engine, &LibreOfficeEngine::bookmarkCatalogue, this,
          [this](quint64 epoch, quint64 generation,
                 const QStringList &bookmarks, const QString &error) {
            if (epoch != m_epoch || m_bookmarkState->quarantinedDeletionIntent ||
                !generation ||
                generation <= m_bookmarkState->catalogueGeneration)
              return;
            bool identitiesValid = bookmarks.size() <= 16384;
            QSet<QString> identities;
            if (identitiesValid && error.isEmpty()) {
              for (const auto &name : bookmarks) {
                const bool hasControl = std::any_of(
                    name.cbegin(), name.cend(), [](QChar character) {
                      const auto code = character.unicode();
                      return code < 0x20 || code == 0x7f;
                    });
                if (name.isEmpty() || name.toUtf8().size() > 4096 ||
                    hasControl || identities.contains(name)) {
                  identitiesValid = false;
                  break;
                }
                identities.insert(name);
              }
            }
            const bool valid = error.size() <= 4096 &&
                (error.isEmpty() ? identitiesValid : bookmarks.isEmpty());
            m_bookmarkState->catalogue = valid && error.isEmpty() ? bookmarks : QStringList();
            m_bookmarkState->catalogueGeneration = generation;
            m_bookmarkState->catalogueError = valid
                ? localizedBookmarkNavigationError(error)
                : tr("Malformed bookmark catalogue");
            if (!m_bookmarkState->catalogueError.isEmpty()) {
              m_bookmarkState->navigationBlocked = true;
              if (!bookmarkDeletionPending())
                m_bookmarkState->deletionBlocked = true;
            } else if (!m_bookmarkState->navigationTicket) {
              m_bookmarkState->navigationBlocked = false;
              if (!bookmarkDeletionPending())
                m_bookmarkState->deletionBlocked = false;
            }
            // A new catalogue generation can reflect a moved, inserted or
            // removed mark. Do not carry a prior exact-location claim across
            // that identity boundary, even when the same name still exists.
            m_bookmarkState->selectedName.clear();
            m_bookmarkState->navigationConfirmation.clear();
            m_bookmarkState->navigationPage = 0;
            // Keep an owned navigation ticket fenced across a newer catalogue.
            // The refresh may have been queued before Go To and can therefore
            // precede a safe pre-dispatch rejection. The owned result decides:
            // a safe rejection releases the fence, while an old-generation
            // success or any ambiguous error quarantines the helper. If no
            // result follows, the existing deadline provides the same fence.
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::undoRedoHistory, this,
          [this](quint64 epoch, quint64 generation,
                 const QStringList &undo, const QStringList &redo,
                 const QString &error, quint64 afterInput) {
            if (epoch != m_epoch || !m_ready || !generation ||
                afterInput != m_historyInput || generation <= m_undoRedoHistoryGeneration)
              return;
            bool labelsValid = undo.size() <= MaximumUndoRedoHistoryEntries &&
                redo.size() <= MaximumUndoRedoHistoryEntries;
            if (labelsValid && error.isEmpty()) {
              for (const auto &label : undo + redo) {
                const bool hasControl = std::any_of(
                    label.cbegin(), label.cend(), [](QChar character) {
                      const auto code = character.unicode();
                      return code < 0x20 || code == 0x7f;
                    });
                if (label.isEmpty() || label.toUtf8().size() > 4096 ||
                    hasControl) {
                  labelsValid = false;
                  break;
                }
              }
            }
            const bool valid = error.size() <= 4096 &&
                (error.isEmpty() ? labelsValid
                                 : undo.isEmpty() && redo.isEmpty());
            m_undoHistory = valid && error.isEmpty() ? undo : QStringList();
            m_redoHistory = valid && error.isEmpty() ? redo : QStringList();
            m_historyInputPending = false;
            m_undoRedoHistoryGeneration = generation;
            m_undoRedoHistoryError = valid
                ? error : tr("Malformed Undo/Redo history");
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::bookmarkDeletionResult, this,
          [this](quint64 epoch, quint64 intent, const QString &name,
                 quint64 generation, bool deleted, bool mutationStarted,
                 const QString &error) {
            const QString malformedError = QStringLiteral(
                "LibreOffice did not confirm bookmark deletion; unsaved state remains protected");
            const bool explicitlyMalformed = mutationStarted && !deleted &&
                error == malformedError;
            if (epoch != m_epoch || !intent ||
                !m_bookmarkState->matchesDeletion(
                    intent, generation, name, explicitlyMalformed))
              return;
            const auto requestedGeneration =
                m_bookmarkState->deletionGeneration;
            const auto requestedName = m_bookmarkState->deletionName;
            const bool canonicalSafeFailure =
                error == QStringLiteral(
                             "The document changed before bookmark deletion") ||
                error == QStringLiteral(
                             "Bookmark deletion requires the current writable bookmark list and native document context") ||
                error == QStringLiteral(
                             "The bookmark list changed; choose the bookmark again") ||
                error == QStringLiteral(
                             "The selected bookmark is no longer available") ||
                error == QStringLiteral(
                             "Bookmark deletion requires observable native edit history") ||
                error == QStringLiteral(
                             "LibreOffice did not delete this bookmark") ||
                error == QStringLiteral(
                             "LibreOffice returned an unavailable bookmark catalogue") ||
                error == QStringLiteral(
                             "LibreOffice returned a malformed bookmark catalogue") ||
                error == QStringLiteral(
                             "LibreOffice bookmark catalogue exceeds the entry budget") ||
                error == QStringLiteral(
                             "LibreOffice returned a malformed bookmark identity");
            const QString ambiguousPrefix = QStringLiteral(
                "LibreOffice did not confirm bookmark deletion; unsaved state remains protected");
            const bool canonicalAmbiguousFailure =
                error == ambiguousPrefix ||
                (error.startsWith(ambiguousPrefix + QStringLiteral(" (")) &&
                 error.endsWith(u')'));
            const bool successStateValid =
                m_bookmarkState->catalogueError.isEmpty() &&
                m_bookmarkState->catalogueGeneration > requestedGeneration &&
                !m_bookmarkState->catalogue.contains(requestedName);
            const bool unchangedStateValid =
                m_bookmarkState->catalogueError.isEmpty() &&
                m_bookmarkState->catalogueGeneration == requestedGeneration &&
                m_bookmarkState->catalogue.contains(requestedName);
            const bool accepted = deleted && mutationStarted &&
                error.isEmpty() && successStateValid;
            const bool safeUnchanged = !deleted && !mutationStarted &&
                canonicalSafeFailure && unchangedStateValid;
            const bool valid = error.size() <= 4096 &&
                (accepted || safeUnchanged ||
                 (!deleted && mutationStarted &&
                  canonicalAmbiguousFailure));
            const QString problem = valid
                ? localizedBookmarkDeletionError(error)
                : tr("Malformed bookmark deletion result");
            const bool wasDirty = m_bookmarkState->deletionWasDirty;
            const bool wasConfirmedDirty =
                m_bookmarkState->deletionWasConfirmedDirty;
            const bool wasValidatedHistory =
                m_bookmarkState->deletionValidatedHistoryBoundary;
            const QString previousDirtyReason =
                m_bookmarkState->deletionDirtyReason;
            m_bookmarkState->resetDeletion();
            m_bookmarkState->deletionError = m_error = problem;
            if (accepted) {
              m_unconfirmedEdits.remove(intent);
              m_bookmarkState->deletionBlocked = false;
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason =
                  "Native bookmark deletion history confirms unsaved deletion";
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = Editing;
            } else if (safeUnchanged) {
              // The worker proved catalogue, history and native context stayed
              // unchanged. Restore the exact pre-reservation dirty/history
              // boundary even when editUnchanged arrived before this result.
              m_unconfirmedEdits.remove(intent);
              m_bookmarkState->deletionBlocked = false;
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousDirtyReason;
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              // Any post-dispatch or malformed receipt may describe a native
              // mutation whose terminal state is still in the helper. Keep the
              // edit intent protected and quarantine all document use.
              m_bookmarkState->quarantinedDeletionIntent = intent;
              m_unconfirmedEdits.insert(intent);
              m_bookmarkState->deletionBlocked = true;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            emit changed();
            emit bookmarkDeletionFinished(epoch, requestedGeneration,
                                           requestedName, accepted, problem);
          });
  connect(m_engine, &LibreOfficeEngine::bookmarkNavigationResult, this,
          [this](quint64 epoch, quint64 ticket, const QString &name,
                 quint64 generation, const QString &confirmation,
                 int physicalPage, const QRectF &caret,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                !m_bookmarkState->matchesNavigation(ticket, generation, name))
              return;
            const bool geometryValid = std::isfinite(caret.x()) &&
                std::isfinite(caret.y()) && std::isfinite(caret.width()) &&
                std::isfinite(caret.height()) && caret.x() >= 0 &&
                caret.y() >= 0 && caret.width() >= 0 &&
                caret.height() > 0 && caret.right() <= m_size.width() + 1 &&
                caret.bottom() <= m_size.height() + 1;
            const bool confirmationValid =
                confirmation == QStringLiteral("exact") ||
                confirmation == QStringLiteral("observed-movement") ||
                confirmation == QStringLiteral("idempotent-unconfirmed");
            const bool successPayloadValid = generation ==
                    m_bookmarkState->catalogueGeneration &&
                generation == m_bookmarkState->navigationGeneration &&
                m_bookmarkState->catalogue.contains(name) && confirmationValid &&
                physicalPage >= 1 && physicalPage <= m_physicalPageCount &&
                geometryValid;
            const bool valid = error.size() <= 4096 &&
                (error.isEmpty()
                     ? successPayloadValid
                     : confirmation.isEmpty() && physicalPage == 0 &&
                         caret.isEmpty());
            const auto problem = valid
                ? localizedBookmarkNavigationError(error)
                : tr("Malformed bookmark navigation result");
            const bool safePreDispatchFailure = valid &&
                (error == QStringLiteral(
                              "The document changed before bookmark navigation") ||
                 error == QStringLiteral(
                              "Bookmark navigation requires the current bookmark list and native document context") ||
                 error == QStringLiteral(
                              "The bookmark list changed; choose the bookmark again") ||
                 error == QStringLiteral(
                              "The selected bookmark is no longer available"));
            const bool ambiguousPostDispatchFailure =
                !valid || (!error.isEmpty() && !safePreDispatchFailure);
            m_bookmarkState->resetNavigation();
            m_bookmarkState->navigationError = problem;
            if (ambiguousPostDispatchFailure) {
              // Any owned failure outside the exact pre-dispatch set can
              // arrive after .uno:GotoMark moved the native cursor. Keep the
              // old helper quarantined until bounded teardown/reopen.
              quarantineBookmarkNavigation(problem);
            } else {
              m_bookmarkState->navigationBlocked = false;
            }
            m_bookmarkState->navigationConfirmation =
                problem.isEmpty() ? confirmation : QString();
            m_bookmarkState->navigationPage =
                problem.isEmpty() ? physicalPage : 0;
            m_bookmarkState->selectedName =
                problem.isEmpty() && confirmation == QStringLiteral("exact")
                ? name
                : QString();
            if (problem.isEmpty())
              m_currentPhysicalPage = physicalPage;
            emit changed();
            if (epoch == m_epoch)
              emit bookmarkNavigationFinished(
                  epoch, ticket, name, generation,
                  problem.isEmpty() ? confirmation : QString(),
                  problem.isEmpty() ? physicalPage : 0,
                  problem.isEmpty() ? caret : QRectF(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::sectionInsertionResult, this,
          [this](quint64 epoch, quint64 intent,
                 const QString &requestedName, const QString &actualName,
                 bool inserted, const QString &error) {
            if (epoch != m_epoch ||
                !m_sectionState->matchesInsertion(intent, requestedName))
              return;
            const bool valid = error.size() <= 4096 &&
                ((inserted && error.isEmpty() &&
                  sectionNameError(actualName).isEmpty()) ||
                 (!inserted && !error.isEmpty() && actualName.isEmpty()));
            const QString problem = valid
                ? localizedSectionError(error)
                : tr("Malformed section insertion result");
            m_sectionState->finishInsertion(
                problem,
                !inserted &&
                    (problem.startsWith("Malformed") ||
                     problem.contains("timed out") ||
                     problem.contains("did not confirm")));
            m_error = problem;
            if (inserted && valid) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            }
            emit changed();
            emit sectionInsertionFinished(epoch, requestedName, actualName,
                                          inserted && valid, problem);
          });
  connect(m_engine, &LibreOfficeEngine::sectionRenameResult, this,
          [this](quint64 epoch, quint64 intent,
                 const QString &previousName, const QString &requestedName,
                 bool renamed, const QString &error) {
            if (epoch != m_epoch || !m_sectionState->matchesRename(intent) ||
                requestedName != m_sectionState->renameName)
              return;
            const bool valid = error.size() <= 4096 &&
                ((renamed && error.isEmpty() &&
                  sectionNameError(previousName).isEmpty() &&
                  previousName != requestedName) ||
                 (!renamed && !error.isEmpty()));
            const QString problem = valid
                ? localizedSectionRenameError(error)
                : tr("Malformed section rename result");
            const bool accepted = renamed && valid;
            const bool protocolRequiresReopen =
                !valid ||
                error == QStringLiteral(
                    "LibreOffice returned an unsupported section-management dialog contract") ||
                error == QStringLiteral(
                    "LibreOffice did not confirm section rename; unsaved state remains protected") ||
                error == QStringLiteral(
                    "Section document context disappeared; unsaved state remains protected") ||
                error == QStringLiteral(
                    "Section rename timed out; unsaved state remains protected");
            m_sectionState->resetRename();
            m_sectionState->renameError = m_error = problem;
            // Protocol state is derived from the canonical worker payload,
            // never from translated display text.  An unresolved edit intent
            // also keeps retry blocked even for an unfamiliar future error.
            m_sectionState->renameBlocked = !accepted &&
                (protocolRequiresReopen || m_unconfirmedEdits.contains(intent));
            if (m_sectionState->renameBlocked) {
              // The native dialog may already have accepted a mutation even
              // when its close/history receipt is missing or malformed. Stop
              // all document use until a bounded helper restart establishes a
              // new epoch; a rename-only block would still permit Save or a
              // later edit to race a delayed native completion.
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            } else if (accepted) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            }
            emit changed();
            emit sectionRenameFinished(epoch, previousName, requestedName,
                                       accepted, problem);
          });
  connect(m_engine, &LibreOfficeEngine::sectionRemovalResult, this,
          [this](quint64 epoch, quint64 intent,
                 const QString &previousName, bool removed,
                 bool mutationStarted, const QString &error) {
            if (epoch != m_epoch || !m_sectionState->matchesRemoval(intent))
              return;
            const bool canonicalFailure =
                error == QStringLiteral(
                    "The document changed before the section was removed") ||
                error == QStringLiteral(
                    "Section removal is unavailable in the current native context") ||
                error == QStringLiteral(
                    "LibreOffice returned an unsupported section-removal dialog contract") ||
                error == QStringLiteral(
                    "This bounded workflow can remove only a document with one ordinary section") ||
                error == QStringLiteral(
                    "LibreOffice rejected section removal") ||
                error == QStringLiteral(
                    "Section removal timed out; unsaved state remains protected") ||
                error == QStringLiteral(
                    "LibreOffice did not confirm section removal; unsaved state remains protected") ||
                error == QStringLiteral(
                    "Section document context disappeared during removal; unsaved state remains protected");
            const bool previousNameValid = previousName.isEmpty() ||
                sectionNameError(previousName).isEmpty();
            const bool valid = error.size() <= 4096 && previousNameValid &&
                ((removed && mutationStarted && error.isEmpty() &&
                  !previousName.isEmpty()) ||
                 (!removed && canonicalFailure));
            const bool accepted = removed && valid;
            const bool protocolRequiresReopen = mutationStarted ||
                error == QStringLiteral(
                    "Section removal timed out; unsaved state remains protected") ||
                error == QStringLiteral(
                    "LibreOffice did not confirm section removal; unsaved state remains protected") ||
                error == QStringLiteral(
                    "Section document context disappeared during removal; unsaved state remains protected");
            const bool safeUnchanged = !removed && valid &&
                !protocolRequiresReopen;
            const QString problem = valid
                ? localizedSectionRemovalError(error)
                : tr("Malformed section removal result");
            m_sectionState->resetRemoval();
            m_sectionState->removalError = m_error = problem;
            if (accepted) {
              m_unconfirmedEdits.remove(intent);
              m_sectionState->removalBlocked = false;
              // The bounded v1 removes the only ordinary section.  Native
              // state callbacks may repeat this transition and will restore
              // it after Undo.
              m_sectionState->renameEnabled = false;
              m_validatedHistoryBoundary = true;
              // The result is emitted only after native history grows by one.
              // Treat that bounded receipt as authoritative dirty evidence so
              // a delayed ModifiedStatus callback cannot expose a false-clean
              // Save/close window.
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason =
                  "Native section removal history confirms unsaved removal";
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = Editing;
            } else if (safeUnchanged) {
              m_unconfirmedEdits.remove(intent);
              m_sectionState->removalBlocked = false;
              m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              // A staged removal, or a malformed receipt whose phase cannot
              // be trusted, may still complete in the helper.  Keep the edit
              // intent protected and quarantine all document use until a new
              // epoch is established through bounded recovery.
              m_sectionState->removalBlocked = true;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            emit changed();
            emit sectionRemovalFinished(epoch, accepted, problem);
          });
  connect(m_engine, &LibreOfficeEngine::hyperlinkInsertionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &text, const QString &url, bool inserted,
                 const QString &error) {
            if (epoch != m_epoch ||
                !m_hyperlinkState->matchesInsertion(intent, generation, text,
                                                    url))
              return;
            m_hyperlinkState->finishInsertion(
                error, !inserted &&
                           (error.contains("malformed") ||
                            error.contains("timed out")));
            m_error = error;
            emit changed();
            emit hyperlinkInsertionFinished(epoch, generation, text, url,
                                             inserted, error);
          });
  connect(m_engine, &LibreOfficeEngine::textCaseResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &uno, bool applied, const QString &error) {
            if (epoch != m_epoch || intent != m_pendingTextCaseIntent ||
                generation != m_pendingTextCaseContextGeneration ||
                uno != m_pendingTextCaseCommand)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && error.isEmpty()) || (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error : QStringLiteral("Malformed text-case result");
            m_textCaseDeadline->stop();
            m_pendingTextCaseIntent = m_pendingTextCaseContextGeneration = 0;
            m_pendingTextCaseCommand.clear();
            m_textCaseError = m_error = problem;
            m_textCaseBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit textCaseFinished(epoch, generation, uno,
                                  applied && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::listActionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &uno, bool applied, const QString &error) {
            if (epoch != m_epoch || intent != m_pendingListActionIntent ||
                generation != m_pendingListActionContextGeneration ||
                uno != m_pendingListActionCommand)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && error.isEmpty()) || (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error : QStringLiteral("Malformed list-action result");
            m_listActionDeadline->stop();
            m_pendingListActionIntent =
                m_pendingListActionContextGeneration = 0;
            m_pendingListActionCommand.clear();
            m_listActionError = m_error = problem;
            m_listActionBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit listActionFinished(epoch, generation, uno,
                                    applied && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::listStructureResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &uno, bool applied, bool unchanged,
                 const QString &error) {
            if (epoch != m_epoch ||
                !m_listStructureState->matches(intent, generation, uno))
              return;
            const bool valid = isListStructureCommand(uno) &&
                error.size() <= 4096 && !(applied && unchanged) &&
                ((applied && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error
                : tr("Malformed list-structure result; unsaved state remains protected");
            const bool safeUnchanged = valid && !applied && unchanged &&
                m_listStructureState->noMutationObserved &&
                m_unconfirmedEdits.contains(intent);
            const bool success = valid && applied &&
                m_unconfirmedEdits.remove(intent);
            const bool wasDirty = m_listStructureState->wasDirty;
            const bool wasConfirmedDirty =
                m_listStructureState->wasConfirmedDirty;
            const bool hadValidatedHistory =
                m_listStructureState->hadValidatedHistory;
            const QString previousDirtyReason =
                m_listStructureState->previousDirtyReason;

            if (success) {
              m_listStructureState->clearPending();
              m_listStructureState->error.clear();
              m_error.clear();
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason = tr(
                  "Native list structure history confirms unsaved edit");
              if (!savePending())
                m_lifecycle = Editing;
              invalidate();
            } else if (safeUnchanged) {
              m_listStructureState->clearPending();
              m_unconfirmedEdits.remove(intent);
              m_listStructureState->error = m_error = problem;
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = hadValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousDirtyReason;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              m_listStructureState->quarantine(intent, problem);
              m_error = problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            emit changed();
            emit listStructureFinished(epoch, generation, uno, success,
                                       safeUnchanged, problem);
          });
  connect(m_engine, &LibreOfficeEngine::paragraphStyleUpdateResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &styleName, bool applied,
                 const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingParagraphStyleIntent ||
                generation != m_pendingParagraphStyleContextGeneration ||
                styleName != m_pendingParagraphStyle)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error
                : QStringLiteral("Malformed paragraph-style update result");
            m_paragraphStyleDeadline->stop();
            m_pendingParagraphStyleIntent =
                m_pendingParagraphStyleContextGeneration = 0;
            m_pendingParagraphStyle.clear();
            m_paragraphStyleUpdateError = m_error = problem;
            m_paragraphStyleUpdateBlocked =
                problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit paragraphStyleUpdateFinished(
                epoch, generation, styleName,
                applied && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::paragraphStyleCreationResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &styleName, bool created,
                 const QStringList &paragraphStyles, const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingParagraphStyleCreationIntent ||
                generation != m_pendingParagraphStyleCreationContextGeneration ||
                styleName != m_pendingParagraphStyleCreation)
              return;
            const bool catalogueValid = paragraphStyles.size() <= 8192 &&
                std::all_of(paragraphStyles.cbegin(), paragraphStyles.cend(),
                            [](const QString &style) {
                              return !style.isEmpty() && style.size() <= 256 &&
                                  !style.contains(QChar::Null) &&
                                  !style.contains('\n') && !style.contains('\r');
                            });
            const bool valid = error.size() <= 4096 &&
                ((created && error.isEmpty() && catalogueValid &&
                  paragraphStyles.contains(styleName)) ||
                 (!created && !error.isEmpty()));
            const QString problem = valid
                ? error
                : QStringLiteral("Malformed paragraph-style creation result");
            m_paragraphStyleCreationDeadline->stop();
            m_pendingParagraphStyleCreationIntent =
                m_pendingParagraphStyleCreationContextGeneration = 0;
            m_pendingParagraphStyleCreation.clear();
            m_paragraphStyleCreationError = m_error = problem;
            m_paragraphStyleCreationBlocked =
                problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (created && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_paragraphStyles = paragraphStyles;
              m_styleCatalogueError.clear();
            }
            emit changed();
            emit paragraphStyleCreationFinished(
                epoch, generation, styleName,
                created && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::paragraphStyleDeletionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &styleName, bool deleted,
                 const QStringList &paragraphStyles, const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingParagraphStyleDeletionIntent ||
                generation !=
                    m_pendingParagraphStyleDeletionCatalogueGeneration ||
                styleName != m_pendingParagraphStyleDeletion)
              return;
            const bool catalogueValid = paragraphStyles.size() <= 8192 &&
                std::all_of(paragraphStyles.cbegin(), paragraphStyles.cend(),
                            [](const QString &style) {
                              return !style.isEmpty() && style.size() <= 256 &&
                                  !style.contains(QChar::Null) &&
                                  !style.contains('\n') && !style.contains('\r');
                            });
            const bool valid = error.size() <= 4096 &&
                ((deleted && error.isEmpty() && catalogueValid &&
                  !paragraphStyles.contains(styleName)) ||
                 (!deleted && !error.isEmpty()));
            const QString problem = valid
                ? error
                : QStringLiteral("Malformed paragraph-style deletion result");
            m_paragraphStyleDeletionDeadline->stop();
            m_pendingParagraphStyleDeletionIntent =
                m_pendingParagraphStyleDeletionCatalogueGeneration = 0;
            m_pendingParagraphStyleDeletion.clear();
            m_paragraphStyleDeletionError = m_error = problem;
            m_paragraphStyleDeletionBlocked =
                problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (deleted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_paragraphStyles = paragraphStyles;
              m_styleCatalogueError.clear();
              ++m_paragraphStyleCatalogueGeneration;
            }
            emit changed();
            emit paragraphStyleDeletionFinished(
                epoch, generation, styleName,
                deleted && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::paragraphStyleCatalogueChanged, this,
          [this](quint64 epoch, const QStringList &paragraphStyles,
                 const QString &error) {
            if (epoch != m_epoch || !m_ready || error.size() > 4096 ||
                paragraphStyles.size() > 8192)
              return;
            m_styleCatalogueError = error;
            if (error.isEmpty()) {
              m_paragraphStyles = paragraphStyles;
              ++m_paragraphStyleCatalogueGeneration;
            }
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::languageSelectionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &scope, const QString &language, bool applied,
                 const QString &error) {
            if (epoch != m_epoch || intent != m_pendingLanguageIntent ||
                generation != m_pendingLanguageContextGeneration ||
                scope != m_pendingLanguageScope ||
                language != m_pendingLanguageName)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error : QStringLiteral("Malformed language-selection result");
            m_languageDeadline->stop();
            m_pendingLanguageIntent =
                m_pendingLanguageContextGeneration = 0;
            m_pendingLanguageScope.clear();
            m_pendingLanguageName.clear();
            m_languageSelectionError = m_error = problem;
            m_languageSelectionBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit languageSelectionFinished(
                epoch, generation, scope, language,
                applied && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::splitTableCellResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 int amount, bool horizontal, bool proportional, bool applied,
                 const QString &error) {
            if (epoch != m_epoch || intent != m_pendingSplitCellIntent ||
                generation != m_pendingSplitCellContextGeneration ||
                amount != m_pendingSplitCellAmount ||
                horizontal != m_pendingSplitCellHorizontal ||
                proportional != m_pendingSplitCellProportional)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error : QStringLiteral("Malformed Split Cells result");
            m_splitTableCellDeadline->stop();
            m_pendingSplitCellIntent =
                m_pendingSplitCellContextGeneration = 0;
            m_pendingSplitCellAmount = 0;
            m_pendingSplitCellHorizontal = true;
            m_pendingSplitCellProportional = false;
            m_splitTableCellError = m_error = problem;
            m_splitTableCellBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit splitTableCellFinished(
                epoch, generation, amount, horizontal, proportional,
                applied && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::splitTableResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation, int mode,
                 bool applied, bool mutationStarted, const QString &error) {
            if (epoch != m_epoch ||
                !m_tableSplitState->matches(intent, generation))
              return;
            const bool shapeValid = isValidSplitTableMode(mode) &&
                mode == m_tableSplitState->mode && error.size() <= 4096 &&
                ((applied && mutationStarted && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = shapeValid
                ? error
                : tr("Malformed Split Table result; unsaved state remains protected");
            const bool safeUnchanged = shapeValid && !applied &&
                !mutationStarted &&
                m_tableSplitState->noMutationObserved &&
                m_unconfirmedEdits.contains(intent);
            const bool success = shapeValid && applied &&
                m_unconfirmedEdits.remove(intent);
            const bool wasDirty = m_tableSplitState->wasDirty;
            const bool wasConfirmedDirty =
                m_tableSplitState->wasConfirmedDirty;
            const bool wasValidatedHistory =
                m_tableSplitState->hadValidatedHistory;
            const QString previousDirtyReason =
                m_tableSplitState->dirtyReason;

            if (success) {
              m_tableSplitState->clearPending();
              m_tableSplitState->error.clear();
              m_error.clear();
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason = tr(
                  "Native Split Table history confirms unsaved split");
              if (!savePending())
                m_lifecycle = Editing;
              m_tableContextValid = false;
              m_tableContextGeneration = 0;
              m_tableRow = m_tableColumn = -1;
              m_tableRows = m_tableColumns = 0;
            } else if (safeUnchanged) {
              m_tableSplitState->clearPending();
              m_unconfirmedEdits.remove(intent);
              m_tableSplitState->error = m_error = problem;
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousDirtyReason;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              m_tableSplitState->quarantine(intent, problem);
              m_error = problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            emit changed();
            emit splitTableFinished(epoch, generation, mode, success, problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableDistributeRowsResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 bool applied, bool unchanged, bool mutationStarted,
                 const QString &error) {
            if (epoch != m_epoch ||
                !m_tableDistributeRowsState->matches(intent, generation))
              return;
            const bool shapeValid = error.size() <= 4096 &&
                !(applied && unchanged) && (unchanged != mutationStarted) &&
                ((applied && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = shapeValid
                ? (applied ? QString()
                           : localizedTableDistributeRowsError(error))
                : tr("Malformed Distribute Rows Evenly result; unsaved state remains protected");
            const bool safeUnchanged = shapeValid && unchanged && !applied &&
                !mutationStarted &&
                m_tableDistributeRowsState->noMutationObserved &&
                m_unconfirmedEdits.contains(intent);
            const bool success = shapeValid && applied &&
                m_unconfirmedEdits.remove(intent);
            const bool wasDirty = m_tableDistributeRowsState->wasDirty;
            const bool wasConfirmedDirty =
                m_tableDistributeRowsState->wasConfirmedDirty;
            const bool wasValidatedHistory =
                m_tableDistributeRowsState->hadValidatedHistory;
            const QString previousDirtyReason =
                m_tableDistributeRowsState->dirtyReason;

            if (success) {
              m_tableDistributeRowsState->clearPending();
              m_tableDistributeRowsState->error.clear();
              m_error.clear();
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason = tr(
                  "Native Distribute Rows Evenly history confirms unsaved edit");
              if (!savePending())
                m_lifecycle = Editing;
              invalidate();
            } else if (safeUnchanged) {
              m_tableDistributeRowsState->clearPending();
              m_unconfirmedEdits.remove(intent);
              m_tableDistributeRowsState->error = m_error = problem;
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousDirtyReason;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              m_tableDistributeRowsState->quarantine(intent, problem);
              m_error = problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            emit changed();
            emit tableDistributeRowsFinished(epoch, generation, success,
                                             safeUnchanged, problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableBorderResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &preset, bool applied,
                 const QString &error) {
            if (epoch != m_epoch || intent != m_pendingTableBorderIntent ||
                generation != m_pendingTableBorderContextGeneration ||
                preset != m_pendingTableBorderPreset)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error : QStringLiteral("Malformed Table Borders result");
            m_tableBorderDeadline->stop();
            m_pendingTableBorderIntent =
                m_pendingTableBorderContextGeneration = 0;
            m_pendingTableBorderPreset.clear();
            m_tableBorderError = m_error = problem;
            m_tableBorderBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit tableBorderFinished(epoch, generation, preset,
                                     applied && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableCellBackgroundResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &color, bool applied,
                 const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingTableCellBackgroundIntent ||
                generation != m_pendingTableCellBackgroundContextGeneration ||
                color != m_pendingTableCellBackgroundColor)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && error.isEmpty()) ||
                 (!applied && !error.isEmpty()));
            const QString problem = valid
                ? error
                : QStringLiteral("Malformed Cell Background result");
            m_tableCellBackgroundDeadline->stop();
            m_pendingTableCellBackgroundIntent =
                m_pendingTableCellBackgroundContextGeneration = 0;
            m_pendingTableCellBackgroundColor.clear();
            m_tableCellBackgroundError = m_error = problem;
            m_tableCellBackgroundBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit tableCellBackgroundFinished(
                epoch, generation, color, applied && problem.isEmpty(),
                problem);
          });
  connect(
      m_engine, &LibreOfficeEngine::tableCellVerticalAlignmentResult, this,
      [this](quint64 epoch, quint64 intent, quint64 generation,
             const QString &alignment, bool applied, const QString &error) {
        if (epoch != m_epoch ||
            intent != m_pendingTableCellVerticalAlignmentIntent ||
            generation !=
                m_pendingTableCellVerticalAlignmentContextGeneration ||
            alignment != m_pendingTableCellVerticalAlignment)
          return;
        const bool valid = error.size() <= 4096 &&
            ((applied && error.isEmpty()) ||
             (!applied && !error.isEmpty()));
        const QString problem = valid
            ? error
            : QStringLiteral("Malformed cell vertical-alignment result");
        m_tableCellVerticalAlignmentDeadline->stop();
        m_pendingTableCellVerticalAlignmentIntent =
            m_pendingTableCellVerticalAlignmentContextGeneration = 0;
        m_pendingTableCellVerticalAlignment.clear();
        m_tableCellVerticalAlignmentError = m_error = problem;
        m_tableCellVerticalAlignmentBlocked = problem.startsWith("Malformed") ||
            problem.contains("timed out") ||
            problem.contains("did not confirm");
        if (applied && problem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_validatedHistoryBoundary = true;
        }
        emit changed();
        emit tableCellVerticalAlignmentFinished(
            epoch, generation, alignment,
            applied && problem.isEmpty(), problem);
      });
  connect(m_engine, &LibreOfficeEngine::tableToTextResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &delimiter, bool converted,
                 bool mutationStarted, const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_pendingTableToTextIntent ||
                generation != m_pendingTableToTextContextGeneration)
              return;
            const bool shapeValid = delimiter == QStringLiteral("\t") &&
                error.size() <= 4096 &&
                ((converted && mutationStarted && error.isEmpty()) ||
                 (!converted && !error.isEmpty()));
            QString problem = shapeValid
                ? error
                : tr("Malformed Table to Text result; unsaved state remains protected");
            const bool safeUnchanged = shapeValid && !converted &&
                !mutationStarted &&
                m_pendingTableToTextNoMutationObserved &&
                m_unconfirmedEdits.contains(intent);
            const bool success = shapeValid && converted &&
                m_unconfirmedEdits.remove(intent);
            const bool wasDirty = m_pendingTableToTextWasDirty;
            const bool wasConfirmedDirty =
                m_pendingTableToTextWasConfirmedDirty;
            const bool wasValidatedHistory =
                m_pendingTableToTextValidatedHistoryBoundary;
            const QString previousDirtyReason =
                m_pendingTableToTextDirtyReason;

            m_tableToTextDeadline->stop();
            m_pendingTableToTextIntent =
                m_pendingTableToTextContextGeneration = 0;
            m_pendingTableToTextDelimiter.clear();
            m_pendingTableToTextWasDirty = false;
            m_pendingTableToTextWasConfirmedDirty = false;
            m_pendingTableToTextValidatedHistoryBoundary = false;
            m_pendingTableToTextNoMutationObserved = false;
            m_pendingTableToTextDirtyReason.clear();
            if (success) {
              m_tableToTextError.clear();
              m_error.clear();
              m_validatedHistoryBoundary = true;
              // The worker has proven Undo +1 / Redo 0. Treat that bounded
              // history result as authoritative dirty evidence and retire the
              // frontend table identity immediately; a later genuine native
              // focus/selection event supplies the new text paragraph.
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason =
                  "Native Table to Text history confirms unsaved conversion";
              if (!savePending())
                m_lifecycle = Editing;
              m_tableContextValid = false;
              m_tableContextGeneration = 0;
              m_tableRow = m_tableColumn = -1;
              m_tableRows = m_tableColumns = 0;
            } else if (safeUnchanged) {
              // The worker proved that dispatch never began. Release only the
              // reserved intent and restore the exact dirty/history boundary
              // captured before markEdited(), after the paired typed result.
              m_unconfirmedEdits.remove(intent);
              m_tableToTextError = m_error = problem;
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousDirtyReason;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              // A result after native dispatch without exact history proof is
              // never a safe no-op. Retain the intent and quarantine this
              // helper epoch so Save or another edit cannot race it.
              m_quarantinedTableToTextIntent = intent;
              m_tableToTextBlocked = true;
              m_tableToTextError = m_error = problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            emit changed();
            emit tableToTextFinished(epoch, generation, delimiter,
                                     success, problem);
          });
  connect(m_engine, &LibreOfficeEngine::textSelectionIdentityResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QByteArray &sha256, int utf8Bytes,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_pendingTextToTableCaptureTicket ||
                generation != m_pendingTextToTableCaptureGeneration)
              return;
            const bool successShape = error.isEmpty() && sha256.size() == 32 &&
                utf8Bytes >= 1 && utf8Bytes <= 65536;
            const bool failureShape = !error.isEmpty() && error.size() <= 4096 &&
                sha256.isEmpty() && utf8Bytes == 0;
            const bool contextCurrent = generation == m_textContextGeneration &&
                m_ready && m_nativeEditStateKnown && !m_readOnly &&
                !m_viewReadOnly && !m_recoveryRequired &&
                m_nativeTextSelectionActive && textContextValid() &&
                !m_tableContextValid && m_graphicSelectionKnown &&
                !m_graphicSelectionActive &&
                m_redlineCatalogueGeneration &&
                m_redlineCatalogueError.isEmpty() && m_redlines.isEmpty();
            QString problem;
            if (!successShape && !failureShape)
              problem = tr("Malformed Text to Table selection identity result");
            else if (!error.isEmpty())
              problem = error;
            else if (!contextCurrent)
              problem = tr(
                  "The text selection changed before Text to Table was prepared");

            clearTextToTablePreparation();
            if (problem.isEmpty()) {
              m_preparedTextToTableSelectionTicket = ticket;
              m_preparedTextToTableContextGeneration = generation;
              m_preparedTextToTableSelectionSha256 = sha256;
              m_preparedTextToTableSelectionUtf8Bytes = utf8Bytes;
              m_textToTableError.clear();
              m_error.clear();
            } else {
              m_textToTableError = m_error = problem;
              if (!successShape && !failureShape)
                m_textToTableBlocked = true;
            }
            emit changed();
            emit textToTablePrepared(epoch, generation, ticket,
                                     problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::textToTableResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 bool converted, bool unchanged, bool mutationStarted,
                 const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_pendingTextToTableIntent ||
                generation != m_pendingTextToTableContextGeneration)
              return;
            const auto ticket = m_pendingTextToTableSelectionTicket;
            const bool shapeValid = error.size() <= 4096 &&
                ((converted && !unchanged && mutationStarted &&
                  error.isEmpty()) ||
                 (!converted && unchanged && !mutationStarted &&
                  !error.isEmpty()) ||
                 (!converted && !unchanged && mutationStarted &&
                  !error.isEmpty()));
            QString problem = shapeValid
                ? error
                : tr(
                    "Malformed Text to Table result; unsaved state remains protected");
            const bool safeUnchanged = shapeValid && unchanged &&
                m_pendingTextToTableNoMutationObserved &&
                m_unconfirmedEdits.contains(intent);
            const bool success = shapeValid && converted &&
                m_unconfirmedEdits.remove(intent);
            const bool wasDirty = m_pendingTextToTableWasDirty;
            const bool wasConfirmedDirty =
                m_pendingTextToTableWasConfirmedDirty;
            const bool wasValidatedHistory =
                m_pendingTextToTableValidatedHistoryBoundary;
            const QString previousDirtyReason =
                m_pendingTextToTableDirtyReason;

            clearTextToTableConversion();
            bool retiredTextContext = false;
            if (success) {
              m_textToTableError.clear();
              m_error.clear();
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason =
                  "Native Text to Table history confirms unsaved conversion";
              if (!savePending())
                m_lifecycle = Editing;
              if (m_textContextGeneration == generation) {
                m_contextText.clear();
                m_contextCursor = m_contextAnchor = -1;
                m_contextValid = false;
                m_searchCaretAvailable = false;
                m_selectionValid = false;
                m_contextNoSelection = false;
                m_nativeTextSelectionActive = false;
                ++m_textContextGeneration;
                retiredTextContext = true;
              }
            } else if (safeUnchanged) {
              m_unconfirmedEdits.remove(intent);
              m_textToTableError = m_error = problem;
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousDirtyReason;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              m_quarantinedTextToTableIntent = intent;
              m_textToTableBlocked = true;
              m_textToTableError = m_error = problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            if (retiredTextContext)
              emit textContextChanged();
            emit changed();
            emit textToTableFinished(epoch, generation, ticket, success,
                                     problem);
          });
  connect(m_engine, &LibreOfficeEngine::sortSelectionIdentityResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QString &mode, const QByteArray &sha256,
                 int utf8Bytes, const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_pendingSortCaptureTicket ||
                generation != m_pendingSortCaptureGeneration ||
                mode != m_pendingSortCaptureMode)
              return;
            const bool successShape = error.isEmpty() && sha256.size() == 32 &&
                utf8Bytes >= 1 && utf8Bytes <= 65536;
            const bool failureShape = !error.isEmpty() && error.size() <= 4096 &&
                sha256.isEmpty() && utf8Bytes == 0;
            const bool contextCurrent = sortContextCurrent(mode, generation);
            QString problem;
            if (!successShape && !failureShape)
              problem = tr("Malformed Sort selection identity result");
            else if (!error.isEmpty())
              problem = localizedSortError(error);
            else if (!contextCurrent)
              problem = tr("The selection changed before Sort was prepared");

            clearSortPreparation();
            if (problem.isEmpty()) {
              m_preparedSortSelectionTicket = ticket;
              m_preparedSortContextGeneration = generation;
              m_preparedSortMode = mode;
              m_preparedSortSelectionSha256 = sha256;
              m_preparedSortSelectionUtf8Bytes = utf8Bytes;
              m_sortError.clear();
              m_error.clear();
            } else {
              m_sortError = m_error = problem;
              if (!successShape && !failureShape)
                m_sortBlocked = true;
            }
            emit changed();
            emit sortSelectionPrepared(epoch, generation, ticket, mode,
                                       problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::sortSelectionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &mode, bool descending, bool sorted,
                 bool unchanged, bool mutationStarted,
                 const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_pendingSortIntent ||
                generation != m_pendingSortContextGeneration ||
                mode != m_pendingSortMode ||
                descending != m_pendingSortDescending)
              return;
            const auto ticket = m_pendingSortSelectionTicket;
            const bool shapeValid = error.size() <= 4096 &&
                ((sorted && !unchanged && mutationStarted && error.isEmpty()) ||
                 (!sorted && unchanged && !mutationStarted &&
                  !error.isEmpty()) ||
                 (!sorted && !unchanged && mutationStarted &&
                  !error.isEmpty()));
            const QString problem = shapeValid
                ? localizedSortError(error)
                : tr("Malformed Sort result; unsaved state remains protected");
            const bool safeUnchanged = shapeValid && unchanged &&
                m_pendingSortNoMutationObserved &&
                m_unconfirmedEdits.contains(intent);
            const bool success = shapeValid && sorted &&
                m_unconfirmedEdits.remove(intent);
            const bool wasDirty = m_pendingSortWasDirty;
            const bool wasConfirmedDirty = m_pendingSortWasConfirmedDirty;
            const bool wasValidatedHistory =
                m_pendingSortValidatedHistoryBoundary;
            const QString previousDirtyReason = m_pendingSortDirtyReason;
            clearSortOperation();
            if (success) {
              m_sortError.clear();
              m_error.clear();
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason = "Native Sort history confirms unsaved sorting";
              if (!savePending())
                m_lifecycle = Editing;
            } else if (safeUnchanged) {
              m_unconfirmedEdits.remove(intent);
              m_sortError = m_error = problem;
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousDirtyReason;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              m_quarantinedSortIntent = intent;
              m_sortBlocked = true;
              m_sortError = m_error = problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            emit changed();
            emit sortSelectionFinished(epoch, generation, ticket, mode,
                                       descending, success, problem);
          });
  connect(m_engine, &LibreOfficeEngine::wordCountResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
            if (epoch != m_epoch || !ticket)
              return;
            const bool live = success && data.value("live").toBool();
            if (live && ticket == m_wordCount.expiredLiveTicket) {
              m_wordCount.expiredLiveTicket = 0;
              QMetaObject::invokeMethod(m_engine, [this, epoch, ticket] {
                m_engine->closeLiveWordCount(epoch, ticket);
              });
              return;
            }
            if (ticket != m_wordCount.ticket ||
                generation != m_wordCount.contextGeneration)
              return;
            m_wordCount.deadline->stop();
            m_wordCount.ticket = m_wordCount.contextGeneration = 0;
            const bool current = generation == m_textContextGeneration &&
                (!live || m_wordCount.requestedLive);
            m_wordCount.requestedLive = false;
            QString problem;
            const bool accepted = success && current;
            if (live) {
              m_wordCount.liveTicket = ticket;
              if (!accepted)
                closeLiveWordCount(epoch, ticket);
            }
            if (success && !current) {
              problem = tr("The document context changed before Word Count completed");
            } else if (!success) {
              problem = mutationObserved
                  ? tr("Word Count changed native history; unsaved state remains protected")
                  : tr("Word Count could not be read safely; reopen before retrying");
              m_wordCount.blocked = true;
            }
            if (accepted) {
              m_wordCount.error.clear();
              m_error.clear();
            } else {
              m_wordCount.error = m_error = problem;
              if (mutationObserved) {
                m_dirty = true;
                m_ready = false;
                m_recoveryRequired = true;
                m_lifecycle = TimedOut;
              }
            }
            emit changed();
            emit wordCountFinished(epoch, generation, ticket,
                                   accepted ? data : QVariantMap(), accepted,
                                   problem.isEmpty() ? error : problem);
          });
  connect(m_engine, &LibreOfficeEngine::wordCountLiveResult, this,
          [this](quint64 epoch, quint64 ticket, const QVariantMap &data,
                 const QString &error) {
            if (epoch != m_epoch || !ticket || ticket != m_wordCount.liveTicket)
              return;
            if (data.isEmpty()) {
              m_wordCount.deadline->stop();
              m_wordCount.liveTicket = 0;
              m_wordCount.closing = false;
              if (!error.isEmpty()) {
                m_wordCount.blocked = true;
                m_wordCount.error = m_error =
                    tr("Word Count could not close safely; reopen before retrying");
              }
              emit changed();
            } else if (m_wordCount.closing || !m_ready || m_recoveryRequired) {
              return;
            }
            emit wordCountLiveChanged(epoch, ticket, data);
          });
  connect(m_engine, &LibreOfficeEngine::spellingDialogResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_spellingState->ticket ||
                generation != m_spellingState->contextGeneration)
              return;
            m_spellingState->deadline->stop();
            m_spellingState->ticket = m_spellingState->contextGeneration = 0;
            QString problem = error;
            // Opening and closing the native modeless spelling dialog emits
            // fresh cursor/selection callbacks even when the document and
            // caret did not change.  All document input is blocked while the
            // request is exclusive, so bind the prepared snapshot to the
            // settled context generation after the native dialog closes.
            const auto preparedGeneration = m_textContextGeneration;
            const bool accepted = success && !mutationObserved &&
                preparedGeneration != 0;
            if (accepted) {
              m_spellingState->preparedTicket = ticket;
              m_spellingState->preparedContextGeneration =
                  preparedGeneration;
              m_spellingState->preparedData = data;
              m_spellingState->error.clear();
              m_error.clear();
            } else {
              m_spellingState->preparedTicket =
                  m_spellingState->preparedContextGeneration = 0;
              m_spellingState->preparedData.clear();
              m_spellingState->blocked = true;
              if (problem.isEmpty())
                problem = mutationObserved
                    ? tr("Spelling changed native history; unsaved state remains protected")
                    : tr("Spelling could not be read safely; reopen before retrying");
              m_spellingState->error = m_error = problem;
              if (mutationObserved) {
                m_dirty = true;
                m_ready = false;
                m_recoveryRequired = true;
                m_lifecycle = TimedOut;
              }
            }
            emit changed();
            emit spellingDialogPrepared(epoch,
                                         accepted ? preparedGeneration
                                                  : generation,
                                         ticket,
                                         accepted ? data : QVariantMap(),
                                         accepted, problem);
          });
  connect(m_engine, &LibreOfficeEngine::spellingSuggestionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QVariantMap &, bool applied, bool unchanged,
                 bool mutationStarted, const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_spellingState->intent ||
                generation != m_spellingState->pendingContextGeneration)
              return;
            m_spellingState->deadline->stop();
            const auto preparationTicket =
                m_spellingState->preparationTicket;
            const bool wasDirty = m_spellingState->wasDirty;
            const bool wasConfirmedDirty =
                m_spellingState->wasConfirmedDirty;
            const bool wasValidatedHistory =
                m_spellingState->validatedHistoryBoundary;
            const auto previousReason = m_spellingState->dirtyReason;
            m_spellingState->intent = 0;
            m_spellingState->preparationTicket = 0;
            m_spellingState->pendingContextGeneration = 0;
            m_spellingState->wasDirty = false;
            m_spellingState->wasConfirmedDirty = false;
            m_spellingState->validatedHistoryBoundary = false;
            m_spellingState->dirtyReason.clear();
            m_spellingState->preparedTicket =
                m_spellingState->preparedContextGeneration = 0;
            m_spellingState->preparedData.clear();
            QString problem = error;
            if (applied) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = true;
              m_dirty = true;
              m_validatedHistoryBoundary = true;
              m_dirtyReason =
                  "Native Spelling history confirms an unsaved correction";
              if (!savePending())
                m_lifecycle = Editing;
              m_spellingState->error.clear();
              m_error.clear();
            } else if (unchanged && !mutationStarted) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousReason;
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
              if (problem.isEmpty())
                problem = tr("LibreOffice left the spelling correction unchanged");
              m_spellingState->error = m_error = problem;
            } else {
              m_spellingState->blocked = true;
              m_spellingState->error = m_error = problem.isEmpty()
                  ? tr("Spelling correction could not be confirmed; unsaved state remains protected")
                  : problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            emit changed();
            emit spellingSuggestionApplied(
                epoch, generation, preparationTicket, applied,
                m_spellingState->error);
          });
  connect(m_engine, &LibreOfficeEngine::thesaurusDialogResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
            auto *state = m_thesaurusState;
            if (epoch != m_epoch || !ticket || ticket != state->ticket ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            state->ticket = state->contextGeneration = 0;
            QString problem = error;
            // Native dialog open/close republishes the same caret callbacks.
            // Input stays exclusive, so bind the prepared snapshot to the
            // settled generation after the dialog closes.
            const auto preparedGeneration = m_textContextGeneration;
            const bool accepted = success && !mutationObserved &&
                preparedGeneration != 0;
            if (accepted) {
              state->preparedTicket = ticket;
              state->preparedContextGeneration = preparedGeneration;
              state->preparedData = data;
              state->error.clear();
              m_error.clear();
            } else {
              state->preparedTicket = state->preparedContextGeneration = 0;
              state->preparedData.clear();
              state->blocked = true;
              if (problem.isEmpty())
                problem = mutationObserved
                    ? tr("Thesaurus changed native history; unsaved state remains protected")
                    : tr("Thesaurus could not be read safely; reopen before retrying");
              state->error = m_error = problem;
              if (mutationObserved) {
                m_dirty = true;
                m_ready = false;
                m_recoveryRequired = true;
                m_lifecycle = TimedOut;
              }
            }
            emit changed();
            emit thesaurusPrepared(epoch,
                                   accepted ? preparedGeneration : generation,
                                   ticket,
                                   accepted ? data : QVariantMap(), accepted,
                                   problem);
          });
  connect(m_engine, &LibreOfficeEngine::thesaurusAlternativeResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QVariantMap &, bool applied, bool unchanged,
                 bool mutationStarted, const QString &error) {
            auto *state = m_thesaurusState;
            if (epoch != m_epoch || !intent || intent != state->intent ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            const auto preparationTicket = state->preparationTicket;
            const bool wasDirty = state->wasDirty;
            const bool wasConfirmedDirty = state->wasConfirmedDirty;
            const bool wasValidatedHistory = state->validatedHistoryBoundary;
            const auto previousReason = state->dirtyReason;
            state->intent = state->preparationTicket = 0;
            state->contextGeneration = 0;
            state->preparedTicket = state->preparedContextGeneration = 0;
            state->preparedData.clear();
            state->wasDirty = state->wasConfirmedDirty =
                state->validatedHistoryBoundary = false;
            state->dirtyReason.clear();
            QString problem = error;
            if (applied) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = true;
              m_dirty = true;
              m_validatedHistoryBoundary = true;
              m_dirtyReason =
                  "Native Thesaurus history confirms an unsaved replacement";
              if (!savePending())
                m_lifecycle = Editing;
              state->error.clear();
              m_error.clear();
            } else if (unchanged && !mutationStarted) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = wasConfirmedDirty;
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = previousReason;
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
              if (problem.isEmpty())
                problem = tr("LibreOffice left the Thesaurus replacement unchanged");
              state->error = m_error = problem;
            } else {
              state->blocked = true;
              state->error = m_error = problem.isEmpty()
                  ? tr("Thesaurus replacement could not be confirmed; unsaved state remains protected")
                  : problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            emit changed();
            emit thesaurusAlternativeApplied(epoch, generation,
                                              preparationTicket, applied,
                                              state->error);
          });
  connect(m_engine, &LibreOfficeEngine::documentPropertiesResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_documentPropertiesTicket ||
                generation != m_documentPropertiesContextGeneration)
              return;
            m_documentPropertiesDeadline->stop();
            m_documentPropertiesTicket = m_documentPropertiesContextGeneration =
                0;
            const bool current = generation == m_textContextGeneration;
            const bool accepted = success && current && !mutationObserved;
            QString problem;
            if (success && !current)
              problem = tr(
                  "The document context changed before Document Properties completed");
            else if (!success)
              problem = mutationObserved
                  ? tr("Document Properties changed native history; unsaved state remains protected")
                  : tr("Document Properties could not be read safely; reopen before retrying");
            if (accepted) {
              m_preparedDocumentPropertiesTicket = ticket;
              m_preparedDocumentPropertiesContextGeneration = generation;
              m_preparedDocumentPropertiesData = data;
              m_documentPropertiesError.clear();
              m_error.clear();
            } else {
              m_preparedDocumentPropertiesTicket =
                  m_preparedDocumentPropertiesContextGeneration = 0;
              m_preparedDocumentPropertiesData.clear();
              m_documentPropertiesError = m_error = problem;
              m_documentPropertiesBlocked = !success || mutationObserved;
              if (mutationObserved) {
                m_dirty = true;
                m_ready = false;
                m_recoveryRequired = true;
                m_lifecycle = TimedOut;
              }
            }
            emit changed();
            emit documentPropertiesPrepared(
                epoch, generation, ticket,
                accepted ? data : QVariantMap(), accepted,
                problem.isEmpty() ? error : problem);
          });
  connect(
      m_engine, &LibreOfficeEngine::documentPropertiesUpdateResult, this,
      [this](quint64 epoch, quint64 intent, quint64 generation,
             const QVariantMap &data, bool updated, bool unchanged,
             bool mutationStarted, const QString &error) {
        if (epoch != m_epoch || !intent ||
            intent != m_pendingDocumentPropertiesIntent ||
            generation != m_pendingDocumentPropertiesContextGeneration)
          return;
        m_documentPropertiesDeadline->stop();
        const auto preparationTicket =
            m_pendingDocumentPropertiesPreparationTicket;
        const auto expected = m_pendingDocumentPropertiesData;
        const bool wasDirty = m_pendingDocumentPropertiesWasDirty;
        const bool wasConfirmedDirty =
            m_pendingDocumentPropertiesWasConfirmedDirty;
        const bool wasValidatedHistory =
            m_pendingDocumentPropertiesValidatedHistoryBoundary;
        const auto previousDirtyReason =
            m_pendingDocumentPropertiesDirtyReason;
        const bool current = generation == m_textContextGeneration;
        const bool exact = data.value("title") == expected.value("title") &&
            data.value("subject") == expected.value("subject") &&
            data.value("keywords") == expected.value("keywords") &&
            data.value("comments") == expected.value("comments");
        const bool accepted = updated && current && exact && error.isEmpty();
        const bool safeUnchanged = unchanged && !mutationStarted && current;
        QString problem = error;
        if (updated && (!current || !exact))
          problem = tr(
              "The document context changed before Document Properties was confirmed");
        if (accepted) {
          m_unconfirmedEdits.remove(intent);
          m_confirmedDirty = true;
          m_dirty = true;
          m_validatedHistoryBoundary = true;
          m_dirtyReason =
              "Native Document Properties read-back confirms unsaved metadata";
          m_documentPropertiesError.clear();
          m_error.clear();
          if (!savePending())
            m_lifecycle = Editing;
        } else if (safeUnchanged) {
          m_unconfirmedEdits.remove(intent);
          m_confirmedDirty = wasConfirmedDirty;
          m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
          m_validatedHistoryBoundary = wasValidatedHistory;
          m_dirtyReason = previousDirtyReason;
          m_documentPropertiesError = m_error = problem;
          if (!savePending())
            m_lifecycle = m_dirty ? Editing : DocumentOpen;
        } else {
          m_documentPropertiesBlocked = true;
          m_documentPropertiesError = m_error = problem.isEmpty()
              ? tr("Document Properties could not be confirmed; unsaved state remains protected")
              : problem;
          m_dirty = true;
          m_ready = false;
          m_recoveryRequired = true;
          m_lifecycle = TimedOut;
        }
        if (m_unconfirmedEdits.isEmpty())
          m_visualEditPending = false;
        m_pendingDocumentPropertiesIntent = 0;
        m_pendingDocumentPropertiesPreparationTicket = 0;
        m_pendingDocumentPropertiesContextGeneration = 0;
        m_pendingDocumentPropertiesData.clear();
        m_pendingDocumentPropertiesWasDirty = false;
        m_pendingDocumentPropertiesWasConfirmedDirty = false;
        m_pendingDocumentPropertiesValidatedHistoryBoundary = false;
        m_pendingDocumentPropertiesDirtyReason.clear();
        m_preparedDocumentPropertiesTicket =
            m_preparedDocumentPropertiesContextGeneration = 0;
        m_preparedDocumentPropertiesData.clear();
        emit changed();
        emit documentPropertiesUpdated(
            epoch, generation, preparationTicket,
            accepted ? data : QVariantMap(), accepted,
            accepted ? QString() : m_documentPropertiesError);
      });
  connect(m_engine, &LibreOfficeEngine::paragraphIndentsResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
            auto *state = m_paragraphIndentState;
            if (epoch != m_epoch || !ticket || ticket != state->ticket ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            state->ticket = state->contextGeneration = 0;
            const bool current = generation == m_textContextGeneration;
            const bool accepted = success && current && !mutationObserved;
            QString problem = error;
            if (success && !current)
              problem = tr(
                  "The document context changed before Paragraph indents completed");
            else if (!success && problem.isEmpty())
              problem = mutationObserved
                  ? tr("Paragraph indents changed native history while reading; unsaved state remains protected")
                  : tr("Paragraph indents could not be read safely; reopen before retrying");
            if (accepted) {
              state->preparedTicket = ticket;
              state->preparedContextGeneration = generation;
              state->preparedData = data;
              state->error.clear();
              m_error.clear();
            } else {
              state->preparedTicket = state->preparedContextGeneration = 0;
              state->preparedData.clear();
              state->error = m_error = problem;
              state->blocked = !success || mutationObserved;
              if (mutationObserved) {
                m_dirty = true;
                m_ready = false;
                m_recoveryRequired = true;
                m_lifecycle = TimedOut;
              }
            }
            emit changed();
            emit paragraphIndentsPrepared(
                epoch, generation, ticket, accepted ? data : QVariantMap(),
                accepted, problem);
          });
  connect(m_engine, &LibreOfficeEngine::paragraphIndentsUpdateResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QVariantMap &data, bool updated, bool unchanged,
                 bool mutationStarted, const QString &error) {
            auto *state = m_paragraphIndentState;
            if (epoch != m_epoch || !intent || intent != state->intent ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            const auto ticket = state->preparationTicket;
            const auto target = state->targetData;
            const bool wasDirty = state->wasDirty;
            const bool wasConfirmedDirty = state->wasConfirmedDirty;
            const bool wasValidatedHistory = state->validatedHistoryBoundary;
            const auto previousDirtyReason = state->dirtyReason;
            const bool current = generation == m_textContextGeneration;
            const bool exact = paragraphIndentValuesEqual(
                data, target,
                state->preparedData.value("tabStops") != target.value("tabStops"));
            const bool accepted = updated && current && exact && error.isEmpty();
            const bool safeUnchanged = unchanged && !mutationStarted && current;
            QString problem = error;
            if (updated && (!current || !exact))
              problem = tr(
                  "The document context changed before Paragraph indents were confirmed");
            if (accepted) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = m_dirty = true;
              m_validatedHistoryBoundary = true;
              m_dirtyReason =
                  "Native Paragraph dialog read-back confirms unsaved indents";
              state->error.clear();
              m_error.clear();
              if (!savePending())
                m_lifecycle = Editing;
            } else if (safeUnchanged) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = wasConfirmedDirty;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirtyReason = previousDirtyReason;
              state->error = m_error = problem;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              state->blocked = true;
              state->error = m_error = problem.isEmpty()
                  ? tr("Paragraph indents could not be confirmed; unsaved state remains protected")
                  : problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            state->intent = state->contextGeneration =
                state->preparationTicket = 0;
            state->targetData.clear();
            state->wasDirty = state->wasConfirmedDirty =
                state->validatedHistoryBoundary = false;
            state->dirtyReason.clear();
            state->preparedTicket = state->preparedContextGeneration = 0;
            state->preparedData.clear();
            emit changed();
            emit paragraphIndentsUpdated(
                epoch, generation, ticket, accepted ? data : QVariantMap(),
                accepted, accepted ? QString() : state->error);
          });
  connect(m_engine, &LibreOfficeEngine::tableLayoutResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
    auto *state = m_tableLayoutState;
    if (epoch != m_epoch || !ticket ||
        ticket != state->preparation.pendingTicket() || generation != state->generation)
      return;
    if (mutationObserved) {
      m_dirty = true;
      m_ready = false;
      m_recoveryRequired = true;
      m_lifecycle = TimedOut;
      failTableLayout(error.isEmpty()
          ? tr("Table Properties native history could not be confirmed; unsaved state remains protected")
          : error);
      return;
    }
    state->deadline->stop();
    const auto native = success && generation == tableContextGeneration()
        ? TableLayoutSnapshot::fromPayload(data) : std::nullopt;
    if (!state->preparation.complete(epoch, generation, ticket, native))
      return;
    const auto problem = native ? QString() : (error.isEmpty()
        ? tr("The table cell changed or geometry is unavailable") : error);
    state->error = m_error = problem;
    emit changed();
    emit tableLayoutPrepared(epoch, generation, ticket,
                             native ? native->payload() : QVariantMap(),
                             native.has_value(), problem);
  });
  connect(m_engine, &LibreOfficeEngine::tableLayoutUpdateResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QVariantMap &data, bool updated, bool unchanged,
                 bool mutationStarted, const QString &error) {
    auto *state = m_tableLayoutState;
    if (epoch != m_epoch || !intent || intent != state->intent ||
        generation != state->generation)
      return;
    const auto ticket = state->preparationTicket;
    const auto native = TableLayoutSnapshot::fromPayload(data);
    const bool exact = updated && mutationStarted && error.isEmpty() && native &&
        state->original && confirmsTableLayout(*state->original, *native,
                                               state->alignment, state->width,
                                               state->column);
    if (exact) {
      m_unconfirmedEdits.remove(intent);
      m_confirmedDirty = m_dirty = true;
      m_validatedHistoryBoundary = true;
      m_dirtyReason = tr("Native Table Properties readback confirms unsaved table layout");
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = Editing;
      state->reset();
      m_error.clear();
      emit changed();
      emit tableLayoutUpdated(epoch, generation, ticket, data, true, {});
    } else if (unchanged && !mutationStarted) {
      restoreUnsentTableLayout();
      state->error = m_error = error;
      emit changed();
      emit tableLayoutUpdated(epoch, generation, ticket, {}, false, error);
    } else {
      failTableLayout(error.isEmpty()
          ? tr("Table Properties update could not be confirmed; unsaved state remains protected")
          : error);
    }
  });
  connect(m_engine, &LibreOfficeEngine::pageColumnsResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
            auto *state = m_pageColumnsState;
            if (epoch != m_epoch || !ticket || ticket != state->ticket ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            state->ticket = state->contextGeneration = 0;
            const bool current = generation == m_textContextGeneration;
            const bool accepted = success && current && !mutationObserved &&
                pageColumnsDataValid(data);
            QString problem = error;
            if (success && !current)
              problem = tr(
                  "The document context changed before Page columns completed");
            else if (!success && problem.isEmpty())
              problem = mutationObserved
                  ? tr("Page columns changed native history while reading; unsaved state remains protected")
                  : tr("Page columns could not be read safely; reopen before retrying");
            if (accepted) {
              state->preparedTicket = ticket;
              state->preparedContextGeneration = generation;
              state->preparedData = data;
              state->error.clear();
              m_error.clear();
            } else {
              state->preparedTicket = state->preparedContextGeneration = 0;
              state->preparedData.clear();
              state->error = m_error = problem;
              state->blocked = !success || mutationObserved;
              if (mutationObserved) {
                m_dirty = true;
                m_ready = false;
                m_recoveryRequired = true;
                m_lifecycle = TimedOut;
              }
            }
            emit changed();
            emit pageColumnsPrepared(
                epoch, generation, ticket, accepted ? data : QVariantMap(),
                accepted, problem);
          });
  connect(m_engine, &LibreOfficeEngine::pageColumnsUpdateResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QVariantMap &data, bool updated, bool unchanged,
                 bool mutationStarted, const QString &error) {
            auto *state = m_pageColumnsState;
            if (epoch != m_epoch || !intent || intent != state->intent ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            const auto ticket = state->preparationTicket;
            const auto target = state->targetData;
            const bool wasDirty = state->wasDirty;
            const bool wasConfirmedDirty = state->wasConfirmedDirty;
            const bool wasValidatedHistory = state->validatedHistoryBoundary;
            const auto previousDirtyReason = state->dirtyReason;
            const bool exact = pageColumnsValuesEqual(data, target);
            // A confirmed page-style mutation legitimately refreshes the
            // native text-context generation. The worker has already fenced
            // the document epoch, request intent, paragraph/caret/selection,
            // history delta and native dialog readback, so that refresh must
            // not turn the successful edit into a false stale-result failure.
            const bool accepted = updated && exact && error.isEmpty();
            const bool current = generation == m_textContextGeneration;
            const bool safeUnchanged = unchanged && !mutationStarted && current;
            QString problem = error;
            if (updated && !exact)
              problem = tr(
                  "The document context changed before Page columns were confirmed");
            if (accepted) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = m_dirty = true;
              m_validatedHistoryBoundary = true;
              m_dirtyReason =
                  "Native Columns dialog read-back confirms unsaved page columns";
              state->error.clear();
              m_error.clear();
              if (!savePending())
                m_lifecycle = Editing;
            } else if (safeUnchanged) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = wasConfirmedDirty;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirtyReason = previousDirtyReason;
              state->error = m_error = problem;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              state->blocked = true;
              state->error = m_error = problem.isEmpty()
                  ? tr("Page columns could not be confirmed; unsaved state remains protected")
                  : problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            state->intent = state->contextGeneration =
                state->preparationTicket = 0;
            state->targetData.clear();
            state->wasDirty = state->wasConfirmedDirty =
                state->validatedHistoryBoundary = false;
            state->dirtyReason.clear();
            state->preparedTicket = state->preparedContextGeneration = 0;
            state->preparedData.clear();
            emit changed();
            emit pageColumnsUpdated(
                epoch, generation, ticket, accepted ? data : QVariantMap(),
                accepted, accepted ? QString() : state->error);
          });
  connect(m_engine, &LibreOfficeEngine::characterSelectionStateResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, const QString &error) {
            auto *state = m_characterFormatState;
            if (epoch != m_epoch || !ticket ||
                ticket != state->selectionTicket ||
                generation != state->selectionContextGeneration)
              return;
            state->selectionDeadline->stop();
            state->selectionTicket = state->selectionContextGeneration = 0;
            const auto snapshot = KitCharacterState::fromPayload(data);
            const bool current = generation == m_textContextGeneration &&
                m_ready && !m_recoveryRequired && textContextValid() &&
                m_graphicSelectionKnown && !m_graphicSelectionActive;
            if (success && current && snapshot) {
              state->selectionData = data;
              state->selectionError.clear();
              publishCharacterSelectionState(data);
            } else {
              state->selectionData.clear();
              state->selectionError = error.isEmpty()
                  ? tr("Writer character selection state is unavailable")
                  : error;
              clearCharacterSelectionState();
            }
          });
  connect(m_engine, &LibreOfficeEngine::characterFormatResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 const QVariantMap &data, bool success, bool mutationObserved,
                 const QString &error) {
            auto *state = m_characterFormatState;
            if (epoch != m_epoch || !ticket || ticket != state->ticket ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            state->ticket = state->contextGeneration = 0;
            const bool current = generation == m_textContextGeneration;
            const bool accepted = success && current && !mutationObserved &&
                characterFormatDataValid(data);
            QString problem = error;
            if (success && !current)
              problem = tr(
                  "The document context changed before Character format completed");
            else if (!success && problem.isEmpty())
              problem = mutationObserved
                  ? tr("Character format changed native history while reading; unsaved state remains protected")
                  : tr("Character format could not be read safely; reopen before retrying");
            if (accepted) {
              state->preparedTicket = ticket;
              state->preparedContextGeneration = generation;
              state->preparedData = data;
              state->error.clear();
              m_error.clear();
            } else {
              state->preparedTicket = state->preparedContextGeneration = 0;
              state->preparedData.clear();
              state->error = m_error = problem;
              state->blocked = !success || mutationObserved;
              if (mutationObserved) {
                m_dirty = true;
                m_ready = false;
                m_recoveryRequired = true;
                m_lifecycle = TimedOut;
              }
            }
            emit changed();
            emit characterFormatPrepared(
                epoch, generation, ticket, accepted ? data : QVariantMap(),
                accepted, problem);
          });
  connect(m_engine, &LibreOfficeEngine::characterFormatUpdateResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QVariantMap &data, bool updated, bool unchanged,
                 bool mutationStarted, const QString &error) {
            auto *state = m_characterFormatState;
            if (epoch != m_epoch || !intent || intent != state->intent ||
                generation != state->contextGeneration)
              return;
            state->deadline->stop();
            const auto ticket = state->preparationTicket;
            const auto target = state->targetData;
            const bool wasDirty = state->wasDirty;
            const bool wasConfirmedDirty = state->wasConfirmedDirty;
            const bool wasValidatedHistory = state->validatedHistoryBoundary;
            const auto previousDirtyReason = state->dirtyReason;
            const bool current = generation == m_textContextGeneration;
            const bool exact = characterFormatValuesEqual(data, target);
            const bool accepted = updated && current && exact && error.isEmpty();
            const bool safeUnchanged = unchanged && !mutationStarted && current;
            QString problem = error;
            if (updated && (!current || !exact))
              problem = tr(
                  "The document context changed before Character format was confirmed");
            if (accepted) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = m_dirty = true;
              m_validatedHistoryBoundary = true;
              m_dirtyReason = target.value(QStringLiteral("basicMode")).toBool()
                  ? "Engine Character transaction read-back confirms unsaved formatting"
                  : "Native Character dialog read-back confirms unsaved formatting";
              state->error.clear();
              m_error.clear();
              if (!savePending())
                m_lifecycle = Editing;
            } else if (safeUnchanged) {
              m_unconfirmedEdits.remove(intent);
              m_confirmedDirty = wasConfirmedDirty;
              m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
              m_validatedHistoryBoundary = wasValidatedHistory;
              m_dirtyReason = previousDirtyReason;
              state->error = m_error = problem;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              state->blocked = true;
              state->error = m_error = problem.isEmpty()
                  ? tr("Character format could not be confirmed; unsaved state remains protected")
                  : problem;
              m_dirty = true;
              m_ready = false;
              m_recoveryRequired = true;
              m_lifecycle = TimedOut;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            state->intent = state->contextGeneration =
                state->preparationTicket = 0;
            state->targetData.clear();
            state->wasDirty = state->wasConfirmedDirty =
                state->validatedHistoryBoundary = false;
            state->dirtyReason.clear();
            state->preparedTicket = state->preparedContextGeneration = 0;
            state->preparedData.clear();
            emit changed();
            emit characterFormatUpdated(
                epoch, generation, ticket, accepted ? data : QVariantMap(),
                accepted, accepted ? QString() : state->error);
          });
  connect(m_engine, &LibreOfficeEngine::specialCharacterResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &symbols, const QString &fontName,
                 bool inserted, const QString &error) {
            if (epoch != m_epoch || intent != m_pendingSpecialCharacterIntent ||
                generation != m_pendingSpecialCharacterContextGeneration ||
                symbols != m_pendingSpecialCharacterSymbols ||
                fontName != m_pendingSpecialCharacterFontName)
              return;
            const bool valid = error.size() <= 4096 &&
                ((inserted && error.isEmpty()) ||
                 (!inserted && !error.isEmpty()));
            const QString problem = valid
                ? error
                : QStringLiteral("Malformed special-character result");
            m_specialCharacterDeadline->stop();
            m_pendingSpecialCharacterIntent =
                m_pendingSpecialCharacterContextGeneration = 0;
            m_pendingSpecialCharacterSymbols.clear();
            m_pendingSpecialCharacterFontName.clear();
            m_specialCharacterError = m_error = problem;
            m_specialCharacterBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (inserted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit specialCharacterFinished(epoch, generation, symbols, fontName,
                                          inserted && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableOfContentsResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 bool inserted, const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingTableOfContentsIntent ||
                generation != m_pendingTableOfContentsContextGeneration)
              return;
            const bool valid = error.size() <= 4096 &&
                ((inserted && error.isEmpty()) ||
                 (!inserted && !error.isEmpty()));
            const QString problem = valid
                ? error
                : QStringLiteral("Malformed table-of-contents result");
            m_tableOfContentsDeadline->stop();
            m_pendingTableOfContentsIntent =
                m_pendingTableOfContentsContextGeneration = 0;
            m_tableOfContentsError = m_error = problem;
            m_tableOfContentsBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm") ||
                problem.contains("unsupported");
            if (inserted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit tableOfContentsFinished(epoch, generation,
                                         inserted && problem.isEmpty(),
                                         problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableCaptionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 quint64 tableGeneration, const QString &caption,
                 bool inserted, const QString &error) {
            if (epoch != m_epoch || intent != m_pendingTableCaptionIntent ||
                generation != m_pendingTableCaptionContextGeneration ||
                tableGeneration !=
                    m_pendingTableCaptionTableContextGeneration ||
                caption != m_pendingTableCaptionText)
              return;
            const bool valid = error.size() <= 4096 &&
                ((inserted && error.isEmpty()) ||
                 (!inserted && !error.isEmpty()));
            const QString problem = valid
                ? error
                : tr("Malformed table-caption result");
            m_tableCaptionDeadline->stop();
            m_pendingTableCaptionIntent =
                m_pendingTableCaptionContextGeneration =
                    m_pendingTableCaptionTableContextGeneration = 0;
            m_pendingTableCaptionText.clear();
            m_tableCaptionError = m_error = problem;
            m_tableCaptionBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm") ||
                problem.contains("unsupported");
            if (inserted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit tableCaptionFinished(epoch, generation, tableGeneration,
                                      caption,
                                      inserted && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::indexEntryResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &selectedText, bool inserted,
                 const QString &error) {
            auto *state = m_indexEntryState.get();
            if (epoch != m_epoch || intent != state->intent ||
                generation != state->contextGeneration ||
                selectedText != state->selectedText)
              return;
            const bool valid = error.size() <= 4096 &&
                ((inserted && error.isEmpty()) ||
                 (!inserted && !error.isEmpty()));
            const QString problem = valid
                ? error : tr("Malformed Index Entry result");
            state->deadline->stop();
            state->intent = state->contextGeneration = 0;
            state->selectedText.clear();
            state->wasDirty = state->wasConfirmedDirty =
                state->validatedHistoryBoundary = false;
            state->dirtyReason.clear();
            state->error = m_error = problem;
            state->blocked = !valid ||
                problem.contains("timed out") ||
                problem.contains("did not confirm") ||
                problem.contains("unsupported");
            if (inserted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit indexEntryFinished(epoch, generation, selectedText,
                                    inserted && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::imageCaptionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 graphicGeneration,
                 const QString &graphicId, const QString &caption,
                 bool inserted, const QString &error) {
            if (epoch != m_epoch || intent != m_pendingImageCaptionIntent ||
                graphicGeneration !=
                    m_pendingImageCaptionGraphicGeneration ||
                graphicId != m_pendingImageCaptionGraphicId ||
                caption != m_pendingImageCaptionText)
              return;
            const bool valid = error.size() <= 4096 &&
                ((inserted && error.isEmpty()) ||
                 (!inserted && !error.isEmpty()));
            const QString problem = valid
                ? error
                : tr("Malformed image-caption result");
            m_imageCaptionDeadline->stop();
            m_pendingImageCaptionIntent =
                m_pendingImageCaptionGraphicGeneration = 0;
            m_pendingImageCaptionGraphicId.clear();
            m_pendingImageCaptionText.clear();
            m_imageCaptionError = m_error = problem;
            m_imageCaptionBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm") ||
                problem.contains("unsupported");
            if (inserted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit imageCaptionFinished(
                epoch, graphicGeneration, graphicId, caption,
                inserted && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableOfContentsUpdateResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 bool updated, const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingTableOfContentsUpdateIntent ||
                generation !=
                    m_pendingTableOfContentsUpdateContextGeneration)
              return;
            const bool valid = error.size() <= 4096 &&
                ((updated && error.isEmpty()) ||
                 (!updated && !error.isEmpty()));
            const QString rawProblem = valid
                ? error
                : QStringLiteral("Malformed table-of-contents update result");
            const bool blocked = rawProblem.startsWith("Malformed") ||
                rawProblem.contains("timed out") ||
                rawProblem.contains("did not confirm");
            const QString problem = valid
                ? localizedTableOfContentsUpdateError(rawProblem)
                : tr("Malformed table-of-contents update result");
            m_tableOfContentsUpdateDeadline->stop();
            m_pendingTableOfContentsUpdateIntent =
                m_pendingTableOfContentsUpdateContextGeneration = 0;
            m_tableOfContentsUpdateError = m_error = problem;
            m_tableOfContentsUpdateBlocked = blocked;
            if (updated && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit tableOfContentsUpdateFinished(
                epoch, generation, updated && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::fieldsUpdateResult, this,
          [this](quint64 epoch, quint64 intent, bool refreshed,
                 const QString &error) {
            if (epoch != m_epoch || intent != m_pendingFieldsUpdateIntent)
              return;
            const bool valid = error.size() <= 4096 &&
                ((refreshed && error.isEmpty()) ||
                 (!refreshed && !error.isEmpty()));
            const QString rawProblem = valid
                ? error
                : QStringLiteral("Malformed field-update result");
            const QString problem = localizedFieldsUpdateError(rawProblem);
            m_fieldsUpdateDeadline->stop();
            m_pendingFieldsUpdateIntent = 0;
            m_fieldsUpdateError = m_error = problem;
            m_fieldsUpdateBlocked = rawProblem.startsWith("Malformed") ||
                rawProblem.contains("timed out") ||
                rawProblem.contains("unexpectedly") ||
                rawProblem.contains("disappeared");
            if (refreshed && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            }
            emit changed();
            emit fieldsUpdateFinished(epoch,
                                      refreshed && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::currentFieldUpdateResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 generation,
                 bool updated, bool unchanged, const QString &error) {
            if (epoch != m_epoch ||
                !m_currentFieldUpdateState->matches(ticket, generation))
              return;
            const bool valid = error.size() <= 4096 &&
                ((updated != unchanged && error.isEmpty()) ||
                 (!updated && !unchanged && !error.isEmpty()));
            const auto problem = valid
                ? error
                : QStringLiteral("Malformed Writer current-field update result");
            const bool blocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("violated");
            m_currentFieldUpdateState->finish(problem, blocked);
            m_error = problem;
            if (updated && problem.isEmpty())
              invalidate();
            emit changed();
            emit currentFieldUpdateFinished(
                epoch, generation, updated && problem.isEmpty(),
                unchanged && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableOfContentsRemovalResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 bool removed, const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingTableOfContentsRemovalIntent ||
                generation !=
                    m_pendingTableOfContentsRemovalContextGeneration)
              return;
            const bool valid = error.size() <= 4096 &&
                ((removed && error.isEmpty()) ||
                 (!removed && !error.isEmpty()));
            const QString rawProblem = valid
                ? error
                : QStringLiteral("Malformed table-of-contents removal result");
            const bool blocked = rawProblem.startsWith("Malformed") ||
                rawProblem.contains("timed out") ||
                rawProblem.contains("did not confirm");
            const QString problem = valid
                ? localizedTableOfContentsRemovalError(rawProblem)
                : tr("Malformed table-of-contents removal result");
            m_tableOfContentsRemovalDeadline->stop();
            m_pendingTableOfContentsRemovalIntent =
                m_pendingTableOfContentsRemovalContextGeneration = 0;
            m_tableOfContentsRemovalError = m_error = problem;
            m_tableOfContentsRemovalBlocked = blocked;
            if (removed && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit tableOfContentsRemovalFinished(
                epoch, generation, removed && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::tableOfContentsEditResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &title, bool edited, const QString &error) {
            if (epoch != m_epoch ||
                intent != m_pendingTableOfContentsEditIntent ||
                generation != m_pendingTableOfContentsEditContextGeneration ||
                title != m_pendingTableOfContentsEditTitle)
              return;
            const bool valid = error.size() <= 4096 &&
                ((edited && error.isEmpty()) ||
                 (!edited && !error.isEmpty()));
            const QString rawProblem = valid
                ? error
                : QStringLiteral("Malformed table-of-contents edit result");
            const bool blocked = rawProblem.startsWith("Malformed") ||
                rawProblem.contains("timed out") ||
                rawProblem.contains("did not confirm") ||
                rawProblem.contains("unsupported");
            const QString problem = valid
                ? localizedTableOfContentsEditError(rawProblem)
                : tr("Malformed table-of-contents edit result");
            m_tableOfContentsEditDeadline->stop();
            m_pendingTableOfContentsEditIntent =
                m_pendingTableOfContentsEditContextGeneration = 0;
            m_pendingTableOfContentsEditTitle.clear();
            m_tableOfContentsEditError = m_error = problem;
            m_tableOfContentsEditBlocked = blocked;
            if (edited && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
            }
            emit changed();
            emit tableOfContentsEditFinished(
                epoch, generation, title, edited && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::formulaObjectResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 bool inserted, const QString &error) {
            if (epoch != m_epoch || intent != m_pendingFormulaObjectIntent ||
                generation != m_pendingFormulaObjectContextGeneration)
              return;
            const bool valid = error.size() <= 4096 &&
                ((inserted && error.isEmpty()) ||
                 (!inserted && !error.isEmpty()));
            const QString problem = valid
                ? error
                : QStringLiteral("Malformed Formula Object result");
            m_formulaObjectDeadline->stop();
            m_pendingFormulaObjectIntent =
                m_pendingFormulaObjectContextGeneration = 0;
            m_formulaObjectError = m_error = problem;
            m_formulaObjectBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (inserted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              // Pinned Writer reports ModifiedStatus=false for a newly
              // inserted empty Math object, even though its native undo stack
              // grows by exactly one. The bounded history fence is the
              // authoritative mutation evidence for this operation.
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason =
                  "Native Formula Object history confirms unsaved insertion";
              if (!savePending())
                m_lifecycle = Editing;
            }
            emit changed();
            emit formulaObjectFinished(epoch, generation,
                                       inserted && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::referenceInsertionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &target, bool inserted, const QString &error) {
            if (epoch != m_epoch ||
                !m_referenceState->matches(intent, generation, target))
              return;
            m_referenceState->finish(
                error, !inserted &&
                           (error.contains("malformed") ||
                            error.contains("catalogue") ||
                            error.contains("timed out")));
            m_error = error;
            emit changed();
            emit referenceInsertionFinished(epoch, generation, target, inserted,
                                            error);
          });
  connect(m_engine, &LibreOfficeEngine::commentInsertionResult, this,
          [this](quint64 epoch, quint64 intent, quint64 generation,
                 const QString &text, const QString &author, bool inserted,
                 const QString &error) {
            if (epoch != m_epoch || intent != m_pendingCommentIntent ||
                generation != m_pendingCommentContextGeneration ||
                text != m_pendingCommentText ||
                author != m_pendingCommentAuthor)
              return;
            m_commentPending = false;
            m_pendingCommentIntent = m_pendingCommentContextGeneration = 0;
            m_pendingCommentText.clear(); m_pendingCommentAuthor.clear();
            m_commentError = error;
            m_commentBlocked = !inserted &&
                (error.contains("malformed") || error.contains("timed out") ||
                 error.contains("did not confirm"));
            m_error = error;
            emit changed();
            emit commentInsertionFinished(epoch, generation, text, author,
                                          inserted, error);
          });
  connect(m_engine, &LibreOfficeEngine::commentCatalogue, this,
          [this](quint64 epoch, quint64 generation,
                 const QVariantList &comments, const QString &error) {
            if (epoch != m_epoch || !generation ||
                generation <= m_commentCatalogueGeneration)
              return;
            QString validationError;
            const bool valid = error.size() <= 4096 &&
                (error.isEmpty()
                     ? validateCommentCatalogue(comments, m_size,
                                                &validationError)
                     : comments.isEmpty());
            m_comments = valid && error.isEmpty() ? comments : QVariantList();
            m_commentCatalogueGeneration = generation;
            m_commentCatalogueError = valid ? error
                : QStringLiteral("Malformed comment catalogue");
            if (!m_commentCatalogueError.isEmpty()) {
              m_commentNavigationBlocked = true;
            } else if (!m_commentNavigationTicket) {
              m_commentNavigationBlocked = false;
            }
            const bool selectedStillExists = std::any_of(
                m_comments.cbegin(), m_comments.cend(),
                [this](const QVariant &value) {
                  return value.toMap().value("id").toString() ==
                      m_selectedCommentId;
                });
            if (!selectedStillExists) m_selectedCommentId.clear();
            if (m_commentNavigationTicket &&
                generation != m_pendingCommentNavigationGeneration) {
              const auto ticket = m_commentNavigationTicket;
              const auto id = m_pendingCommentNavigationId;
              m_commentNavigationDeadline->stop();
              m_commentNavigationTicket = 0;
              m_pendingCommentNavigationGeneration = 0;
              m_pendingCommentNavigationId.clear();
              m_commentNavigationError = QStringLiteral(
                  "The comment list changed; choose the comment again");
              emit commentNavigationFinished(epoch, ticket, id, {},
                                               m_commentNavigationError);
            }
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::commentNavigationResult, this,
          [this](quint64 epoch, quint64 ticket, const QString &id,
                 quint64 generation, const QRectF &target,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_commentNavigationTicket ||
                id != m_pendingCommentNavigationId)
              return;
            const bool geometryValid =
                validCommentAnchorGeometry(target, m_size);
            const bool valid = error.size() <= 4096 &&
                generation == m_commentCatalogueGeneration &&
                generation == m_pendingCommentNavigationGeneration &&
                (error.isEmpty() ? geometryValid : target.isEmpty());
            const auto problem = valid ? error
                : QStringLiteral("Malformed comment navigation result");
            m_commentNavigationDeadline->stop();
            m_commentNavigationTicket = 0;
            m_pendingCommentNavigationGeneration = 0;
            m_pendingCommentNavigationId.clear();
            m_commentNavigationError = problem;
            m_commentNavigationBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("history unexpectedly");
            if (problem.isEmpty()) m_selectedCommentId = id;
            emit changed();
            if (epoch == m_epoch)
              emit commentNavigationFinished(
                  epoch, ticket, id, problem.isEmpty() ? target : QRectF(),
                  problem);
          });
  connect(m_engine, &LibreOfficeEngine::commentDeletionResult, this,
          [this](quint64 epoch, quint64 intent, const QString &id,
                 quint64 generation, bool deleted, const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_pendingCommentDeletionIntent ||
                generation != m_pendingCommentDeletionGeneration ||
                id != m_pendingCommentDeletionId)
              return;
            const bool valid = error.size() <= 4096 &&
                ((deleted && error.isEmpty()) || (!deleted && !error.isEmpty()));
            const auto problem = valid ? error
                : QStringLiteral("Malformed comment deletion result");
            m_pendingCommentDeletionIntent = 0;
            m_pendingCommentDeletionGeneration = 0;
            m_pendingCommentDeletionId.clear();
            m_commentDeletionError = problem;
            m_commentDeletionBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("did not confirm");
            if (deleted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              if (m_selectedCommentId == id)
                m_selectedCommentId.clear();
            }
            m_error = problem;
            emit changed();
            if (epoch == m_epoch)
              emit commentDeletionFinished(epoch, generation, id,
                                            deleted && problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::redlineCatalogue, this,
          [this](quint64 epoch, quint64 generation,
                 const QVariantList &redlines, const QString &error) {
            if (epoch != m_epoch || !generation ||
                generation <= m_redlineCatalogueGeneration)
              return;
            QString validationError;
            const bool valid = error.size() <= 4096 &&
                (error.isEmpty()
                     ? validateRedlineCatalogue(redlines, m_size,
                                                &validationError)
                     : redlines.isEmpty());
            m_redlines = valid && error.isEmpty() ? redlines : QVariantList();
            m_redlineCatalogueGeneration = generation;
            m_redlineCatalogueError = valid ? error
                : QStringLiteral("Malformed tracked-change catalogue");
            if (!m_redlineCatalogueError.isEmpty()) {
              m_redlineNavigationBlocked = true;
              m_redlineDecisionState->blocked = true;
            } else if (!m_redlineNavigationTicket &&
                       !m_redlineDecisionState->pending()) {
              m_redlineNavigationBlocked = false;
              m_redlineDecisionState->blocked = false;
            }
            const bool selectedStillExists = std::any_of(
                m_redlines.cbegin(), m_redlines.cend(),
                [this](const QVariant &value) {
                  return value.toMap().value("id").toString() ==
                      m_selectedRedlineId;
                });
            if (!selectedStillExists) m_selectedRedlineId.clear();
            if (m_redlineNavigationTicket &&
                generation != m_pendingRedlineNavigationGeneration) {
              const auto ticket = m_redlineNavigationTicket;
              const auto id = m_pendingRedlineNavigationId;
              m_redlineNavigationDeadline->stop();
              m_redlineNavigationTicket = 0;
              m_pendingRedlineNavigationGeneration = 0;
              m_pendingRedlineNavigationId.clear();
              m_redlineNavigationError = QStringLiteral(
                  "The revision list changed; choose the change again");
              emit redlineNavigationFinished(epoch, ticket, id, {},
                                               m_redlineNavigationError);
            }
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::redlineNavigationResult, this,
          [this](quint64 epoch, quint64 ticket, const QString &id,
                 quint64 generation, const QRectF &target,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_redlineNavigationTicket ||
                id != m_pendingRedlineNavigationId)
              return;
            const bool geometryValid = std::isfinite(target.x()) &&
                std::isfinite(target.y()) && std::isfinite(target.width()) &&
                std::isfinite(target.height()) && target.x() >= 0 &&
                target.y() >= 0 && target.width() >= 0 &&
                target.height() > 0 && target.right() <= m_size.width() + 1 &&
                target.bottom() <= m_size.height() + 1;
            const bool valid = error.size() <= 4096 &&
                generation == m_redlineCatalogueGeneration &&
                generation == m_pendingRedlineNavigationGeneration &&
                (error.isEmpty() ? geometryValid : target.isEmpty());
            const auto problem = valid ? error
                : QStringLiteral("Malformed tracked-change navigation result");
            m_redlineNavigationDeadline->stop();
            m_redlineNavigationTicket = 0;
            m_pendingRedlineNavigationGeneration = 0;
            m_pendingRedlineNavigationId.clear();
            m_redlineNavigationError = problem;
            m_redlineNavigationBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("history unexpectedly");
            if (problem.isEmpty()) m_selectedRedlineId = id;
            emit changed();
            if (epoch == m_epoch)
              emit redlineNavigationFinished(
                  epoch, ticket, id, problem.isEmpty() ? target : QRectF(),
                  problem);
          });
  connect(m_engine, &LibreOfficeEngine::redlineDecisionResult, this,
          [this](quint64 epoch, quint64 intent, const QString &id,
                 quint64 generation, RedlineDecisionAction action, bool decided,
                 const QString &error, const QString &nextId,
                 const QRectF &nextTarget) {
            if (epoch != m_epoch ||
                !m_redlineDecisionState->matches(intent, generation, id, action))
              return;
            const bool targetValid = std::isfinite(nextTarget.x()) &&
                std::isfinite(nextTarget.y()) &&
                std::isfinite(nextTarget.width()) &&
                std::isfinite(nextTarget.height()) && nextTarget.x() >= 0 &&
                nextTarget.y() >= 0 && nextTarget.width() >= 0 &&
                nextTarget.height() > 0 &&
                nextTarget.right() <= m_size.width() + 1 &&
                nextTarget.bottom() <= m_size.height() + 1;
            const bool nextExists = std::any_of(
                m_redlines.cbegin(), m_redlines.cend(),
                [&](const QVariant &value) {
                  return value.toMap().value("id").toString() == nextId;
                });
            const bool moveToNext = m_redlineDecisionState->moveToNext;
            const bool navigationValid = !decided
                ? nextId.isEmpty() && nextTarget.isEmpty()
                : moveToNext
                    ? (m_redlines.isEmpty()
                          ? nextId.isEmpty() && nextTarget.isEmpty()
                          : !redlineIdentityError(nextId).size() && nextExists &&
                                targetValid)
                    : nextId.isEmpty() && nextTarget.isEmpty();
            const bool valid = error.size() <= 4096 && navigationValid &&
                ((decided && error.isEmpty()) || (!decided && !error.isEmpty()));
            const auto rawProblem = valid ? error
                : QStringLiteral("Malformed tracked-change decision result");
            const auto problem = action == RedlineDecisionAction::Reinstate
                ? localizedRedlineDecisionError(rawProblem)
                : rawProblem;
            const bool blocked = rawProblem.startsWith("Malformed") ||
                rawProblem.contains("timed out") ||
                rawProblem.contains("did not confirm");
            m_redlineDecisionState->finish(problem, blocked);
            if (decided && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              if (action == RedlineDecisionAction::Reinstate)
                invalidate();
              if (moveToNext)
                m_selectedRedlineId = nextId;
              else if (m_selectedRedlineId == id)
                m_selectedRedlineId.clear();
            }
            m_error = problem;
            emit changed();
            if (epoch == m_epoch) {
              if (action == RedlineDecisionAction::Reinstate)
                emit redlineReinstateFinished(
                    epoch, generation, id, decided && problem.isEmpty(),
                    problem);
              else
                emit redlineDecisionFinished(
                    epoch, generation, id,
                    action == RedlineDecisionAction::Accept,
                    decided && problem.isEmpty(), problem, nextId,
                    nextTarget);
            }
          });
  connect(m_engine, &LibreOfficeEngine::trackedChangesVisibilityResult, this,
          [this](quint64 epoch, quint64 ticket, bool visible,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_trackedChangesVisibilityTicket ||
                visible != m_trackedChangesVisibilityTarget)
              return;
            const bool valid = error.size() <= 4096 &&
                ((error.isEmpty() && m_ready) || !error.isEmpty());
            const auto problem = valid ? error
                : QStringLiteral(
                      "Malformed tracked-change visibility result");
            m_trackedChangesVisibilityDeadline->stop();
            m_trackedChangesVisibilityTicket = 0;
            m_trackedChangesVisibilityTarget = false;
            m_trackedChangesVisibilityError = problem;
            m_trackedChangesVisibilityBlocked =
                problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("unexpectedly");
            if (problem.isEmpty()) {
              // Core 25.8 changes rendered redline visibility without a tile
              // invalidation callback. The worker has already confirmed the
              // native state, catalogue and history invariants.
              m_trackedChangesVisibilityKnown = true;
              m_trackedChangesVisible = visible;
              invalidate();
            }
            m_error = problem;
            emit changed();
            emit trackedChangesVisibilityFinished(epoch, ticket, visible,
                                                   problem);
          });
  connect(m_engine, &LibreOfficeEngine::formattingMarksResult, this,
          [this](quint64 epoch, quint64 ticket, bool visible,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_formattingMarksTicket ||
                visible != m_formattingMarksTarget)
              return;
            const bool valid = error.size() <= 4096 &&
                ((error.isEmpty() && m_ready) || !error.isEmpty());
            const auto problem = valid ? error
                : QStringLiteral("Malformed formatting-marks result");
            m_formattingMarksDeadline->stop();
            m_formattingMarksTicket = 0;
            m_formattingMarksTarget = false;
            m_formattingMarksError = problem;
            m_formattingMarksBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("unexpectedly");
            if (problem.isEmpty()) {
              // Core 25.8 updates its tile output without an invalidation
              // callback. The worker has confirmed native state and history.
              m_formattingMarksKnown = true;
              m_formattingMarksVisible = visible;
              invalidate();
            }
            m_error = problem;
            emit changed();
            emit formattingMarksFinished(epoch, ticket, visible, problem);
          });
  connect(m_engine, &LibreOfficeEngine::viewLayoutResult, this,
          [this](quint64 epoch, quint64 ticket, const QString &mode,
                 const QSize &documentSize, const QString &error) {
            if (epoch != m_epoch ||
                !m_viewLayoutState->matches(ticket, mode))
              return;
            const auto localize = [this](const QString &message) {
              if (message.isEmpty())
                return QString();
              if (message == QStringLiteral(
                      "The document changed before the page view layout was applied"))
                return tr("The document changed before the page view layout was applied");
              if (message == QStringLiteral(
                      "Page view layout requires the current Writer view"))
                return tr("Page view layout requires the current Writer view");
              if (message == QStringLiteral(
                      "Page view layout requires observable document history"))
                return tr("Page view layout requires observable document history");
              if (message == QStringLiteral(
                      "Page view layout mode is unavailable"))
                return tr("Page view layout mode is unavailable");
              if (message == QStringLiteral(
                      "LibreOffice returned a malformed page view layout receipt"))
                return tr("LibreOffice returned a malformed page view layout receipt");
              if (message == QStringLiteral(
                      "Page view layout changed history or lost its native confirmation"))
                return tr("Page view layout changed history or lost its native confirmation");
              if (message == QStringLiteral(
                      "LibreOffice did not expose the requested page view geometry"))
                return tr("LibreOffice did not expose the requested page view geometry");
              if (message == QStringLiteral(
                      "Page view layout update timed out; reopen before retrying"))
                return tr("Page view layout update timed out; reopen before retrying");
              return message;
            };
            const bool validSize = documentSize.width() > 0 &&
                documentSize.height() > 0 &&
                documentSize.width() <= 1000000000 &&
                documentSize.height() <= 1000000000;
            const bool valid = error.size() <= 4096 &&
                ((!error.isEmpty() && documentSize.isEmpty()) ||
                 (error.isEmpty() && validSize && m_ready));
            const auto problem = valid ? localize(error)
                : tr("Malformed page view layout result");
            const bool quarantine = !valid ||
                error.contains("timed out", Qt::CaseInsensitive) ||
                error.contains("malformed", Qt::CaseInsensitive) ||
                error.contains("lost its native confirmation",
                               Qt::CaseInsensitive);
            m_viewLayoutState->finish(mode, problem, quarantine);
            if (problem.isEmpty()) {
              m_size = documentSize;
              invalidate();
            }
            m_error = problem;
            emit changed();
            emit viewLayoutFinished(epoch, ticket, mode,
                                    problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::selectionModeResult, this,
          [this](quint64 epoch, quint64 ticket, int mode,
                 const QString &error) {
            if (epoch != m_epoch ||
                !m_selectionModeState->matches(ticket, mode))
              return;
            const auto localize = [this](const QString &message) {
              if (message.isEmpty())
                return QString();
              if (message == QStringLiteral(
                      "The document changed before the selection mode was applied"))
                return tr("The document changed before the selection mode was applied");
              if (message == QStringLiteral(
                      "Selection mode requires the current Writer view state"))
                return tr("Selection mode requires the current Writer view state");
              if (message == QStringLiteral(
                      "Selection mode requires observable document history"))
                return tr("Selection mode requires observable document history");
              if (message == QStringLiteral(
                      "LibreOffice returned a malformed selection mode state"))
                return tr("LibreOffice returned a malformed selection mode state");
              if (message == QStringLiteral(
                      "LibreOffice returned a malformed selection mode receipt"))
                return tr("LibreOffice returned a malformed selection mode receipt");
              if (message == QStringLiteral(
                      "Selection mode changed history or lost its native confirmation"))
                return tr("Selection mode changed history or lost its native confirmation");
              if (message == QStringLiteral(
                      "Selection mode update timed out; reopen before retrying"))
                return tr("Selection mode update timed out; reopen before retrying");
              return message;
            };
            const bool valid = error.size() <= 4096 &&
                ((!error.isEmpty() && mode >= 0 && mode <= 3) ||
                 (error.isEmpty() && m_ready && mode >= 0 && mode <= 3 &&
                  m_selectionModeState->known &&
                  m_selectionModeState->mode == mode));
            const auto problem = valid ? localize(error)
                : tr("Malformed selection mode result");
            const bool quarantine = !valid ||
                error.contains("timed out", Qt::CaseInsensitive) ||
                error.contains("malformed", Qt::CaseInsensitive) ||
                error.contains("lost its native confirmation",
                               Qt::CaseInsensitive);
            m_selectionModeState->finish(mode, problem, quarantine);
            m_error = problem;
            emit changed();
            emit selectionModeFinished(epoch, ticket, mode,
                                       problem.isEmpty(), problem);
          });
  connect(m_engine, &LibreOfficeEngine::spellOnlineResult, this,
          [this](quint64 epoch, quint64 ticket, bool enabled,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_spellcheckTicket ||
                enabled != m_spellcheckTarget)
              return;
            const bool valid = error.size() <= 4096 &&
                ((error.isEmpty() && m_ready) || !error.isEmpty());
            const auto problem = valid
                ? error
                : QStringLiteral("Malformed automatic spellcheck result");
            m_spellcheckDeadline->stop();
            m_spellcheckTicket = 0;
            m_spellcheckTarget = false;
            m_spellcheckError = problem;
            m_spellcheckBlocked = problem.startsWith("Malformed") ||
                problem.contains("timed out") ||
                problem.contains("unexpectedly");
            if (problem.isEmpty()) {
              m_spellcheckKnown = true;
              m_spellcheckEnabled = enabled;
              invalidate();
            }
            m_error = problem;
            emit changed();
            emit spellcheckFinished(epoch, ticket, enabled, problem);
          });
  connect(m_engine, &LibreOfficeEngine::onlineAutoFormatResult, this,
          [this](quint64 epoch, quint64 ticket, bool enabled,
                 const QString &error) {
            if (epoch != m_epoch ||
                !m_onlineAutoFormatState->matches(ticket, enabled))
              return;
            const auto localize = [](const QString &message) {
              if (message == QStringLiteral(
                      "The document changed before automatic formatting while typing was applied"))
                return tr("The document changed before automatic formatting while typing was applied");
              if (message == QStringLiteral(
                      "Automatic formatting while typing requires an editable Writer text view"))
                return tr("Automatic formatting while typing requires an editable Writer text view");
              if (message == QStringLiteral(
                      "Automatic formatting while typing requires observable document history"))
                return tr("Automatic formatting while typing requires observable document history");
              if (message == QStringLiteral(
                      "LibreOffice returned a malformed automatic formatting state"))
                return tr("LibreOffice returned a malformed automatic formatting state");
              if (message == QStringLiteral(
                      "LibreOffice returned a malformed automatic formatting receipt"))
                return tr("LibreOffice returned a malformed automatic formatting receipt");
              if (message == QStringLiteral(
                      "Automatic formatting while typing changed history or lost its native confirmation"))
                return tr("Automatic formatting while typing changed history or lost its native confirmation");
              if (message == QStringLiteral(
                      "Automatic formatting while typing timed out; reopen before retrying"))
                return tr("Automatic formatting while typing timed out; reopen before retrying");
              return message;
            };
            const bool valid = error.size() <= 4096 &&
                ((!error.isEmpty()) ||
                 (m_ready && m_onlineAutoFormatState->known &&
                  m_onlineAutoFormatState->enabled == enabled));
            const auto problem = valid ? localize(error)
                : tr("Malformed automatic formatting result");
            const bool quarantine = !valid ||
                error.contains("timed out", Qt::CaseInsensitive) ||
                error.contains("malformed", Qt::CaseInsensitive) ||
                error.contains("changed history or lost its native confirmation",
                               Qt::CaseInsensitive);
            m_onlineAutoFormatState->finish(enabled, problem, quarantine);
            m_error = problem;
            emit changed();
            emit onlineAutoFormatFinished(epoch, ticket, enabled, problem);
          });
  connect(m_engine, &LibreOfficeEngine::formatPaintbrushStateResult, this,
          [this](quint64 epoch, quint64 ticket, bool active,
                 const QString &error) {
            if (epoch != m_epoch || !ticket ||
                ticket != m_formatPaintbrushTicket ||
                active != m_formatPaintbrushTarget)
              return;
            const bool valid = error.size() <= 4096 &&
                ((error.isEmpty() && m_ready) || !error.isEmpty());
            const auto problem = valid
                ? localizedFormatPaintbrushError(error)
                : tr("Malformed Clone Formatting state result");
            const bool blocked = !valid || error.contains("timed out") ||
                error.contains("unexpectedly");
            m_formatPaintbrushDeadline->stop();
            m_formatPaintbrushTicket = 0;
            m_formatPaintbrushTarget = false;
            m_formatPaintbrushError = problem;
            m_formatPaintbrushBlocked = blocked;
            if (problem.isEmpty()) {
              m_formatPaintbrushKnown = true;
              m_formatPaintbrushActive = active;
            }
            m_error = problem;
            emit changed();
            emit formatPaintbrushStateFinished(epoch, ticket, active,
                                                problem);
          });
  connect(m_engine, &LibreOfficeEngine::formatPaintbrushApplyResult, this,
          [this](quint64 epoch, quint64 intent, bool applied,
                 bool unchanged, const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_formatPaintbrushMouseIntent)
              return;
            const bool valid = error.size() <= 4096 &&
                ((applied && !unchanged && error.isEmpty()) ||
                 (!applied && unchanged && !error.isEmpty()) ||
                 (!applied && !unchanged && !error.isEmpty()));
            const auto problem = valid
                ? localizedFormatPaintbrushError(error)
                : tr("Malformed Clone Formatting apply result");
            m_formatPaintbrushMouseIntent = 0;
            if (applied && valid) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_formatPaintbrushError.clear();
              m_error.clear();
            } else if (unchanged && valid) {
              m_unconfirmedEdits.remove(intent);
              m_formatPaintbrushError = m_error = problem;
              m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
              if (m_unconfirmedEdits.isEmpty())
                m_visualEditPending = false;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            } else {
              // An inconclusive native boundary deliberately retains the
              // edit intent so save/close cannot lose a possible mutation.
              m_formatPaintbrushBlocked = true;
              m_formatPaintbrushError = m_error = problem;
            }
            emit changed();
            emit formatPaintbrushApplyFinished(epoch, applied && valid,
                                                problem);
          });
  connect(m_engine, &LibreOfficeEngine::editUnchanged, this,
          [this](quint64 epoch, quint64 intent, const QString &reason) {
            const bool bookmarkDeletionIntent =
                intent && intent == m_bookmarkState->deletionIntent;
            const bool tableToTextIntent =
                intent && intent == m_pendingTableToTextIntent;
            const bool splitTableIntent =
                intent && intent == m_tableSplitState->intent;
            const bool tableDistributeRowsIntent =
                intent && intent == m_tableDistributeRowsState->intent;
            const bool imageArrangeIntent =
                intent && intent == m_imageArrangeState->intent;
            const bool imageAlignIntent =
                intent && intent == m_imageAlignState->intent;
            const bool listStructureIntent =
                intent && intent == m_listStructureState->intent;
            const bool textToTableIntent =
                intent && intent == m_pendingTextToTableIntent;
            const bool sortIntent =
                intent && intent == m_pendingSortIntent;
            if (epoch != m_epoch ||
                intent == m_bookmarkState->quarantinedDeletionIntent ||
                intent == m_quarantinedTableToTextIntent ||
                m_tableSplitState->isQuarantined(intent) ||
                m_tableDistributeRowsState->isQuarantined(intent) ||
                m_imageArrangeState->isQuarantined(intent) ||
                m_imageAlignState->isQuarantined(intent) ||
                m_listStructureState->isQuarantined(intent) ||
                intent == m_quarantinedTextToTableIntent ||
                intent == m_quarantinedSortIntent)
              return;
            // Table to Text has a paired typed result that proves whether
            // native dispatch began. Keep its edit guard until that result;
            // the generic no-op notification alone cannot restore history.
            if (tableToTextIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_pendingTableToTextNoMutationObserved = true;
            } else if (splitTableIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_tableSplitState->noMutationObserved = true;
            } else if (tableDistributeRowsIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_tableDistributeRowsState->noMutationObserved = true;
            } else if (imageArrangeIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_imageArrangeState->noMutationObserved = true;
            } else if (imageAlignIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_imageAlignState->noMutationObserved = true;
            } else if (listStructureIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_listStructureState->noMutationObserved = true;
            } else if (textToTableIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_pendingTextToTableNoMutationObserved = true;
            } else if (sortIntent) {
              if (!m_unconfirmedEdits.contains(intent))
                return;
              m_pendingSortNoMutationObserved = true;
            } else if (!m_unconfirmedEdits.remove(intent))
              return;
            const QString displayReason =
                bookmarkDeletionIntent
                ? localizedBookmarkDeletionError(reason)
                : intent == m_pendingTableOfContentsUpdateIntent
                ? localizedTableOfContentsUpdateError(reason)
                : intent == m_pendingFieldsUpdateIntent
                ? localizedFieldsUpdateError(reason)
                : intent == m_pendingTableOfContentsRemovalIntent
                ? localizedTableOfContentsRemovalError(reason)
                : intent == m_pendingTableOfContentsEditIntent
                ? localizedTableOfContentsEditError(reason)
                : intent == m_sectionState->renameIntent
                ? localizedSectionRenameError(reason)
                : intent == m_sectionState->removalIntent
                ? localizedSectionRemovalError(reason)
                : intent == m_sectionState->insertionIntent
                ? localizedSectionError(reason)
                : reason;
            if (intent == m_pendingPageBreakIntent) { m_pageBreakPending = false; m_pendingPageBreakIntent = 0; m_error = reason; }
            if (intent == m_pendingNoteIntent) {
              const bool plainTextContentControl =
                  m_pendingNoteCommand ==
                  ".uno:InsertPlainTextContentControl";
              const auto generation = m_pendingNoteContextGeneration;
              m_notePending = false;
              m_pendingNoteIntent = m_pendingNoteContextGeneration = 0;
              m_pendingNoteCommand.clear();
              m_error = reason;
              if (plainTextContentControl)
                emit plainTextContentControlFinished(
                    m_epoch, generation, false, reason);
            }
            if (intent == m_bookmarkState->insertionIntent)
              m_bookmarkState->insertionError = m_error = reason;
            if (bookmarkDeletionIntent)
              m_bookmarkState->deletionError = m_error = displayReason;
            if (intent == m_sectionState->insertionIntent)
              m_sectionState->insertionError = m_error = displayReason;
            if (intent == m_sectionState->renameIntent)
              m_sectionState->renameError = m_error = displayReason;
            if (intent == m_sectionState->removalIntent)
              m_sectionState->removalError = m_error = displayReason;
            if (intent == m_hyperlinkState->insertionIntent)
              m_hyperlinkState->insertionError = m_error = reason;
            if (intent == m_referenceState->intent)
              m_referenceState->error = m_error = reason;
            if (intent == m_pendingCommentIntent)
              m_commentError = m_error = reason;
            if (intent == m_pendingCommentDeletionIntent)
              m_commentDeletionError = m_error = reason;
            if (intent == m_redlineDecisionState->intent) {
              m_redlineDecisionState->error = m_error =
                  m_redlineDecisionState->action ==
                          RedlineDecisionAction::Reinstate
                      ? localizedRedlineDecisionError(reason)
                      : reason;
            }
            if (intent == m_pendingParagraphStyleIntent)
              m_paragraphStyleUpdateError = m_error = reason;
            if (intent == m_pendingParagraphStyleCreationIntent)
              m_paragraphStyleCreationError = m_error = reason;
            if (intent == m_pendingParagraphStyleDeletionIntent)
              m_paragraphStyleDeletionError = m_error = reason;
            if (intent == m_literalReplaceIntent)
              m_literalReplaceError = m_error = reason;
            if (intent == m_pendingTableOfContentsUpdateIntent)
              m_tableOfContentsUpdateError = m_error = displayReason;
            if (intent == m_pendingFieldsUpdateIntent)
              m_fieldsUpdateError = m_error = displayReason;
            if (intent == m_pendingTableOfContentsRemovalIntent)
              m_tableOfContentsRemovalError = m_error = displayReason;
            if (intent == m_pendingTableOfContentsEditIntent)
              m_tableOfContentsEditError = m_error = displayReason;
            if (intent == m_pendingTableCaptionIntent)
              m_tableCaptionError = m_error = displayReason;
            if (intent == m_pendingImageCaptionIntent)
              m_imageCaptionError = m_error = displayReason;
            if (tableToTextIntent)
              m_tableToTextError = m_error = reason;
            if (textToTableIntent)
              m_textToTableError = m_error = reason;
            if (sortIntent)
              m_sortError = m_error = localizedSortError(reason);
            // Only remove a guard for an operation the native worker proved
            // never mutated. Other pending edits and confirmed Core changes
            // remain protected, regardless of acknowledgment order.
            if (bookmarkDeletionIntent) {
              m_confirmedDirty =
                  m_bookmarkState->deletionWasConfirmedDirty;
              m_validatedHistoryBoundary =
                  m_bookmarkState->deletionValidatedHistoryBoundary;
              m_dirty = m_bookmarkState->deletionWasDirty ||
                  !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = m_bookmarkState->deletionDirtyReason;
            } else if (tableToTextIntent) {
              // The paired result owns exact snapshot restoration. Until it
              // arrives, retain the dirty intent and its recovery protection.
            } else if (splitTableIntent) {
              // The paired Split Table result owns exact snapshot restoration.
            } else if (tableDistributeRowsIntent) {
              // The paired Distribute Rows Evenly result owns exact snapshot restoration.
            } else if (textToTableIntent) {
              // The paired result owns exact snapshot restoration. Until it
              // arrives, retain the dirty intent and its recovery protection.
            } else if (sortIntent) {
              // The paired Sort result owns exact snapshot restoration.
            } else if (imageArrangeIntent) {
              // The paired ImageArrange result owns exact snapshot restoration.
            } else if (imageAlignIntent) {
              // The paired ImageAlign result owns exact snapshot restoration.
            } else {
              m_dirtyReason = displayReason;
              m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            if (!savePending())
              m_lifecycle = m_dirty ? Editing : DocumentOpen;
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::pasteResult, this,
          [this](quint64 epoch, quint64 intent, bool accepted,
                 const QString &error, bool unconfirmed) {
            if (epoch != m_epoch || !intent ||
                !m_unconfirmedEdits.contains(intent))
              return;
            if (unconfirmed) {
              m_error = tr("Writer could not confirm the image paste. Unsaved changes are still protected.");
              emit changed();
              return;
            }
            m_unconfirmedEdits.remove(intent);
            if (accepted) {
              // The established text acknowledgement and verified image
              // history let a following Undo trust native ModifiedStatus=false.
              m_validatedHistoryBoundary = true;
              m_error.clear();
            } else {
              m_error = error == "image-paste-context"
                  ? tr("Place the text cursor in the body of a writable document before pasting an image.")
                  : error == "image-paste-data"
                      ? tr("The clipboard did not provide a valid PNG within 2 MiB.")
                      : error;
              m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
              m_dirtyReason = m_error;
              if (!savePending())
                m_lifecycle = m_dirty ? Editing : DocumentOpen;
            }
            if (m_unconfirmedEdits.isEmpty())
              m_visualEditPending = false;
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::selectionReady, this,
          [this](quint64 e, const QString &text) {
            if (e == m_epoch)
              emit selectionReady(text);
          });
  connect(m_engine, &LibreOfficeEngine::navigationKeyHandled, this,
          [this](quint64 epoch, quint64 ticket) {
            if (m_ready && epoch == m_epoch && ticket) emit navigationKeyHandled(epoch, ticket);
          });
  connect(m_engine, &LibreOfficeEngine::clipboardReady, this,
          [this](quint64 e, const QByteArray &plain, const QByteArray &html) {
            if (e != m_epoch)
              return;
            auto *mime = new QMimeData;
            mime->setText(QString::fromUtf8(plain));
            mime->setHtml(QString::fromUtf8(html));
            QGuiApplication::clipboard()->setMimeData(mime);
          });
  connect(m_engine, &LibreOfficeEngine::imageClipboardReady, this,
          [this](quint64 epoch, quint64 ticket, const QByteArray &png) {
            if (epoch != m_epoch)
              return;
            const auto id = m_writerGraphicId;
            const auto generation = m_graphicGeneration;
            const auto action = m_imageClipboardState.consume(ticket, id, generation);
            if (!action || !imageCopyAvailable())
              return;
            const bool cut = *action == ImageClipboardState::Action::Cut;
            if (png.isEmpty() || png.size() > imageClipboardPngLimit) {
              m_error = cut ? tr("The image was not cut because it could not be copied.")
                            : tr("The selected image could not be copied.");
              emit changed();
              return;
            }
            auto *mime = new QMimeData;
            mime->setData("image/png", png);
            auto *clipboard = QGuiApplication::clipboard();
            clipboard->setMimeData(mime);
            if (!cut || epoch != m_epoch)
              return;
            const bool published = clipboard->mimeData() == mime && clipboard->ownsClipboard();
            if (epoch != m_epoch)
              return;
            if (!published || generation != m_graphicGeneration ||
                id != m_writerGraphicId || !imageCopyAvailable()) {
              m_error = tr("The image was not cut because the clipboard or image selection changed.");
              emit changed();
              return;
            }
            invalidateFindMatch();
            invalidateBookmarkNavigationSelection();
            invalidateGraphicContext();
            const auto intent = markEdited();
            if (epoch == m_epoch)
              QMetaObject::invokeMethod(m_engine, [this, id, generation, epoch, intent] {
                m_engine->cutImage(id, generation, epoch, intent);
              });
          });
  connect(m_engine, &LibreOfficeEngine::imageCutResult, this,
          [this](quint64 epoch, quint64 intent, bool cut, bool unconfirmed) {
            if (epoch != m_epoch || !intent || !m_unconfirmedEdits.contains(intent))
              return;
            if (unconfirmed) {
              m_error = tr("Writer could not confirm the image cut. Unsaved changes are still protected.");
            } else {
              m_unconfirmedEdits.remove(intent);
              if (cut) {
                m_validatedHistoryBoundary = true;
                m_error.clear();
              } else {
                m_error = tr("The image was copied. The current selection could not be cut.");
                m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
                m_dirtyReason = m_error;
                if (m_unconfirmedEdits.isEmpty())
                  m_visualEditPending = false;
                if (!savePending())
                  m_lifecycle = m_dirty ? Editing : DocumentOpen;
              }
            }
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::saved, this,
          [this](quint64 e, quint64 request, bool ok) {
            if (e != m_epoch || request != m_saveRequest || !m_ready)
              return; // Late/stale confirmations cannot clear newer edits.
            m_saveRequest = 0;
            if (ok) {
              m_error.clear();
              m_path = m_savePath;
              m_title = QFileInfo(m_path).fileName();
              if (m_editGeneration == m_saveGeneration) {
                const bool keepValidatedHistory =
                    m_validatedHistoryBoundary && m_unconfirmedEdits.isEmpty();
                m_dirty = m_confirmedDirty = false;
                m_unconfirmedEdits.clear();
                // Save changes the clean baseline but does not erase Core's
                // Undo/Redo stack. Preserve an already validated typed
                // history boundary; generic/unresolved edits clear it in
                // markEdited() before reaching this acknowledgement.
                m_validatedHistoryBoundary = keepValidatedHistory;
                m_dirtyReason.clear();
              }
            } else {
              m_error = "Save failed; unsaved changes remain in the helper";
            }
            m_lifecycle = m_dirty ? Editing : DocumentOpen;
            emit changed();
            emit saved(ok);
          });
  connect(m_engine, &LibreOfficeEngine::exportedPdf, this,
          [this](quint64 e, quint64 request, bool ok) {
            if (e != m_epoch || !request || request != m_exportRequest ||
                m_exportKind != PortableExportKind::Pdf || !m_ready)
              return;
            const auto target = QUrl::fromLocalFile(m_exportPath);
            const bool viewPdf = m_exportViewPdf;
            m_exportRequest = 0;
            m_exportKind = PortableExportKind::None;
            m_exportViewPdf = false;
            if (ok) {
              m_error.clear();
              if (viewPdf) {
                const QFileInfo file(target.toLocalFile());
                // This belongs to the host UI and to the confirmed export.
                // Consume the opt-in before notifying reentrant observers.
                if (!target.authority().isEmpty() || !file.isAbsolute() ||
                    !file.isFile() || file.isSymLink() ||
                    !QDesktopServices::openUrl(target))
                  m_error = tr("The PDF was exported, but it could not be opened in the default viewer.");
              }
            } else {
              m_error = tr(
                  "PDF export failed; output file state may be incomplete");
            }
            // Do not change editable URL/title, dirty/edit generation or save ack.
            emit changed();
            emit exportedPdf(ok, target);
          });
  connect(m_engine, &LibreOfficeEngine::exportedEpub, this,
          [this](quint64 e, quint64 request, bool ok) {
            if (e != m_epoch || !request || request != m_exportRequest ||
                m_exportKind != PortableExportKind::Epub || !m_ready)
              return;
            const auto target = QUrl::fromLocalFile(m_exportPath);
            m_exportRequest = 0;
            m_exportKind = PortableExportKind::None;
            if (ok)
              m_error.clear();
            else
              m_error = tr(
                  "EPUB export failed; output file state may be incomplete");
            // Export never changes editable identity, dirty/edit generation,
            // native history or the Save acknowledgement owner.
            emit changed();
            emit exportedEpub(ok, target);
          });
  connect(m_engine, &LibreOfficeEngine::exportedHtml, this,
          [this](quint64 e, quint64 request, bool ok) {
            if (e != m_epoch || !request || request != m_exportRequest ||
                m_exportKind != PortableExportKind::Html || !m_ready)
              return;
            const auto target = QUrl::fromLocalFile(m_exportPath);
            m_exportRequest = 0;
            m_exportKind = PortableExportKind::None;
            if (ok) {
              m_error.clear();
              if (m_dirty) {
                // Writer's HTML filter changes Core's modified baseline when
                // storeToURL runs on an already-dirty document. A later Redo
                // can otherwise report ModifiedStatus=false even though it
                // restored unsaved content. Keep history usable, but stop
                // trusting false-clean callbacks until a real Save creates a
                // new editable-document baseline.
                m_validatedHistoryBoundary = false;
                m_dirtyReason = tr(
                    "HTML export changed the native modified baseline; Save is required to confirm a clean document");
              }
            } else
              m_error = tr(
                  "HTML export failed; output file state may be incomplete");
            emit changed();
            emit exportedHtml(ok, target);
          });
  connect(m_engine, &LibreOfficeEngine::savedCopy, this,
          [this](quint64 e, quint64 request, bool ok) {
            if (e != m_epoch || !request || request != m_copyRequest ||
                !m_ready)
              return;
            const auto target = QUrl::fromLocalFile(m_copyPath);
            m_copyRequest = 0;
            m_copyOutputStateUnknown = !ok;
            if (ok)
              m_error.clear();
            else
              m_error = tr(
                  "Save a Copy failed; output file state may be incomplete");
            // A stored copy never acknowledges edits or changes the editable
            // document identity, lifecycle, or native history boundary.
            emit changed();
            emit savedCopy(ok, target);
          });
  connect(m_engine, &LibreOfficeEngine::closed, this, [this](quint64 e) {
    if (e == m_epoch && m_lifecycle == Closing) {
      m_lifecycle = Ready;
      emit changed();
    }
  });
  connect(m_engine, &LibreOfficeEngine::textContext, this,
          [this](quint64 e, const QByteArray &paragraph, int cursor) {
            if (e != m_epoch)
              return;
            const auto object = QJsonDocument::fromJson(paragraph).object();
            const auto content = object.value("content").toString();
            if (object.contains("content") && content != m_contextText)
              invalidate();
            const bool wasAvailable = imageInsertionAvailable();
            const bool wasFindAvailable = findAvailable();
            const bool hadDocumentSearchContext = documentSearchContextAvailable();
            const bool wasPageAvailable = pageNavigationAvailable();
            const bool wasLiteralReplaceAvailable = literalReplaceAvailable();
            const bool wasScopedReplaceAvailable = literalScopedReplaceAvailable();
            const bool wasScopedFindAllAvailable = literalScopedFindAllAvailable();
            const bool wasTableSelectionAvailable = tableSelectionAvailable();
            const bool wasTextToTableAvailable = textToTableAvailable();
            const bool wasTextSortAvailable = textSortAvailable();
            const bool wasTableSortAvailable = tableSortAvailable();
            const auto previousGeneration = m_textContextGeneration;
            const bool couldGrow = increaseFontSizeAvailable();
            const bool couldShrink = decreaseFontSizeAvailable();
            const bool wasTableDistributeRowsAvailable =
                tableDistributeRowsAvailable();
            const bool wasPlainTextContentControlAvailable =
                plainTextContentControlAvailable();
            const auto previousText = m_contextText;
            const int previousCursor = m_contextCursor;
            const int previousAnchor = m_contextAnchor;
            const bool previousValid = m_contextValid;
            const bool previousSelection = m_selectionValid;
            const bool previousCollapsed = m_contextNoSelection;
            const bool previousNativeTextSelection =
                m_nativeTextSelectionActive;
            const quint64 previousTableGeneration = m_tableContextGeneration;
            const bool previousTableMultiRowSelected =
                m_tableDistributeRowsState->multiRowSelected;
            const bool previousCurrentFieldUpdateAvailable =
                currentFieldUpdateAvailable();
            const bool previousCurrentFieldObserved =
                m_currentFieldUpdateState->observedAvailable &&
                m_currentFieldUpdateState->observedGeneration ==
                    m_textContextGeneration;
            m_contextText = content;
            m_contextCursor = cursor;
            bool startOk = false, endOk = false;
            const auto start =
                object.value("start").toVariant().toInt(&startOk);
            const auto end = object.value("end").toVariant().toInt(&endOk);
            bool selectionKindOk = false;
            const int selectionKind = object.value("nativeSelectionType").toVariant().toInt(&selectionKindOk);
            m_nativeTextSelectionActive = selectionKindOk &&
                selectionKind == LOK_SELTYPE_TEXT;
            // boost property_tree serializes numeric values as JSON strings.
            // start carries the anchor and end the caret, including backwards
            // selection.
            m_selectionValid = startOk && endOk && start >= 0 && end >= 0 &&
                               start <= m_contextText.size() &&
                               end <= m_contextText.size() && end == cursor && selectionKindOk &&
                               (selectionKind == LOK_SELTYPE_NONE ||
                                (selectionKind == LOK_SELTYPE_TEXT && start != end));
            m_contextNoSelection = selectionKindOk && selectionKind == LOK_SELTYPE_NONE && startOk && endOk &&
                ((start == -1 && end == -1) || (start == cursor && end == cursor));
            m_contextAnchor = m_selectionValid ? start : cursor;
            m_contextValid = object.contains("content") && cursor >= 0 &&
                             cursor <= m_contextText.size() &&
                             m_contextAnchor >= 0 &&
                             m_contextAnchor <= m_contextText.size();
            const bool currentFieldObserved =
                object.value("currentFieldUpdateAvailable").isBool();
            // A caret-only observation can start a whole-document Find, but
            // provides no paragraph or selection for an editing operation.
            m_searchCaretAvailable = object.value("searchCaretAvailable").toBool() &&
                !object.contains("content") && cursor == -1;
            bool generationOk = false, rowOk = false, columnOk = false;
            bool rowsOk = false, columnsOk = false;
            const auto generation = object.value("tableContextGeneration")
                                        .toVariant().toULongLong(&generationOk);
            const int tableRow = object.value("tableRow").toVariant().toInt(&rowOk);
            const int tableColumn = object.value("tableColumn").toVariant().toInt(&columnOk);
            const int tableRows = object.value("tableRowCount").toVariant().toInt(&rowsOk);
            const int tableColumns = object.value("tableColumnCount").toVariant().toInt(&columnsOk);
            m_tableContextValid = m_contextValid && generationOk && generation &&
                rowOk && columnOk && rowsOk && columnsOk &&
                tableRows >= 1 && tableRows <= 65535 &&
                tableColumns >= 1 && tableColumns <= 65535 &&
                tableRow >= 0 && tableRow < tableRows &&
                tableColumn >= 0 && tableColumn < tableColumns;
            m_tableContextGeneration = m_tableContextValid ? generation : 0;
            m_tableRow = m_tableContextValid ? tableRow : -1;
            m_tableColumn = m_tableContextValid ? tableColumn : -1;
            m_tableRows = m_tableContextValid ? tableRows : 0;
            m_tableColumns = m_tableContextValid ? tableColumns : 0;
            m_tableDistributeRowsState->multiRowSelected =
                m_tableContextValid && m_nativeTextSelectionActive &&
                m_tableRows >= 2 &&
                object.value("tableMultiRowSelected").toBool();
            if (previousText != m_contextText || previousCursor != m_contextCursor ||
                previousAnchor != m_contextAnchor || previousValid != m_contextValid ||
                previousSelection != m_selectionValid ||
                previousCollapsed != m_contextNoSelection ||
                previousNativeTextSelection != m_nativeTextSelectionActive ||
                previousTableGeneration != m_tableContextGeneration ||
                previousTableMultiRowSelected !=
                    m_tableDistributeRowsState->multiRowSelected ||
                previousCurrentFieldObserved !=
                    (currentFieldObserved &&
                     object.value("currentFieldUpdateAvailable").toBool()))
              ++m_textContextGeneration;
            m_currentFieldUpdateState->observe(
                currentFieldObserved &&
                    object.value("currentFieldUpdateAvailable").toBool(),
                m_textContextGeneration);
            // A caret can cross a run before the next coalesced status.
            // Use the current view's read for display, never for edit receipts.
            const int height = object.value("fontHeightTwips").toInt(-1);
            const bool uniform = m_contextValid && height > 0 && height <= 200000 &&
                                 m_fontHeightKnown && m_fontHeightPoints > 0;
            const double points = height / 20.0;
            const bool crossedRun = uniform && !m_pendingFontSizeStepIntent &&
                previousGeneration != m_textContextGeneration &&
                std::abs(points - m_fontHeightPoints) >= 0.025;
            if (crossedRun)
              m_fontHeightPoints = points;
            m_fontHeightContextGeneration =
                uniform && std::abs(points - m_fontHeightPoints) < 0.025
                    ? m_textContextGeneration : 0;
            if ((m_pendingTextToTableCaptureTicket &&
                 m_pendingTextToTableCaptureGeneration !=
                     m_textContextGeneration) ||
                (m_preparedTextToTableSelectionTicket &&
                 m_preparedTextToTableContextGeneration !=
                     m_textContextGeneration))
              invalidateTextToTablePreparation(tr(
                  "The text selection changed; choose Text to Table again"));
            if ((m_pendingSortCaptureTicket &&
                 m_pendingSortCaptureGeneration != m_textContextGeneration) ||
                (m_preparedSortSelectionTicket &&
                 m_preparedSortContextGeneration != m_textContextGeneration))
              invalidateSortPreparation(tr(
                  "The selection changed; choose Sort again"));
            if (m_findMatchTicket) {
              if (m_findMatchAwaitingContext &&
                  currentTextSelection() == m_findMatchSelected) {
                m_findMatchContextGeneration = m_textContextGeneration;
                m_findMatchAwaitingContext = false;
              } else if (!m_findMatchAwaitingContext &&
                         m_findMatchContextGeneration !=
                             m_textContextGeneration) {
                m_findMatchTicket = m_findMatchContextGeneration = 0;
                m_findMatchText.clear(); m_findMatchSelected.clear();
                m_findMatchRegularExpression = false;
              }
            }
            if (crossedRun && e == m_epoch && m_fontHeightPoints == points)
              emit commandState(QStringLiteral(".uno:FontHeight"), QString::number(points));
            if (e != m_epoch)
              return;
            emit textContextChanged();
            requestCharacterSelectionState();
            if (couldGrow != increaseFontSizeAvailable() ||
                couldShrink != decreaseFontSizeAvailable() ||
                wasAvailable != imageInsertionAvailable() ||
                wasFindAvailable != findAvailable() ||
                hadDocumentSearchContext != documentSearchContextAvailable() ||
                wasPageAvailable != pageNavigationAvailable() ||
                wasLiteralReplaceAvailable != literalReplaceAvailable() ||
                wasScopedReplaceAvailable != literalScopedReplaceAvailable() ||
                wasScopedFindAllAvailable != literalScopedFindAllAvailable() ||
                wasTableSelectionAvailable != tableSelectionAvailable() ||
                wasTextToTableAvailable != textToTableAvailable() ||
                wasTextSortAvailable != textSortAvailable() ||
                wasTableSortAvailable != tableSortAvailable() ||
                wasTableDistributeRowsAvailable !=
                    tableDistributeRowsAvailable() ||
                wasPlainTextContentControlAvailable !=
                    plainTextContentControlAvailable() ||
                previousCurrentFieldUpdateAvailable !=
                    currentFieldUpdateAvailable())
              emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::graphicContext, this,
          [this](quint64 epoch, quint64 generation, const QString &id,
                 const QRectF &bounds, const QVariantList &handles,
                 int rotation, bool asChar) {
            if (epoch != m_epoch || generation <= m_graphicGeneration) return;
            m_graphicGeneration = generation;
            m_writerGraphicId = id;
            m_graphicBounds = bounds;
            m_graphicHandles = handles;
            m_graphicRotation = rotation;
            m_graphicAnchorAsChar = !id.isEmpty() && asChar;
            emit changed();
          });
  connect(m_engine, &LibreOfficeEngine::pointerMenuResult, this,
          [this](quint64 epoch, quint64 ticket, quint64 graphicGeneration) {
            if (epoch != m_epoch || !m_ready)
              return;
            if (graphicGeneration &&
                (graphicGeneration != m_graphicGeneration || m_writerGraphicId.isEmpty()))
              return;
            emit pointerMenuReady(ticket, graphicGeneration != 0);
          });
  connect(m_engine, &LibreOfficeEngine::imageWrapRejected, this,
          [this](quint64 epoch, quint64 intent, const QString &reason) {
            if (epoch != m_epoch) return;
            if (intent == m_pendingWrapIntent) {
              m_pendingWrapCommand.clear(); m_pendingWrapIntent = 0;
            }
            m_error = reason; emit changed(); emit imageWrapRejected(reason);
          });
  connect(m_engine, &LibreOfficeEngine::imageWrapResult, this,
          [this](quint64 epoch, quint64 intent, const QString &uno,
                 bool applied, bool unchanged, const QString &error) {
            if (epoch != m_epoch || !intent ||
                intent != m_pendingWrapIntent ||
                uno != m_pendingWrapCommand)
              return;
            const bool valid = isImageWrapCommand(uno) &&
                error.size() <= 4096 && !(applied && unchanged) &&
                ((error.isEmpty() && (applied || unchanged)) ||
                 (!error.isEmpty() && !applied && !unchanged));
            const QString problem = valid
                ? error : QStringLiteral("Malformed image-wrap result");
            m_pendingWrapCommand.clear();
            m_pendingWrapIntent = 0;
            if (applied && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_error.clear();
            } else if (unchanged && problem.isEmpty()) {
              m_error.clear();
            } else {
              m_error = problem;
            }
            emit changed();
            emit imageWrapFinished(epoch, uno,
                                   applied && problem.isEmpty(),
                                   unchanged && problem.isEmpty(), problem);
          });
  connect(
      m_engine, &LibreOfficeEngine::imageAnchorResult, this,
      [this](quint64 epoch, quint64 intent, quint64 generation,
             const QString &id, const QString &uno, bool applied,
             const QString &error) {
        if (epoch != m_epoch || !intent ||
            intent != m_pendingImageAnchorIntent ||
            generation != m_pendingImageAnchorGraphicGeneration ||
            id != m_pendingImageAnchorGraphicId ||
            uno != m_pendingImageAnchorCommand)
          return;
        const bool valid = isImageAnchorCommand(uno) && !id.isEmpty() &&
            error.size() <= 4096 &&
            ((applied && error.isEmpty()) ||
             (!applied && !error.isEmpty()));
        const QString problem = valid
            ? error
            : QStringLiteral("Malformed image-anchor result");
        m_imageAnchorDeadline->stop();
        m_pendingImageAnchorIntent =
            m_pendingImageAnchorGraphicGeneration = 0;
        m_pendingImageAnchorGraphicId.clear();
        m_pendingImageAnchorCommand.clear();
        m_imageAnchorError = m_error = problem;
        m_imageAnchorBlocked = problem.startsWith("Malformed") ||
            problem.contains("timed out") ||
            problem.contains("did not confirm");
        if (applied && problem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_validatedHistoryBoundary = true;
        }
        emit changed();
        emit imageAnchorFinished(epoch, generation, id, uno,
                                 applied && problem.isEmpty(), problem);
      });
  connect(
      m_engine, &LibreOfficeEngine::imageArrangeResult, this,
      [this](quint64 epoch, quint64 intent, quint64 generation,
             const QString &id, const QString &uno, bool applied,
             bool unchanged, const QString &error) {
        if (epoch != m_epoch ||
            !m_imageArrangeState->matches(intent, generation, id, uno))
          return;
        const bool valid = isImageArrangeCommand(uno) && !id.isEmpty() &&
            error.size() <= 4096 && !(applied && unchanged) &&
            ((error.isEmpty() && (applied || unchanged)) ||
             (!error.isEmpty() && !applied && !unchanged));
        const QString rawProblem = valid
            ? error
            : QStringLiteral("Malformed image-arrange result");
        const QString problem = localizedImageArrangeError(rawProblem);
        const bool wasDirty = m_imageArrangeState->wasDirty;
        const bool wasConfirmedDirty =
            m_imageArrangeState->wasConfirmedDirty;
        const bool hadValidatedHistory =
            m_imageArrangeState->hadValidatedHistory;
        const QString previousDirtyReason =
            m_imageArrangeState->previousDirtyReason;
        const bool noMutationObserved =
            m_imageArrangeState->noMutationObserved;

        if (valid && applied && rawProblem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_imageArrangeState->clearPending();
          m_imageArrangeState->error.clear();
          m_error.clear();
          m_validatedHistoryBoundary = true;
          m_dirty = m_confirmedDirty = true;
          m_dirtyReason = tr(
              "Native image arrangement history confirms unsaved change");
          if (!savePending())
            m_lifecycle = Editing;
          invalidate();
        } else if (valid && unchanged && rawProblem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_imageArrangeState->clearPending();
          m_imageArrangeState->error.clear();
          m_error.clear();
          m_confirmedDirty = wasConfirmedDirty;
          m_validatedHistoryBoundary = hadValidatedHistory;
          m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
          m_dirtyReason = previousDirtyReason;
          if (!savePending())
            m_lifecycle = m_dirty ? Editing : DocumentOpen;
        } else if (valid && !applied && !unchanged && noMutationObserved &&
                   !rawProblem.startsWith("Malformed") &&
                   !rawProblem.contains("timed out") &&
                   !rawProblem.contains("did not confirm") &&
                   !rawProblem.contains("disappeared")) {
          m_unconfirmedEdits.remove(intent);
          m_imageArrangeState->clearPending();
          m_imageArrangeState->error = m_error = problem;
          m_confirmedDirty = wasConfirmedDirty;
          m_validatedHistoryBoundary = hadValidatedHistory;
          m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
          m_dirtyReason = previousDirtyReason;
          if (!savePending())
            m_lifecycle = m_dirty ? Editing : DocumentOpen;
        } else {
          m_imageArrangeState->quarantine(intent, problem);
          m_error = problem;
          m_dirty = true;
          m_ready = false;
          m_recoveryRequired = true;
          m_lifecycle = TimedOut;
        }
        if (m_unconfirmedEdits.isEmpty())
          m_visualEditPending = false;
        emit changed();
        emit imageArrangeFinished(
            epoch, generation, id, uno,
            valid && applied && rawProblem.isEmpty(),
            valid && unchanged && rawProblem.isEmpty(), problem);
      });
  connect(
      m_engine, &LibreOfficeEngine::imageAlignResult, this,
      [this](quint64 epoch, quint64 intent, quint64 generation,
             const QString &id, const QString &uno, bool applied,
             bool unchanged, const QString &error) {
        if (epoch != m_epoch ||
            !m_imageAlignState->matches(intent, generation, id, uno))
          return;
        const bool valid = isImageAlignCommand(uno) && !id.isEmpty() &&
            error.size() <= 4096 && !(applied && unchanged) &&
            ((error.isEmpty() && (applied || unchanged)) ||
             (!error.isEmpty() && !applied && !unchanged));
        const QString rawProblem = valid
            ? error
            : QStringLiteral("Malformed image-align result");
        const QString problem = localizedImageAlignError(rawProblem);
        const bool wasDirty = m_imageAlignState->wasDirty;
        const bool wasConfirmedDirty =
            m_imageAlignState->wasConfirmedDirty;
        const bool hadValidatedHistory =
            m_imageAlignState->hadValidatedHistory;
        const QString previousDirtyReason =
            m_imageAlignState->previousDirtyReason;
        const bool noMutationObserved =
            m_imageAlignState->noMutationObserved;

        if (valid && applied && rawProblem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_imageAlignState->clearPending();
          m_imageAlignState->error.clear();
          m_error.clear();
          m_validatedHistoryBoundary = true;
          m_dirty = m_confirmedDirty = true;
          m_dirtyReason = tr(
              "Native image alignment history confirms unsaved change");
          if (!savePending())
            m_lifecycle = Editing;
          invalidate();
        } else if (valid && unchanged && rawProblem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_imageAlignState->clearPending();
          m_imageAlignState->error.clear();
          m_error.clear();
          m_confirmedDirty = wasConfirmedDirty;
          m_validatedHistoryBoundary = hadValidatedHistory;
          m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
          m_dirtyReason = previousDirtyReason;
          if (!savePending())
            m_lifecycle = m_dirty ? Editing : DocumentOpen;
        } else if (valid && !applied && !unchanged && noMutationObserved &&
                   !rawProblem.startsWith("Malformed") &&
                   !rawProblem.contains("timed out") &&
                   !rawProblem.contains("did not confirm") &&
                   !rawProblem.contains("disappeared")) {
          m_unconfirmedEdits.remove(intent);
          m_imageAlignState->clearPending();
          m_imageAlignState->error = m_error = problem;
          m_confirmedDirty = wasConfirmedDirty;
          m_validatedHistoryBoundary = hadValidatedHistory;
          m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
          m_dirtyReason = previousDirtyReason;
          if (!savePending())
            m_lifecycle = m_dirty ? Editing : DocumentOpen;
        } else {
          m_imageAlignState->quarantine(intent, problem);
          m_error = problem;
          m_dirty = true;
          m_ready = false;
          m_recoveryRequired = true;
          m_lifecycle = TimedOut;
        }
        if (m_unconfirmedEdits.isEmpty())
          m_visualEditPending = false;
        emit changed();
        emit imageAlignFinished(
            epoch, generation, id, uno,
            valid && applied && rawProblem.isEmpty(),
            valid && unchanged && rawProblem.isEmpty(), problem);
      });
  connect(
      m_engine, &LibreOfficeEngine::imageResizeResult, this,
      [this](quint64 epoch, quint64 intent, quint64 generation,
             const QString &id, const QRectF &bounds, bool resized,
             const QString &error) {
        if (epoch != m_epoch || !intent ||
            intent != m_pendingImageResizeIntent ||
            generation != m_pendingImageResizeGraphicGeneration ||
            id != m_pendingImageResizeGraphicId)
          return;
        m_pendingImageResizeIntent =
            m_pendingImageResizeGraphicGeneration = 0;
        m_pendingImageResizeGraphicId.clear();
        m_pendingImageResizeHandle = 0;
        m_pendingImageResizeStart = m_pendingImageResizeEnd = {};
        const bool valid = !id.isEmpty() && error.size() <= 4096 &&
            ((resized && error.isEmpty() && bounds.isValid()) ||
             (!resized && !error.isEmpty()));
        const QString rawProblem = valid
            ? error
            : QStringLiteral("Malformed image-resize result");
        const QString problem = localizedImageResizeError(rawProblem);
        m_imageResizeError = problem;
        m_imageResizeBlocked = rawProblem.startsWith("Malformed") ||
            rawProblem.contains("timed out") ||
            rawProblem.contains("did not confirm") ||
            rawProblem.contains("disappeared");
        if (resized && rawProblem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_validatedHistoryBoundary = true;
          m_error.clear();
          m_graphicBounds = bounds;
        } else {
          m_error = problem;
        }
        emit changed();
        emit imageResizeFinished(epoch, generation, id, bounds,
                                 resized && rawProblem.isEmpty(), problem);
      });
  connect(
      m_engine, &LibreOfficeEngine::imageReplacementResult, this,
      [this](quint64 epoch, quint64 intent, quint64 generation,
             const QString &id, bool replaced, const QString &error) {
        if (epoch != m_epoch || !intent ||
            intent != m_pendingImageReplacementIntent ||
            generation != m_pendingImageReplacementGraphicGeneration ||
            id != m_pendingImageReplacementGraphicId)
          return;
        const bool valid = !id.isEmpty() && error.size() <= 4096 &&
            ((replaced && error.isEmpty()) ||
             (!replaced && !error.isEmpty()));
        const QString problem = valid
            ? error
            : QStringLiteral("Malformed image-replacement result");
        m_imageReplacementDeadline->stop();
        m_pendingImageReplacementIntent =
            m_pendingImageReplacementGraphicGeneration = 0;
        m_pendingImageReplacementGraphicId.clear();
        const auto message = QCoreApplication::translate(
            "ImageInsertion", problem.toUtf8().constData());
        m_imageReplacementError = m_error = message;
        m_imageReplacementBlocked = problem.startsWith("Malformed") ||
            problem.contains("timed out") ||
            problem.contains("did not confirm") ||
            problem.contains("disappeared");
        if (replaced && problem.isEmpty()) {
          m_unconfirmedEdits.remove(intent);
          m_validatedHistoryBoundary = true;
        }
        emit changed();
        emit imageReplacementFinished(epoch, generation, id,
                                      replaced && problem.isEmpty(), message);
      });
  connect(m_engine, &LibreOfficeEngine::tableStructureRejected, this,
          [this](quint64 epoch, quint64 intent, const QString &reason) {
            if (epoch != m_epoch) return;
            if (intent == m_pendingTableIntent) {
              m_pendingTableCommand.clear(); m_pendingTableIntent = 0;
            }
            m_error = reason; emit changed(); emit tableStructureRejected(reason);
          });
  connect(m_engine, &LibreOfficeEngine::tableInsertionRejected, this,
          [this](quint64 epoch, const QString &reason) {
            if (epoch != m_epoch) return;
            m_error = reason; emit changed(); emit tableInsertionRejected(reason);
          });
  connect(m_engine, &LibreOfficeEngine::imageInsertionRejected, this,
          [this](quint64 epoch, const QString &reason) {
            if (epoch != m_epoch) return;
            const auto message = QCoreApplication::translate(
                "ImageInsertion", reason.toUtf8().constData());
            m_error = message;
            emit changed();
            emit imageInsertionRejected(message);
          });
  connect(m_engine, &LibreOfficeEngine::documentInsertionResult, this,
          [this](quint64 epoch, quint64 intent, const QString &sourceName,
                 bool inserted, const QString &errorCode) {
            if (epoch != m_epoch ||
                intent != m_pendingDocumentInsertionIntent ||
                sourceName != m_pendingDocumentInsertionName)
              return;
            const bool validCode = errorCode.isEmpty() ||
                errorCode == "stale-context" || errorCode == "unavailable" ||
                errorCode == "invalid-source" ||
                errorCode == "source-changed" ||
                errorCode == "source-page-header-footer" ||
                errorCode == "source-package-unverified" ||
                errorCode == "snapshot-failed" ||
                errorCode == "native-rejected" ||
                errorCode == "unconfirmed" || errorCode == "timeout" ||
                errorCode == "malformed-receipt" ||
                errorCode == "document-lost";
            const bool validShape = validCode &&
                ((inserted && errorCode.isEmpty()) ||
                 (!inserted && !errorCode.isEmpty()));
            const QString code = validShape
                ? errorCode : QStringLiteral("malformed-receipt");
            QString problem;
            if (code == "stale-context")
              problem = tr("The document changed; choose Text from File again.");
            else if (code == "unavailable")
              problem = tr("Text from File is unavailable in the current document context.");
            else if (code == "invalid-source")
              problem = tr("Choose a valid local OpenDocument Text file within 32 MiB.");
            else if (code == "source-changed")
              problem = tr("The selected document changed before it could be imported. Choose it again.");
            else if (code == "source-page-header-footer")
              problem = tr("Text from File cannot insert documents containing page headers or footers without risking Undo history.");
            else if (code == "source-package-unverified")
              problem = tr("The selected document could not be checked for safe insertion.");
            else if (code == "snapshot-failed")
              problem = tr("The selected document could not be copied into the isolated import profile.");
            else if (code == "native-rejected")
              problem = tr("LibreOffice rejected the selected document without changing the current document.");
            else if (code == "unconfirmed")
              problem = tr("LibreOffice did not confirm document insertion; unsaved state remains protected.");
            else if (code == "timeout")
              problem = tr("Document insertion timed out; unsaved state remains protected.");
            else if (code == "malformed-receipt")
              problem = tr("LibreOffice returned an invalid document insertion result; unsaved state remains protected.");
            else if (code == "document-lost")
              problem = tr("The document session ended during insertion; unsaved state remains protected.");
            m_pendingDocumentInsertionIntent = 0;
            m_pendingDocumentInsertionName.clear();
            m_documentInsertionError = m_error = problem;
            m_documentInsertionBlocked =
                code == "unconfirmed" || code == "timeout" ||
                code == "malformed-receipt" || code == "document-lost";
            if (inserted && problem.isEmpty()) {
              m_unconfirmedEdits.remove(intent);
              m_validatedHistoryBoundary = true;
              m_dirty = m_confirmedDirty = true;
              m_dirtyReason =
                  "Native history confirms unsaved document insertion";
              if (!savePending())
                m_lifecycle = Editing;
            }
            emit changed();
            emit documentInsertionFinished(epoch, sourceName,
                                           inserted && problem.isEmpty(),
                                           problem);
          });
  connect(m_engine, &LibreOfficeEngine::replacementResult, this,
          [this](quint64 e, const QString &error) {
            if (e == m_epoch && !error.isEmpty())
              emit replacementRejected(error);
          });
  connect(m_engine, &LibreOfficeEngine::shutdownComplete, this,
          [this](bool ok) {
            if (!m_explicitStop)
              return;
            m_explicitStop = false;
            m_processId = 0;
            m_lifecycle = ok ? Stopped : TimedOut;
            emit changed();
            if (m_restartCreateWriter) {
              m_restartCreateWriter = false;
              m_restartAfterStop.clear();
              // The old helper is gone before the factory URL reaches a new
              // isolated helper and document epoch.
              m_lifecycle = Stopped;
              QTimer::singleShot(0, this, [this] { createWriter(true); });
            } else if (!m_restartAfterStop.isEmpty()) {
              const auto url = m_restartAfterStop;
              m_restartAfterStop.clear();
              // Transport teardown has finished, including forced termination.
              // An absent native shutdown ack remains in the failure logs; it
              // must not send the requested reopen into another timeout loop.
              m_lifecycle = Stopped;
              QTimer::singleShot(0, this, [this, url] { open(url); });
            }
          });
  m_thread.setObjectName("LibreOfficeEngine");
  m_thread.start();
}
DocumentSession::~DocumentSession() {
  ++m_epoch;
  ++*m_latest;
  QMetaObject::invokeMethod(m_engine, &LibreOfficeEngine::shutdown,
                            Qt::BlockingQueuedConnection, false);
  m_thread.quit();
  m_thread.wait();
}
QVariantMap DocumentSession::verticalRulerGeometry() const {
  if (!m_ready || !m_verticalRuler.valid)
    return {};
  const auto &ruler = m_verticalRuler;
  if (m_visiblePageGeometryKnown && !m_visiblePhysicalPages.isEmpty()) {
    const auto primary = m_visiblePhysicalPages.first().toMap();
    const QRectF bounds = primary.value(QStringLiteral("bounds")).toRectF();
    const QRectF printBounds =
        primary.value(QStringLiteral("printBounds")).toRectF();
    if (bounds.isValid() && printBounds.isValid() &&
        bounds.contains(printBounds)) {
      const auto toMm100 = [](double twips) {
        return qRound64(twips * 2540.0 / 1440.0);
      };
      return {
          {QStringLiteral("pageHeightMm100"), toMm100(bounds.height())},
          {QStringLiteral("pageOffsetMm100"), toMm100(bounds.top())},
          {QStringLiteral("topOffsetMm100"),
           toMm100(printBounds.top() - bounds.top())},
          {QStringLiteral("margin1Mm100"), 0},
          {QStringLiteral("margin2Mm100"), toMm100(printBounds.height())},
          {QStringLiteral("unit"), ruler.unit},
          {QStringLiteral("authoritative"), true},
      };
    }
  }
  return {{QStringLiteral("pageHeightMm100"), ruler.pageWidthMm100},
          {QStringLiteral("pageOffsetMm100"), ruler.pageOffsetMm100},
          {QStringLiteral("topOffsetMm100"), ruler.leftOffsetMm100},
          {QStringLiteral("margin1Mm100"), ruler.margin1Mm100},
          {QStringLiteral("margin2Mm100"), ruler.margin2Mm100},
          {QStringLiteral("unit"), ruler.unit},
          {QStringLiteral("authoritative"), false}};
}
bool DocumentSession::canOpenDroppedWriterDocument(const QUrl &url) const {
  if (!url.isLocalFile() || !url.authority().isEmpty())
    return false;
  const QFileInfo file(url.toLocalFile());
  const auto suffix = file.suffix().toLower();
  return file.isAbsolute() && file.isFile() && file.isReadable() &&
         (suffix == QStringLiteral("odt") || suffix == QStringLiteral("docx"));
}
void DocumentSession::open(const QUrl &url, bool discardChanges) {
  // A storeToURL request cannot be cancelled after it reaches Core. Replacing
  // the document here would only discard its receipt while the old helper can
  // still write the target. Keep document identity stable until it finishes.
  if (copyPending()) {
    m_error = tr("Wait for Save a Copy to finish before changing documents");
    emit changed();
    return;
  }
  if (!url.isLocalFile()) {
    m_error = "Only local document URLs are supported";
    emit changed();
    return;
  }
  if ((m_dirty || savePending() || copyPending() || exportPending()) &&
      !discardChanges) {
    emit protectedAction("open", url);
    return;
  }
  if (m_explicitStop) {
    // Do not reenter transport's bounded shutdown event loop with a new open.
    // Keep only the newest requested local document and start after completion.
    m_restartAfterStop = url;
    m_restartCreateWriter = false;
    return;
  }
  const bool recovering = m_recoveryRequired || sectionRemovalPending() ||
      m_lifecycle == Crashed || m_lifecycle == TimedOut;
  if (recovering) {
    // An in-flight native dialog or timeout can leave the old helper busy,
    // alive, or stopped. Reuse the bounded stop/restart path; sending Open to
    // that old socket is not recovery.
    stop(true);
    if (m_restartAfterStop.isEmpty()) m_restartAfterStop = url;
    return;
  }
  m_restartCreateWriter = false;
  resetDocument();
  m_lifecycle = recovering ? Recovering : Starting;
  m_path = url.toLocalFile();
  m_title = QFileInfo(m_path).fileName();
  m_error.clear();
  m_openClock.restart();
  m_firstTileMs = -1;
  m_readyMs = -1;
  const auto e = m_epoch;
  const auto path = m_path;
  QMetaObject::invokeMethod(m_engine,
                            [this, path, e] { m_engine->open(path, e); });
  emit changed();
}
void DocumentSession::createWriter(bool discardChanges) {
  if (copyPending()) {
    m_error = tr("Wait for Save a Copy to finish before changing documents");
    emit changed();
    return;
  }
  if ((m_dirty || savePending() || copyPending() || exportPending()) &&
      !discardChanges) {
    emit protectedAction("new", {});
    return;
  }
  if (m_explicitStop) {
    // Keep only the newest requested identity while bounded teardown runs.
    m_restartAfterStop.clear();
    m_restartCreateWriter = true;
    return;
  }
  const bool recovering = m_recoveryRequired || sectionRemovalPending() ||
      m_lifecycle == Crashed || m_lifecycle == TimedOut;
  if (recovering) {
    stop(true);
    m_restartAfterStop.clear();
    m_restartCreateWriter = true;
    return;
  }
  m_restartAfterStop.clear();
  m_restartCreateWriter = false;
  resetDocument();
  m_lifecycle = Starting;
  m_title = QStringLiteral("Untitled 1");
  m_error.clear();
  m_openClock.restart();
  m_firstTileMs = -1;
  m_readyMs = -1;
  const auto e = m_epoch;
  QMetaObject::invokeMethod(m_engine,
                            [this, e] { m_engine->createWriter(e); });
  emit changed();
}
void DocumentSession::close(bool discardChanges) {
  if (copyPending()) {
    m_error = tr("Wait for Save a Copy to finish before changing documents");
    emit changed();
    return;
  }
  if ((m_dirty || savePending() || copyPending() || exportPending()) &&
      !discardChanges) {
    emit protectedAction("close", {});
    return;
  }
  if (m_recoveryRequired || sectionRemovalPending() ||
      m_lifecycle == Crashed || m_lifecycle == TimedOut) {
    // An in-flight or timed-out native operation may still own a live or
    // stopped helper. Use bounded transport teardown instead of queueing an
    // ordinary Close behind that unknown operation.
    stop(discardChanges);
    return;
  }
  m_restartAfterStop.clear();
  m_restartCreateWriter = false;
  resetDocument();
  m_lifecycle = Closing;
  emit changed();
}
void DocumentSession::stop(bool discardChanges) {
  if (m_explicitStop)
    return;
  if (copyPending()) {
    m_error = tr("Wait for Save a Copy to finish before changing documents");
    emit changed();
    return;
  }
  if ((m_dirty || savePending() || copyPending() || exportPending()) &&
      !discardChanges) {
    emit protectedAction("stop", {});
    return;
  }
  m_restartAfterStop.clear();
  m_restartCreateWriter = false;
  // resetDocument emits signals; block reopen reentry before those observers run.
  // Discard permits reading the on-disk version, not reclaiming its lock
  // after uncertain edits. Capture the decision before reset clears it.
  const bool cleanRestart = m_lifecycle == Crashed && !m_dirty &&
      !m_recoveryRequired && !savePending() && !copyPending() && !exportPending();
  m_explicitStop = true;
  m_lifecycle = Closing;
  resetDocument();
  QMetaObject::invokeMethod(m_engine, &LibreOfficeEngine::shutdown,
                            Qt::AutoConnection, cleanRestart);
  emit changed();
}
void DocumentSession::resetDocument() {
  const bool interruptedExport = exportPending();
  const auto interruptedTarget = QUrl::fromLocalFile(m_exportPath);
  const auto interruptedExportKind = m_exportKind;
  const bool interruptedCopy = copyPending();
  const auto interruptedCopyTarget = QUrl::fromLocalFile(m_copyPath);
  const auto interruptedBookmarkEpoch = m_epoch;
  const auto interruptedBookmarkTicket = m_bookmarkState->navigationTicket;
  const auto interruptedBookmarkGeneration =
      m_bookmarkState->navigationGeneration;
  const auto interruptedBookmarkName = m_bookmarkState->navigationName;
  const auto interruptedBookmarkDeletionEpoch = m_epoch;
  const auto interruptedBookmarkDeletionIntent =
      m_bookmarkState->deletionIntent;
  const auto interruptedBookmarkDeletionGeneration =
      m_bookmarkState->deletionGeneration;
  const auto interruptedBookmarkDeletionName =
      m_bookmarkState->deletionName;
  m_exportRequest = 0;
  m_exportKind = PortableExportKind::None;
  m_exportViewPdf = false;
  m_copyRequest = 0;
  m_copyOutputStateUnknown = false;
  ++m_epoch;
  ++*m_latest;
  m_ready = false;
  m_readOnly = false;
  m_loadReadOnly = m_viewReadOnly = false;
  m_fontFamilies.clear();
  m_fontCatalogueError.clear();
  m_fontHeightKnown = false;
  m_fontHeightPoints = 0.0;
  m_fontHeightContextGeneration = 0;
  m_paragraphStyles.clear();
  m_styleCatalogueError.clear();
  m_characterStyles.clear();
  m_characterStyleCatalogueError.clear();
  m_paragraphStyleCatalogueGeneration = 0;
  m_undoHistory.clear();
  m_redoHistory.clear();
  m_undoRedoHistoryGeneration = 0;
  m_historyInput = 0;
  m_historyInputPending = false;
  m_undoRedoHistoryError.clear();
  m_visible.clear();
  m_flight.clear();
  m_flightTicket = 0;
  m_visibleBytes = 0;
  m_size = {};
  m_horizontalRuler.reset();
  m_verticalRuler.reset();
  m_caret = {};
  m_currentWordMisspelled = false;
  m_pageStatus.clear();
  m_wordCountStatus.clear();
  m_pageStyleName.clear();
  m_pageStyleNameObserved = false;
  m_objectStatusText.clear();
  m_languageStatus.clear();
  m_title.clear();
  m_path.clear();
  m_engineInitialized = false;
  m_dirty = m_confirmedDirty = false;
  m_visualEditPending = false;
  m_unconfirmedEdits.clear();
  m_tableCommandsEnabled.clear();
  cancelImageCopy();
  m_writerGraphicId.clear();
  m_graphicBounds = {};
  m_graphicHandles.clear();
  m_graphicRotation = 0;
  m_imageWrapEnabled.clear();
  m_imageAnchorDeadline->stop();
  m_pendingImageAnchorIntent = m_pendingImageAnchorGraphicGeneration = 0;
  m_pendingImageAnchorGraphicId.clear();
  m_pendingImageAnchorCommand.clear();
  m_imageAnchorError.clear();
  m_imageAnchorBlocked = false;
  m_imageArrangeState->resetAll();
  m_graphicAnchorAsChar = false;
  m_imageAlignState->resetAll();
  m_imageReplacementDeadline->stop();
  m_pendingImageReplacementIntent =
      m_pendingImageReplacementGraphicGeneration = 0;
  m_pendingImageReplacementGraphicId.clear();
  m_imageReplacementError.clear();
  m_imageReplacementBlocked = false;
  m_pageBreakEnabled = m_pageBreakPending = false; m_pendingPageBreakIntent = 0;
  m_columnBreakEnabled = m_pageNumberFieldEnabled = m_pageCountFieldEnabled = m_fixedDateFieldEnabled = m_titleFieldEnabled = m_footnoteEnabled =
      m_endnoteEnabled = m_plainTextContentControlEnabled =
          m_notePending = false;
  m_pendingNoteIntent = m_pendingNoteContextGeneration = 0;
  m_pendingNoteCommand.clear();
  m_bookmarkState->resetAll();
  m_viewLayoutState->resetAll();
  m_selectionModeState->resetAll();
  m_onlineAutoFormatState->resetAll();
  m_sectionState->resetAll();
  m_hyperlinkState->resetAll();
  m_referenceState->resetAll();
  m_currentFieldUpdateState->resetAll();
  m_commentEnabled = m_commentPending = m_commentBlocked = false;
  m_pendingCommentIntent = m_pendingCommentContextGeneration = 0;
  m_pendingCommentText.clear(); m_pendingCommentAuthor.clear();
  m_commentError.clear();
  m_commentNavigationDeadline->stop();
  m_comments.clear();
  m_commentCatalogueGeneration = 0;
  m_commentCatalogueError.clear();
  m_commentNavigationTicket = 0;
  m_pendingCommentNavigationGeneration = 0;
  m_pendingCommentNavigationId.clear();
  m_commentNavigationBlocked = false;
  m_commentNavigationError.clear();
  m_selectedCommentId.clear();
  m_pendingCommentDeletionIntent = m_pendingCommentDeletionGeneration = 0;
  m_pendingCommentDeletionId.clear();
  m_commentDeletionBlocked = false;
  m_commentDeletionError.clear();
  m_validatedHistoryBoundary = false;
  m_redlineNavigationDeadline->stop();
  m_redlines.clear();
  m_redlineCatalogueGeneration = 0;
  m_redlineCatalogueError.clear();
  m_redlineNavigationTicket = 0;
  m_pendingRedlineNavigationGeneration = 0;
  m_pendingRedlineNavigationId.clear();
  m_redlineNavigationBlocked = false;
  m_redlineNavigationError.clear();
  m_selectedRedlineId.clear();
  m_redlineDecisionState->resetAll();
  m_trackedChangesVisibilityDeadline->stop();
  m_trackedChangesVisibilityTicket = 0;
  m_trackedChangesVisibilityKnown = false;
  m_trackedChangesVisible = m_trackedChangesVisibilityTarget = false;
  m_trackedChangesVisibilityBlocked = false;
  m_trackedChangesVisibilityError.clear();
  m_formattingMarksDeadline->stop();
  m_formattingMarksTicket = 0;
  m_formattingMarksKnown = false;
  m_formattingMarksVisible = m_formattingMarksTarget = false;
  m_formattingMarksBlocked = false;
  m_formattingMarksError.clear();
  m_spellcheckDeadline->stop();
  m_spellcheckTicket = 0;
  m_spellcheckDictionaryAvailable = false;
  m_spellcheckKnown = false;
  m_spellcheckEnabled = m_spellcheckTarget = false;
  m_spellcheckBlocked = false;
  m_spellcheckError.clear();
  m_formatPaintbrushDeadline->stop();
  m_formatPaintbrushTicket = m_formatPaintbrushMouseIntent = 0;
  m_formatPaintbrushKnown = m_formatPaintbrushActive =
      m_formatPaintbrushTarget = false;
  m_formatPaintbrushBlocked = false;
  m_formatPaintbrushError.clear();
  m_nativeEditStateKnown = false;
  m_pageDeadline->stop(); m_pageTicket = 0; m_requestedPage = m_physicalPageCount = m_currentPhysicalPage = 0;
  m_currentPhysicalPageExtent = {};
  m_viewportGeneration = 0;
  m_visiblePageGeometryGeneration = 0;
  m_requestedVisibleArea = {};
  m_visiblePageGeometryKnown = false;
  m_visiblePhysicalPageCount = m_visiblePhysicalPage = 0;
  m_visiblePhysicalPageExtent = {};
  m_visiblePhysicalPages.clear();
  m_visiblePageStatus.clear();
  m_visiblePageGeometryError.clear();
  m_pageBlocked = false; m_pageError.clear();
  m_findDeadline->stop(); m_findTicket = 0; m_pendingFindText.clear();
  m_pendingFindAll = false;
  m_pendingFindRegularExpression = false;
  m_scopedRegularExpressionEpoch = 0;
  m_findBlocked = false; m_findError.clear();
  m_findMatchTicket = m_findMatchContextGeneration = 0;
  m_findMatchText.clear(); m_findMatchSelected.clear();
  m_findMatchRegularExpression = false;
  m_findMatchAwaitingContext = false;
  m_literalReplaceDeadline->stop();
  m_literalReplaceIntent = m_literalReplaceSourceMatchTicket = 0;
  m_literalReplaceSearch.clear(); m_literalReplacement.clear();
  m_literalReplaceBackward = m_literalReplaceMatchCase =
      m_literalReplaceWholeWords = m_literalReplaceMatchDiacritics =
      m_literalReplaceRegularExpression = false;
  m_literalReplaceError.clear();
  m_literalReplaceBlocked = m_literalReplaceAll = false;
  m_textCaseDeadline->stop();
  m_pendingTextCaseIntent = m_pendingTextCaseContextGeneration = 0;
  m_pendingTextCaseCommand.clear();
  m_textCaseError.clear();
  m_textCaseBlocked = false;
  m_listActionDeadline->stop();
  m_pendingListActionIntent = m_pendingListActionContextGeneration = 0;
  m_pendingListActionCommand.clear();
  m_listActionError.clear();
  m_listActionBlocked = false;
  m_listStructureState->resetAll();
  m_fontSizeStepDeadline->stop();
  m_pendingFontSizeStepIntent = 0;
  m_pendingFontSizeStepContextGeneration = 0;
  m_pendingFontSizeStepCommand.clear();
  m_pendingFontSizeStepTarget = 0.0;
  m_fontSizeStepResultConfirmed = false;
  m_fontSizeStepTargetObserved = false;
  m_fontSizeStepBlocked = false;
  m_fontSizeStepError.clear();
  m_paragraphStyleDeadline->stop();
  m_pendingParagraphStyleIntent =
      m_pendingParagraphStyleContextGeneration = 0;
  m_pendingParagraphStyle.clear();
  m_paragraphStyleUpdateError.clear();
  m_paragraphStyleUpdateBlocked = false;
  m_paragraphStyleCreationDeadline->stop();
  m_pendingParagraphStyleCreationIntent =
      m_pendingParagraphStyleCreationContextGeneration = 0;
  m_pendingParagraphStyleCreation.clear();
  m_paragraphStyleCreationError.clear();
  m_paragraphStyleCreationBlocked = false;
  m_paragraphStyleDeletionDeadline->stop();
  m_pendingParagraphStyleDeletionIntent =
      m_pendingParagraphStyleDeletionCatalogueGeneration = 0;
  m_pendingParagraphStyleDeletion.clear();
  m_paragraphStyleDeletionError.clear();
  m_paragraphStyleDeletionBlocked = false;
  m_languageDeadline->stop();
  m_pendingLanguageIntent = m_pendingLanguageContextGeneration = 0;
  m_pendingLanguageScope.clear();
  m_pendingLanguageName.clear();
  m_languageSelectionError.clear();
  m_languageSelectionBlocked = false;
  m_specialCharacterDeadline->stop();
  m_pendingSpecialCharacterIntent =
      m_pendingSpecialCharacterContextGeneration = 0;
  m_pendingSpecialCharacterSymbols.clear();
  m_pendingSpecialCharacterFontName.clear();
  m_specialCharacterError.clear();
  m_specialCharacterBlocked = false;
  m_tableOfContentsDeadline->stop();
  m_tableOfContentsEnabled = false;
  m_pendingTableOfContentsIntent =
      m_pendingTableOfContentsContextGeneration = 0;
  m_tableOfContentsError.clear();
  m_tableOfContentsBlocked = false;
  m_indexEntryState->reset();
  m_tableCaptionDeadline->stop();
  m_tableCaptionEnabled = false;
  m_pendingTableCaptionIntent = m_pendingTableCaptionContextGeneration =
      m_pendingTableCaptionTableContextGeneration = 0;
  m_pendingTableCaptionText.clear();
  m_tableCaptionError.clear();
  m_tableCaptionBlocked = false;
  m_imageCaptionDeadline->stop();
  m_pendingImageCaptionIntent =
      m_pendingImageCaptionGraphicGeneration = 0;
  m_pendingImageCaptionGraphicId.clear();
  m_pendingImageCaptionText.clear();
  m_imageCaptionError.clear();
  m_imageCaptionBlocked = false;
  m_tableOfContentsUpdateDeadline->stop();
  m_tableOfContentsUpdateEnabled = false;
  m_pendingTableOfContentsUpdateIntent =
      m_pendingTableOfContentsUpdateContextGeneration = 0;
  m_tableOfContentsUpdateError.clear();
  m_tableOfContentsUpdateBlocked = false;
  m_fieldsUpdateDeadline->stop();
  m_pendingFieldsUpdateIntent = 0;
  m_fieldsUpdateError.clear();
  m_fieldsUpdateBlocked = false;
  m_tableOfContentsRemovalDeadline->stop();
  m_pendingTableOfContentsRemovalIntent =
      m_pendingTableOfContentsRemovalContextGeneration = 0;
  m_tableOfContentsRemovalError.clear();
  m_tableOfContentsRemovalBlocked = false;
  m_tableOfContentsEditDeadline->stop();
  m_pendingTableOfContentsEditIntent =
      m_pendingTableOfContentsEditContextGeneration = 0;
  m_pendingTableOfContentsEditTitle.clear();
  m_tableOfContentsEditError.clear();
  m_tableOfContentsEditBlocked = false;
  m_formulaObjectDeadline->stop();
  m_pendingFormulaObjectIntent =
      m_pendingFormulaObjectContextGeneration = 0;
  m_formulaObjectError.clear();
  m_formulaObjectBlocked = false;
  m_pendingDocumentInsertionIntent = 0;
  m_pendingDocumentInsertionName.clear();
  m_documentInsertionError.clear();
  m_documentInsertionBlocked = false;
  m_tableSelectionDeadline->stop(); m_tableSelectionTicket = 0; m_tableSelectionCommand.clear();
  m_tableSelectionBlocked = false; m_tableSelectionError.clear();
  m_splitTableCellDeadline->stop();
  m_pendingSplitCellIntent = m_pendingSplitCellContextGeneration = 0;
  m_pendingSplitCellAmount = 0;
  m_pendingSplitCellHorizontal = true;
  m_pendingSplitCellProportional = false;
  m_splitTableCellBlocked = false;
  m_splitTableCellError.clear();
  m_tableBorderDeadline->stop();
  m_pendingTableBorderIntent = m_pendingTableBorderContextGeneration = 0;
  m_pendingTableBorderPreset.clear();
  m_tableBorderBlocked = false;
  m_tableBorderError.clear();
  m_tableCellBackgroundDeadline->stop();
  m_pendingTableCellBackgroundIntent =
      m_pendingTableCellBackgroundContextGeneration = 0;
  m_pendingTableCellBackgroundColor.clear();
  m_tableCellBackgroundBlocked = false;
  m_tableCellBackgroundError.clear();
  m_tableCellVerticalAlignmentDeadline->stop();
  m_pendingTableCellVerticalAlignmentIntent =
      m_pendingTableCellVerticalAlignmentContextGeneration = 0;
  m_pendingTableCellVerticalAlignment.clear();
  m_tableCellVerticalAlignmentBlocked = false;
  m_tableCellVerticalAlignmentError.clear();
  m_tableToTextDeadline->stop();
  m_pendingTableToTextIntent =
      m_pendingTableToTextContextGeneration = 0;
  m_quarantinedTableToTextIntent = 0;
  m_pendingTableToTextDelimiter.clear();
  m_pendingTableToTextWasDirty = false;
  m_pendingTableToTextWasConfirmedDirty = false;
  m_pendingTableToTextValidatedHistoryBoundary = false;
  m_pendingTableToTextNoMutationObserved = false;
  m_pendingTableToTextDirtyReason.clear();
  m_tableToTextBlocked = false;
  m_tableToTextError.clear();
  clearTextToTablePreparation();
  clearTextToTableConversion();
  m_quarantinedTextToTableIntent = 0;
  m_textToTableBlocked = false;
  m_textToTableError.clear();
  clearSortPreparation();
  clearSortOperation();
  m_quarantinedSortIntent = 0;
  m_sortBlocked = false;
  m_sortError.clear();
  m_wordCount.deadline->stop();
  m_wordCount.ticket = m_wordCount.contextGeneration = 0;
  m_wordCount.liveTicket = m_wordCount.expiredLiveTicket = 0;
  m_wordCount.closing = m_wordCount.requestedLive = m_wordCount.blocked = false;
  m_wordCount.error.clear();
  m_spellingState->resetAll();
  m_thesaurusState->reset();
  m_documentPropertiesDeadline->stop();
  m_documentPropertiesTicket = m_documentPropertiesContextGeneration = 0;
  m_preparedDocumentPropertiesTicket =
      m_preparedDocumentPropertiesContextGeneration = 0;
  m_preparedDocumentPropertiesData.clear();
  m_pendingDocumentPropertiesIntent = 0;
  m_pendingDocumentPropertiesPreparationTicket = 0;
  m_pendingDocumentPropertiesContextGeneration = 0;
  m_pendingDocumentPropertiesData.clear();
  m_pendingDocumentPropertiesWasDirty = false;
  m_pendingDocumentPropertiesWasConfirmedDirty = false;
  m_pendingDocumentPropertiesValidatedHistoryBoundary = false;
  m_pendingDocumentPropertiesDirtyReason.clear();
  m_documentPropertiesBlocked = false;
  m_documentPropertiesError.clear();
  m_tableLayoutState->reset();
  m_tableSplitState->resetAll();
  m_tableDistributeRowsState->resetAll();
  m_paragraphIndentState->reset();
  m_pageColumnsState->reset();
  clearCharacterSelectionState();
  m_characterFormatState->reset();
  m_graphicGeneration = m_pendingWrapIntent = 0; m_pendingWrapCommand.clear();
  m_pendingImageResizeIntent = m_pendingImageResizeGraphicGeneration = 0;
  m_pendingImageResizeGraphicId.clear();
  m_pendingImageResizeHandle = 0;
  m_pendingImageResizeStart = m_pendingImageResizeEnd = {};
  m_imageResizeError.clear();
  m_imageResizeBlocked = false;
  m_pendingTableCommand.clear();
  m_pendingTableIntent = 0;
  m_dirtyReason.clear();
  m_saveRequest = 0;
  m_recoveryRequired = false;
  m_contextText.clear();
  m_contextCursor = m_contextAnchor = -1;
  m_textContextGeneration = 0;
  m_contextValid = false;
  m_searchCaretAvailable = false;
  m_selectionValid = m_contextNoSelection = false;
  m_nativeTextSelectionActive = false;
  m_tableContextValid = false;
  m_tableRow = m_tableColumn = -1; m_tableRows = m_tableColumns = 0;
  m_tableContextGeneration = 0;
  m_graphicSelectionKnown = m_graphicSelectionActive = false;
  emit textContextChanged();
  m_error.clear();
  invalidate();
  const auto epoch = m_epoch;
  QMetaObject::invokeMethod(m_engine,
                            [this, epoch] { m_engine->close(epoch); });
  emit changed();
  emit caretChanged();
  if (interruptedBookmarkTicket)
    emit bookmarkNavigationFinished(
        interruptedBookmarkEpoch, interruptedBookmarkTicket,
        interruptedBookmarkName, interruptedBookmarkGeneration, {}, 0, {},
        tr("Bookmark navigation cancelled because the document changed"));
  if (interruptedBookmarkDeletionIntent)
    emit bookmarkDeletionFinished(
        interruptedBookmarkDeletionEpoch,
        interruptedBookmarkDeletionGeneration,
        interruptedBookmarkDeletionName, false,
        localizedBookmarkDeletionError(QStringLiteral(
            "Bookmark deletion cancelled because the document changed")));
  if (interruptedExport) {
    if (interruptedExportKind == PortableExportKind::Epub)
      emit exportedEpub(false, interruptedTarget);
    else if (interruptedExportKind == PortableExportKind::Html)
      emit exportedHtml(false, interruptedTarget);
    else
      emit exportedPdf(false, interruptedTarget);
  }
  if (interruptedCopy) emit savedCopy(false, interruptedCopyTarget);
}
DocumentSession::CommandSemantics
DocumentSession::commandSemantics(const QString &uno) {
  const QString lowered = uno.toLower();
  if (lowered == ".uno:copy")
    return ReadOnly;
  if (lowered == ".uno:selectall" || lowered == ".uno:jumptonexttable" ||
      lowered == ".uno:gotostartofdoc" || lowered == ".uno:gotoendofdoc" ||
      lowered == ".uno:onlineautoformat")
    return Navigation;
  // These are the already verified registry operations. Unknown commands are
  // conditional, never guessed to be navigation based on their spelling.
  if (lowered == ".uno:bold" || lowered == ".uno:italic" ||
      lowered == ".uno:underline" || lowered == ".uno:shadowed" ||
      lowered == ".uno:outlinefont" || lowered == ".uno:leftpara" ||
      lowered == ".uno:centerpara" || lowered == ".uno:rightpara" ||
      lowered == ".uno:paralefttoright" || lowered == ".uno:pararighttoleft" ||
      lowered == ".uno:styleapply" || lowered == ".uno:fontheight" ||
      lowered == ".uno:charfontname" || lowered == ".uno:color" ||
      isTextCaseCommandCi(uno, lowered) ||
      lowered == ".uno:styleupdatebyexample" ||
      lowered == ".uno:stylenewbyexample" ||
      lowered == ".uno:reinstatetrackedchange")
    return Mutating;
  return Conditional;
}
quint64 DocumentSession::markEdited() {
  const auto intent = ++m_editGeneration;
  // Any accepted edit can move or replace the caret context. Do not retain an
  // exact bookmark-location claim across a mutation reservation, including
  // typed APIs that do not pass through key()/paste()/command().
  m_bookmarkState->selectedName.clear();
  m_bookmarkState->navigationConfirmation.clear();
  m_bookmarkState->navigationPage = 0;
  m_validatedHistoryBoundary = false;
  m_unconfirmedEdits.insert(intent);
  m_visualEditPending = true;
  if (m_unconfirmedEdits.size() > 128) {
    // Preserve the guard under overload; compact to an unresolved sentinel.
    m_unconfirmedEdits.clear();
    m_unconfirmedEdits.insert(0);
  }
  m_dirtyReason = "Edit intent awaits authoritative native confirmation";
  m_dirty = true;
  if (!savePending())
    m_lifecycle = Editing;
  // The caller dispatches this generation only after markEdited returns.
  // Direct observers must not save an older snapshot as this generation.
  QScopedValueRollback<bool> publishing(m_publishingEdit, true);
  emit changed();
  return intent;
}
std::optional<quint64> DocumentSession::reserveInput(quint64 epoch, bool mutating) {
  // Context invalidation and edit publication both notify direct observers.
  // Either can synchronously close or replace the originating document.
  if (epoch != m_epoch || !m_ready)
    return std::nullopt;
  const quint64 intent = mutating ? markEdited() : 0;
  if (epoch != m_epoch || !m_ready)
    return std::nullopt;
  return intent; // Zero is a valid non-editing input.
}
bool DocumentSession::fontSizeStepAvailable(bool increase) const {
  if (!m_ready || !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || m_fontSizeStepBlocked || fontSizeStepPending() ||
      exclusiveDocumentOperationPending() || savePending() || exportPending() ||
      !textContextValid() || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || !m_fontHeightKnown ||
      m_fontHeightContextGeneration != m_textContextGeneration ||
      !std::isfinite(m_fontHeightPoints) || m_fontHeightPoints <= 0.0)
    return false;
  return increase ? m_fontHeightPoints < 999.9 : m_fontHeightPoints > 2.0;
}
bool DocumentSession::increaseFontSize(quint64 expectedEpoch,
                                       quint64 expectedContextGeneration) {
  return stepFontSize(true, expectedEpoch, expectedContextGeneration);
}
bool DocumentSession::decreaseFontSize(quint64 expectedEpoch,
                                       quint64 expectedContextGeneration) {
  return stepFontSize(false, expectedEpoch, expectedContextGeneration);
}
bool DocumentSession::stepFontSize(bool increase, quint64 expectedEpoch,
                                   quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_fontSizeStepError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration)
    return reject(tr(
        "Font-size adjustment requires the current document selection; choose the action again"));
  if (!fontSizeStepAvailable(increase)) {
    if (m_fontHeightKnown && m_fontHeightPoints == 0.0)
      return reject(tr(
          "Font-size adjustment is unavailable for a mixed-size selection"));
    if (m_fontHeightKnown &&
        ((increase && m_fontHeightPoints >= 999.9) ||
         (!increase && m_fontHeightPoints <= 2.0)))
      return reject(tr("The selected text is already at the font-size limit"));
    return reject(tr(
        "Font-size adjustment requires an available writable text selection"));
  }

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto command = increase ? QStringLiteral(".uno:Grow")
                                : QStringLiteral(".uno:Shrink");
  const double target = increase ? qMin(999.9, m_fontHeightPoints + 2.0)
                                 : qMax(2.0, m_fontHeightPoints - 2.0);
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingFontSizeStepIntent = reservation;
  m_pendingFontSizeStepContextGeneration = generation;
  m_pendingFontSizeStepCommand = command;
  m_pendingFontSizeStepTarget = target;
  m_fontSizeStepResultConfirmed = false;
  m_fontSizeStepTargetObserved = false;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingFontSizeStepIntent != reservation)
    return false;
  m_pendingFontSizeStepIntent = intent;
  m_fontSizeStepError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingFontSizeStepIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingFontSizeStepIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingFontSizeStepIntent = 0;
      m_pendingFontSizeStepContextGeneration = 0;
      m_pendingFontSizeStepCommand.clear();
      m_pendingFontSizeStepTarget = 0.0;
      m_fontSizeStepError = m_error = tr(
          "The document selection changed before the font-size adjustment was sent");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_fontSizeStepDeadline->start(16000);
  QMetaObject::invokeMethod(m_engine, [this, command, intent] {
    m_engine->command(command, {}, intent);
  });
  return true;
}
void DocumentSession::finishFontSizeStep(bool applied, const QString &error,
                                         bool requireRecovery) {
  if (!m_pendingFontSizeStepIntent)
    return;
  const auto epoch = m_epoch;
  const auto generation = m_pendingFontSizeStepContextGeneration;
  const auto command = m_pendingFontSizeStepCommand;
  const auto target = m_pendingFontSizeStepTarget;
  const auto intent = m_pendingFontSizeStepIntent;
  m_fontSizeStepDeadline->stop();
  m_pendingFontSizeStepIntent = 0;
  m_pendingFontSizeStepContextGeneration = 0;
  m_pendingFontSizeStepCommand.clear();
  m_pendingFontSizeStepTarget = 0.0;
  m_fontSizeStepResultConfirmed = false;
  m_fontSizeStepTargetObserved = false;
  m_fontSizeStepError = m_error = error;
  if (applied && error.isEmpty()) {
    m_unconfirmedEdits.remove(intent);
    m_validatedHistoryBoundary = true;
    m_fontSizeStepBlocked = false;
  } else {
    m_fontSizeStepBlocked = true;
    m_dirty = true;
    if (requireRecovery) {
      m_ready = false;
      m_recoveryRequired = true;
      m_lifecycle = TimedOut;
    }
  }
  emit changed();
  emit fontSizeStepFinished(epoch, generation, command, target,
                            applied && error.isEmpty(), error);
}
bool DocumentSession::replaceTextContext(const QString &expectedText,
                                         int expectedCursor, int from,
                                         int length, const QString &commit) {
  const bool valid = m_ready && !m_readOnly && !exclusiveDocumentOperationPending() &&
                     !literalReplacePending() && textContextValid() &&
                     expectedText == m_contextText && expectedCursor == m_contextCursor;
  const auto input = valid ? reserveInput(m_epoch, true) : std::nullopt;
  if (!input) {
    emit replacementRejected(
        "Current document context is unavailable or stale");
    return false;
  }
  QMetaObject::invokeMethod(m_engine, [=, this, intent = *input] {
    m_engine->replaceTextContext(expectedText, expectedCursor, from, length,
                                 commit, intent);
  });
  return true;
}
void DocumentSession::setSelectionHandle(bool start, QPoint twips) {
  if (exclusiveDocumentOperationPending() || literalReplacePending())
    return;
  invalidateFindMatch();
  invalidateGraphicContext();
  if (m_ready) {
    invalidateBookmarkNavigationSelection();
    QMetaObject::invokeMethod(
        m_engine, [=, this] { m_engine->setSelectionHandle(start, twips); });
  }
}
void DocumentSession::invalidate(const QByteArray &payload) {
  ++m_revision;
  cancelRendering();
  const auto region = tileDirtyRegion(payload);
  int evicted = 0;
  if (region && m_ready) {
    for (const auto &r : m_visible)
      if (r.twips.intersects(*region))
        evicted += m_visibleImages.remove(r.key);
    for (const auto &key : m_cache.keys())
      if (const auto *tile = m_cache.object(key);
          tile && tile->twips.intersects(*region)) {
        m_cache.remove(key);
        ++evicted;
      }
  } else {
    evicted = m_cache.size() + m_visibleImages.size();
    m_cache.clear();
    m_visibleImages.clear();
  }
  emit tileInvalidationObserved(payload, region.has_value() && m_ready,
                                evicted);
  emit invalidated();
  // A late native callback may invalidate the last completed batch after
  // its ACK. Keep the visible demand alive even without a view refresh, and
  // coalesce callbacks so one edit cannot enqueue an unbounded timer tail.
  if (m_ready && !m_tilePumpScheduled) {
    m_tilePumpScheduled = true;
    QTimer::singleShot(0, this, [this] {
      m_tilePumpScheduled = false;
      pumpTiles();
    });
  }
}
void DocumentSession::cancelRendering() {
  const auto ticket = ++*m_latest;
  QMetaObject::invokeMethod(m_engine,
                            [this, ticket] { m_engine->cancelPaint(ticket); });
  // Keep the previous flight occupied until its ACK. Viewport churn can never
  // create a second outstanding image batch, including cancelled work.
}
QImage DocumentSession::tile(const QString &key) const {
  auto it = m_visibleImages.constFind(key);
  const auto *cached =
      it == m_visibleImages.cend() ? m_cache.object(key) : nullptr;
  const QImage image = it != m_visibleImages.cend() ? it.value()
                       : cached                     ? cached->image
                                                    : QImage();
  image.isNull() ? ++m_cacheMisses : ++m_cacheHits;
  return image;
}
void DocumentSession::setVisibleTiles(const QList<TileRequest> &requests) {
  if (!m_ready)
    return;
  if (requests.size() > MaximumVisibleTiles) {
    m_error = "Viewport tile count exceeds limit";
    cancelRendering();
    m_visible.clear();
    emit changed();
    return;
  }
  qint64 bytes = 0;
  QSet<QString> keys;
  for (const auto &r : requests) {
    const auto cost = tileBytes(r.pixels);
    if (cost < 0 || cost > TileBatchBytes || keys.contains(r.key) ||
        r.key.isEmpty() || r.key.size() > 256 || r.twips.width() < 1 ||
        r.twips.height() < 1 || (bytes += cost) > VisibleTileBytes) {
      m_error = "Viewport tile budget exceeded or malformed tile requested";
      cancelRendering();
      m_visible.clear();
      m_visibleImages.clear();
      m_visibleBytes = 0;
      emit changed();
      return;
    }
    keys.insert(r.key);
  }
  bool same = requests.size() == m_visible.size();
  if (same)
    for (int i = 0; i < requests.size(); ++i)
      if (requests[i].key != m_visible[i].key ||
          requests[i].twips != m_visible[i].twips ||
          requests[i].pixels != m_visible[i].pixels) {
        same = false;
        break;
      }
  if (!same) {
    cancelRendering();
    // Ordinary viewports retain the original 48 MiB total budget. Larger
    // viewports have a bounded visible-only cache, without an eviction loop.
    m_cache.setMaxCost(qMax(0, 48 * 1024 - int(bytes / 1024)));
    for (auto it = m_visibleImages.begin(); it != m_visibleImages.end();) {
      if (!keys.contains(it.key())) {
        const auto image = it.value();
        const auto prior = std::find_if(
            m_visible.begin(), m_visible.end(),
            [&](const TileRequest &r) { return r.key == it.key(); });
        if (prior != m_visible.end())
          m_cache.insert(it.key(), new CachedTile{image, prior->twips},
                         int(image.sizeInBytes() / 1024));
        it = m_visibleImages.erase(it);
      } else
        ++it;
    }
    for (const auto &r : requests)
      if (!m_visibleImages.contains(r.key))
        if (const auto *image = m_cache.object(r.key)) {
          m_visibleImages.insert(r.key, image->image);
          m_cache.remove(r.key);
        }
    m_visible = requests;
    m_visibleBytes = bytes;
  }
  pumpTiles();
}
void DocumentSession::requestTiles(const QList<TileRequest> &requests) {
  setVisibleTiles(requests);
}
void DocumentSession::pumpTiles() {
  if (!m_ready || m_flightTicket)
    return;
  qint64 bytes = 0;
  for (const auto &r : m_visible) {
    if (m_visibleImages.contains(r.key))
      continue;
    const auto cost = tileBytes(r.pixels);
    if (bytes + cost > TileBatchBytes || m_flight.size() >= MaximumBatchTiles)
      break;
    bytes += cost;
    m_flight.append(r);
  }
  if (m_flight.isEmpty())
    return;
  m_flightTicket = ++*m_latest;
  ++m_paintRequests;
  const auto e = m_epoch, r = m_revision, ticket = m_flightTicket;
  const auto requests = m_flight;
  QMetaObject::invokeMethod(m_engine, [this, requests, e, ticket, r] {
    m_engine->paint(requests, e, ticket, r);
  });
}
void DocumentSession::setViewport(QRect area, QSize pixels, QSize twips) {
  if (!m_ready || area.width() <= 0 || area.height() <= 0 ||
      pixels.width() <= 0 || pixels.height() <= 0 ||
      twips.width() <= 0 || twips.height() <= 0)
    return;
  m_viewportGeneration = ++m_nextViewportGeneration;
  if (!m_viewportGeneration)
    m_viewportGeneration = ++m_nextViewportGeneration;
  m_requestedVisibleArea = area;
  m_visiblePageGeometryError.clear();
  const auto epoch = m_epoch;
  const auto generation = m_viewportGeneration;
  auto *engine = m_engine;
  QMetaObject::invokeMethod(engine, [engine, area, pixels, twips, epoch,
                                     generation] {
    engine->viewport(area, pixels, twips, epoch, generation);
  });
}
void DocumentSession::invalidateGraphicContext() {
  cancelImageCopy();
  if (m_writerGraphicId.isEmpty() && m_graphicBounds.isEmpty() &&
      m_graphicHandles.isEmpty() && !m_graphicAnchorAsChar)
    return;
  m_writerGraphicId.clear();
  m_graphicBounds = {};
  m_graphicHandles.clear();
  m_graphicRotation = 0;
  m_graphicAnchorAsChar = false;
  emit changed();
}
void DocumentSession::invalidateBookmarkNavigationSelection() {
  if (m_bookmarkState->selectedName.isEmpty() &&
      m_bookmarkState->navigationConfirmation.isEmpty() &&
      !m_bookmarkState->navigationPage)
    return;
  m_bookmarkState->selectedName.clear();
  m_bookmarkState->navigationConfirmation.clear();
  m_bookmarkState->navigationPage = 0;
  emit changed();
}
void DocumentSession::quarantineBookmarkNavigation(const QString &problem) {
  m_bookmarkState->resetNavigation();
  m_bookmarkState->navigationBlocked = true;
  m_bookmarkState->navigationError = m_error = problem;
  m_bookmarkState->navigationConfirmation.clear();
  m_bookmarkState->navigationPage = 0;
  m_bookmarkState->selectedName.clear();
  m_ready = false;
  m_recoveryRequired = m_dirty;
  m_lifecycle = TimedOut;
}
bool DocumentSession::bookmarkNavigationConflictPending() const {
  // These operations predate the global exclusive-operation fence or finish
  // from native callbacks without a dedicated public pending API.  Bookmark
  // navigation must not capture a cursor while any of them is unresolved.
  return m_visualEditPending || textCasePending() ||
      specialCharacterPending() || m_pageBreakPending || m_notePending ||
      bookmarkInsertionPending() || bookmarkDeletionPending() ||
      sectionInsertionPending() ||
      hyperlinkInsertionPending() || referenceInsertionPending() ||
      commentInsertionPending() || !m_pendingWrapCommand.isEmpty() ||
      m_pendingWrapIntent || !m_pendingTableCommand.isEmpty() ||
      m_pendingTableIntent;
}
void DocumentSession::clearTextToTablePreparation() {
  m_textToTableCaptureDeadline->stop();
  m_pendingTextToTableCaptureTicket = 0;
  m_pendingTextToTableCaptureGeneration = 0;
  m_preparedTextToTableSelectionTicket = 0;
  m_preparedTextToTableContextGeneration = 0;
  m_preparedTextToTableSelectionSha256.clear();
  m_preparedTextToTableSelectionUtf8Bytes = 0;
}
void DocumentSession::clearTextToTableConversion() {
  m_textToTableDeadline->stop();
  m_pendingTextToTableIntent = 0;
  m_pendingTextToTableContextGeneration = 0;
  m_pendingTextToTableSelectionTicket = 0;
  m_pendingTextToTableWasDirty = false;
  m_pendingTextToTableWasConfirmedDirty = false;
  m_pendingTextToTableValidatedHistoryBoundary = false;
  m_pendingTextToTableNoMutationObserved = false;
  m_pendingTextToTableDirtyReason.clear();
}
void DocumentSession::invalidateTextToTablePreparation(
    const QString &reason) {
  if (!m_pendingTextToTableCaptureTicket &&
      !m_preparedTextToTableSelectionTicket)
    return;
  const auto epoch = m_epoch;
  const auto generation = m_pendingTextToTableCaptureTicket
      ? m_pendingTextToTableCaptureGeneration
      : m_preparedTextToTableContextGeneration;
  const auto ticket = m_pendingTextToTableCaptureTicket
      ? m_pendingTextToTableCaptureTicket
      : m_preparedTextToTableSelectionTicket;
  clearTextToTablePreparation();
  m_textToTableError = m_error = reason;
  emit changed();
  emit textToTablePrepared(epoch, generation, ticket, false, reason);
}
void DocumentSession::clearSortPreparation() {
  m_sortCaptureDeadline->stop();
  m_pendingSortCaptureTicket = 0;
  m_pendingSortCaptureGeneration = 0;
  m_pendingSortCaptureMode.clear();
  m_preparedSortSelectionTicket = 0;
  m_preparedSortContextGeneration = 0;
  m_preparedSortMode.clear();
  m_preparedSortSelectionSha256.clear();
  m_preparedSortSelectionUtf8Bytes = 0;
}
void DocumentSession::clearSortOperation() {
  m_sortDeadline->stop();
  m_pendingSortIntent = 0;
  m_pendingSortContextGeneration = 0;
  m_pendingSortSelectionTicket = 0;
  m_pendingSortMode.clear();
  m_pendingSortDescending = false;
  m_pendingSortWasDirty = false;
  m_pendingSortWasConfirmedDirty = false;
  m_pendingSortValidatedHistoryBoundary = false;
  m_pendingSortNoMutationObserved = false;
  m_pendingSortDirtyReason.clear();
}
void DocumentSession::invalidateSortPreparation(const QString &reason) {
  if (!m_pendingSortCaptureTicket && !m_preparedSortSelectionTicket)
    return;
  const auto epoch = m_epoch;
  const auto generation = m_pendingSortCaptureTicket
      ? m_pendingSortCaptureGeneration : m_preparedSortContextGeneration;
  const auto ticket = m_pendingSortCaptureTicket
      ? m_pendingSortCaptureTicket : m_preparedSortSelectionTicket;
  const auto mode = m_pendingSortCaptureTicket
      ? m_pendingSortCaptureMode : m_preparedSortMode;
  clearSortPreparation();
  m_sortError = m_error = reason;
  emit changed();
  emit sortSelectionPrepared(epoch, generation, ticket, mode, false, reason);
}
void DocumentSession::command(const QString &uno, const QByteArray &args) {
  const auto inputEpoch = m_epoch;
  if (!isWellFormedUnoCommand(uno, args))
    return;
  if (imageResizePending()) {
    m_imageResizeError = m_error =
        tr("Wait for image resizing to finish before another document action");
    emit changed();
    return;
  }
  if (copyPending()) {
    m_error = tr("Wait for Save a Copy to finish before another document action");
    emit changed();
    return;
  }
  if (bookmarkDeletionPending()) {
    m_bookmarkState->deletionError = m_error = tr(
        "Wait for bookmark deletion to finish before another document action");
    emit changed();
    return;
  }
  if (bookmarkNavigationPending()) {
    m_bookmarkState->navigationError = m_error =
        tr("Wait for bookmark navigation to finish before another document action");
    emit changed();
    return;
  }
  if (textToTablePending()) {
    m_textToTableError = m_error = tr(
        "Wait for Text to Table to finish before another document action");
    emit changed();
    return;
  }
  if (sortPending()) {
    m_sortError = m_error =
        tr("Wait for Sort to finish before another document action");
    emit changed();
    return;
  }
  if (wordCountPending()) {
    m_wordCount.error = m_error =
        tr("Wait for Word Count to finish before another document action");
    emit changed();
    return;
  }
  if (spellingDialogPending()) {
    m_spellingState->error = m_error =
        tr("Wait for Spelling to finish before another document action");
    emit changed();
    return;
  }
  if (documentPropertiesPending()) {
    m_documentPropertiesError = m_error = tr(
        "Wait for Document Properties to finish before another document action");
    emit changed();
    return;
  }
  if (paragraphIndentsPending()) {
    m_paragraphIndentState->error = m_error = tr(
        "Wait for Paragraph indents to finish before another document action");
    emit changed();
    return;
  }
  if (tableLayoutPending()) {
    m_tableLayoutState->error = m_error = tr(
        "Wait for Table Properties to finish before another document action");
    emit changed();
    return;
  }
  if (splitTablePending()) {
    m_tableSplitState->error = m_error = tr(
        "Wait for Split Table to finish before another document action");
    emit changed();
    return;
  }
  if (tableDistributeRowsPending()) {
    m_tableDistributeRowsState->error = m_error = tr(
        "Wait for Distribute Rows Evenly to finish before another document action");
    emit changed();
    return;
  }
  if (pageColumnsPending()) {
    m_pageColumnsState->error = m_error = tr(
        "Wait for Page columns to finish before another document action");
    emit changed();
    return;
  }
  if (characterFormatPending()) {
    m_characterFormatState->error = m_error = tr(
        "Wait for Character format to finish before another document action");
    emit changed();
    return;
  }
  if (listStructurePending()) {
    m_listStructureState->error = m_error = tr(
        "Wait for list structure action to finish before another document action");
    emit changed();
    return;
  }
  if (imageArrangePending()) {
    m_imageArrangeState->error = m_error = tr(
        "Wait for image arrangement to finish before another document action");
    emit changed();
    return;
  }
  if (imageAlignPending()) {
    m_imageAlignState->error = m_error = tr(
        "Wait for image alignment to finish before another document action");
    emit changed();
    return;
  }
  const QString lowered = uno.toLower();
  if (lowered == ".uno:sortdialog" || lowered == ".uno:tablesort") {
    m_sortError = m_error =
        tr("Use the typed Sort API; raw native dialog dispatch is unavailable");
    emit changed();
    return;
  }
  if ((lowered == ".uno:paralefttoright" ||
       lowered == ".uno:pararighttoleft") && !args.isEmpty()) {
    m_error = tr("Paragraph direction does not accept unverified arguments");
    emit changed();
    return;
  }
  if ((lowered == ".uno:shadowed" || lowered == ".uno:outlinefont") &&
      !args.isEmpty()) {
    m_error = tr("Character shadow and outline toggles do not accept unverified arguments");
    emit changed();
    return;
  }
  if (lowered == ".uno:wordcountdialog") {
    m_wordCount.error = m_error = tr(
        "Use the typed Word Count API; raw native dialog dispatch is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:spellingandgrammardialog") {
    m_spellingState->error = m_error = tr(
        "Use the typed Spelling API; raw native dialog dispatch is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:thesaurusdialog" ||
      lowered == ".uno:thesaurusfromcontext") {
    m_thesaurusState->error = m_error = tr(
        "Use the typed Thesaurus API; raw native dialog dispatch is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:setdocumentproperties" || lowered == ".uno:comments" ||
      lowered == ".uno:keywords") {
    m_documentPropertiesError = m_error = tr(
        "Use the typed Document Properties API; raw metadata dispatch is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:insertdoc") {
    m_documentInsertionError = m_error =
        tr("Use the typed Text from File API; raw file arguments are unavailable.");
    emit changed();
    return;
  }
  if (lowered == ".uno:saveacopy") {
    m_error = tr("Use the typed Save a Copy API; raw dialog dispatch is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:reload") {
    m_error = tr(
        "Reload requires a typed document replacement API; raw dispatch is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:repeat") {
    m_error = tr(
        "Repeat requires an observable native repeat target; raw dispatch is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:exporttopdf" || lowered == ".uno:exportdirecttopdf" ||
      lowered == ".uno:exporttoepub" || lowered == ".uno:exportdirecttoepub" ||
      lowered == ".uno:exportto") {
    m_error = tr(
        "Use the typed export API; raw native dialog dispatch is unavailable");
    emit changed();
    return;
  }
  if (tableOfContentsUpdatePending()) {
    m_error = tr(
        "Wait for table-of-contents update to finish before another document action");
    emit changed();
    return;
  }
  if (fieldsUpdatePending()) {
    m_error = tr(
        "Wait for field update to finish before another document action");
    emit changed();
    return;
  }
  if (tableOfContentsRemovalPending()) {
    m_error = tr(
        "Wait for table-of-contents removal to finish before another document action");
    emit changed();
    return;
  }
  if (tableOfContentsEditPending()) {
    m_error = tr(
        "Wait for table-of-contents edit to finish before another document action");
    emit changed();
    return;
  }
  if (sectionRenamePending()) {
    m_error = tr(
        "Wait for section rename to finish before another document action");
    emit changed();
    return;
  }
  if (sectionRemovalPending()) {
    m_error = tr(
        "Wait for section removal to finish before another document action");
    emit changed();
    return;
  }
  if (formulaObjectPending()) {
    m_error =
        "Wait for Formula Object insertion to finish before another document action";
    emit changed();
    return;
  }
  if (tableOfContentsPending()) {
    m_error =
        "Wait for table-of-contents insertion to finish before another document action";
    emit changed();
    return;
  }
  if (tableCaptionPending() || imageCaptionPending()) {
    m_error = tr(
        "Wait for caption insertion to finish before another document action");
    if (tableCaptionPending())
      m_tableCaptionError = m_error;
    if (imageCaptionPending())
      m_imageCaptionError = m_error;
    emit changed();
    return;
  }
  if (reviewOperationPending()) {
    m_error = "Wait for the current review decision to finish before another document action";
    emit changed();
    return;
  }
  if (formatPaintbrushPending()) {
    m_formatPaintbrushError = m_error = tr(
        "Wait for Clone Formatting to finish before another document action");
    emit changed();
    return;
  }
  if (lowered == ".uno:formatpaintbrush") {
    m_formatPaintbrushError = m_error = tr(
        "Use the typed Clone Formatting API; raw arguments are unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:executesearch") {
    m_findError = "Use the literal Find API; replacement arguments are not implemented";
    emit changed(); return;
  }
  if (isTextCaseCommandCi(uno, lowered)) {
    m_textCaseError = m_error =
        "Use the typed text-case API; raw mutation commands are unavailable";
    emit changed();
    return;
  }
  if (lowered == ".uno:grow" || lowered == ".uno:shrink") {
    if (!args.isEmpty()) {
      m_fontSizeStepError = m_error = tr(
          "Font-size adjustment does not accept unverified arguments");
      emit changed();
    } else {
      stepFontSize(lowered == ".uno:grow", m_epoch, m_textContextGeneration);
    }
    return;
  }
  if (isListActionCommandCi(uno, lowered)) {
    m_listActionError = m_error =
        "Use the typed list-action API; raw list mutation is unavailable";
    emit changed();
    return;
  }
  if (isListStructureCommandCi(uno, lowered)) {
    m_listStructureState->error = m_error = tr(
        "Use the validated list-structure API; raw list mutation is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:languagestatus") {
    m_languageSelectionError = m_error =
        "Use the typed language-selection API; raw mutation commands are unavailable";
    emit changed();
    return;
  }
  if (lowered == ".uno:insertsymbol" || lowered == ".uno:charmapcontrol") {
    m_specialCharacterError = m_error =
        "Use the typed special-character API; raw dialog and mutation commands are unavailable";
    emit changed();
    return;
  }
  if (lowered == ".uno:insertmultiindex") {
    m_tableOfContentsError = m_error =
        "Use the typed table-of-contents API; the native dialog command is unavailable directly";
    emit changed();
    return;
  }
  if (lowered == ".uno:insertcaptiondialog") {
    m_tableCaptionError = m_error = tr(
        "Use the typed caption API; raw native dialog access is unavailable");
    m_imageCaptionError = m_error;
    emit changed();
    return;
  }
  if (lowered == ".uno:updatecurindex") {
    m_tableOfContentsUpdateError = m_error = tr(
        "Use the typed table-of-contents update API; the raw command is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:updatefields") {
    m_fieldsUpdateError = m_error = tr(
        "Use the typed Update Fields API; the raw command is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:updateselectedfield") {
    m_error = tr(
        "Use the typed Update Selected Field API; the raw command is unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:updateall" || lowered == ".uno:updatealllinks") {
    m_error = tr(
        "Update All and external-link refresh require separately verified typed APIs");
    emit changed();
    return;
  }
  if (lowered == ".uno:removetableof") {
    m_tableOfContentsRemovalError = m_error = tr(
        "Use the typed table-of-contents removal API");
    emit changed();
    return;
  }
  if (lowered == ".uno:editcurindex") {
    m_tableOfContentsEditError = m_error = tr(
        "Use the typed table-of-contents edit API");
    emit changed();
    return;
  }
  if (lowered == ".uno:insertobjectstarmath") {
    m_formulaObjectError = m_error =
        "Use the typed Formula Object API; raw embedded-object mutation is unavailable";
    emit changed();
    return;
  }
  invalidateFindMatch();
  if (inputEpoch != m_epoch)
    return;
  if (lowered == ".uno:showtrackedchanges") {
    m_trackedChangesVisibilityError = m_error =
        "Use the typed tracked-change visibility API";
    emit changed();
    return;
  }
  if (lowered == ".uno:controlcodes") {
    m_formattingMarksError = m_error =
        "Use the typed formatting-marks API";
    emit changed();
    return;
  }
  if (lowered == ".uno:spellonline") {
    m_spellcheckError = m_error = tr(
        "Use the typed automatic spellcheck API");
    emit changed();
    return;
  }
  if (lowered == ".uno:onlineautoformat") {
    m_onlineAutoFormatState->error = m_error = tr(
        "Use the typed automatic formatting API");
    emit changed();
    return;
  }
  if (lowered == ".uno:gotopage") {
    m_pageError = "Use the typed physical page API; the native UNO command opens a dialog";
    emit changed(); return;
  }
  if (lowered == ".uno:gotomark") {
    m_bookmarkState->navigationError = m_error = tr(
        "Use the typed bookmark navigation API; raw bookmark arguments are unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:deletebookmark") {
    m_bookmarkState->deletionError = m_error = tr(
        "Use the typed bookmark deletion API; raw bookmark arguments are unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:insertpagebreak") {
    if (args.isEmpty()) insertPageBreak(m_epoch);
    else { m_error = "Page break does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertlinebreak") {
    if (args.isEmpty()) insertLineBreak(m_epoch);
    else { m_error = "Line break does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertcolumnbreak") {
    if (args.isEmpty()) insertColumnBreak(m_epoch);
    else { m_error = "Column break does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertnonbreakingspace") {
    if (args.isEmpty()) insertNonBreakingSpace(m_epoch);
    else {
      m_error = tr("No-break space does not accept unverified arguments");
      emit changed();
    }
    return;
  }
  if (lowered == ".uno:inserthardhyphen") {
    if (args.isEmpty()) insertNonBreakingHyphen(m_epoch);
    else {
      m_error = tr("Non-breaking hyphen does not accept unverified arguments");
      emit changed();
    }
    return;
  }
  if (lowered == ".uno:insertsofthyphen") {
    if (args.isEmpty()) insertSoftHyphen(m_epoch);
    else {
      m_error = tr("Soft hyphen does not accept unverified arguments");
      emit changed();
    }
    return;
  }
  if (lowered == ".uno:insertpagenumberfield") {
    if (args.isEmpty()) insertPageNumberField(m_epoch);
    else { m_error = "Page number field does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertpagecountfield") {
    if (args.isEmpty()) insertPageCountField(m_epoch);
    else { m_error = "Page count field does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertdatefield") {
    if (args.isEmpty()) insertFixedDateField(m_epoch);
    else { m_error = "Fixed date field does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:inserttitlefield") {
    if (args.isEmpty()) insertTitleField(m_epoch);
    else { m_error = tr("Title field does not accept unverified arguments"); emit changed(); }
    return;
  }
  if (lowered == ".uno:insertfootnote") {
    if (args.isEmpty()) insertFootnote(m_epoch);
    else { m_error = "Footnote does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertendnote") {
    if (args.isEmpty()) insertEndnote(m_epoch);
    else { m_error = "Endnote does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertplaintextcontentcontrol") {
    m_error = tr(
        "Use the typed Plain Text Content Control API with a current text selection");
    emit changed();
    return;
  }
  if (lowered == ".uno:insertindexesentry") {
    m_indexEntryState->error = m_error = tr(
        "Use the typed Index Entry API with a current text selection");
    emit changed();
    return;
  }
  if (lowered == ".uno:insertcontentcontrol" ||
      lowered == ".uno:insertpicturecontentcontrol" ||
      lowered == ".uno:insertcheckboxcontentcontrol" ||
      lowered == ".uno:insertcomboboxcontentcontrol" ||
      lowered == ".uno:insertdropdowncontentcontrol" ||
      lowered == ".uno:insertdatecontentcontrol" ||
      lowered == ".uno:contentcontrolproperties" ||
      lowered == ".uno:deletecontentcontrol") {
    m_error = tr("Content Control command requires a verified typed API");
    emit changed();
    return;
  }
  if (lowered == ".uno:insertbookmark") {
    m_error = "Use the typed bookmark API; the native command without a name opens a dialog";
    emit changed(); return;
  }
  if (lowered == ".uno:hyperlinkdialog" || lowered == ".uno:sethyperlink") {
    m_error = "Use the typed hyperlink API; raw dialog and mutation commands are unavailable";
    emit changed(); return;
  }
  if (lowered == ".uno:openhyperlinkoncursor") {
    if (args.isEmpty())
      requestHyperlinkOpenAtCursor(m_epoch);
    else {
      m_error = tr("Open Hyperlink does not accept unverified arguments");
      emit changed();
    }
    return;
  }
  if (lowered == ".uno:insertreferencefield" || lowered == ".uno:insertfield") {
    m_error = "Use the typed cross-reference API; raw dialog and field commands are unavailable";
    emit changed(); return;
  }
  if (isTableSelectionCommandCi(uno, lowered)) {
    if (args.isEmpty()) selectTableSelection(uno, m_epoch);
    else { m_error = "Table selection does not accept unverified arguments"; emit changed(); }
    return;
  }
  if (lowered == ".uno:insertsection") {
    m_error = tr("Section insertion requires the typed section API");
    emit changed();
    return;
  }
  if (lowered == ".uno:editregion" || lowered == ".uno:editcurrentregion") {
    m_error = tr("Section management requires the typed section API");
    emit changed();
    return;
  }
  if (lowered == ".uno:insertannotation") {
    m_commentError = m_error =
        "Use the typed comment API; unverified comment arguments are rejected";
    emit changed(); return;
  }
  if (lowered == ".uno:nexttrackedchange" ||
      lowered == ".uno:previoustrackedchange") {
    if (!args.isEmpty() || m_redlines.isEmpty()) {
      m_redlineNavigationError =
          args.isEmpty() ? "No tracked change is available"
                         : "Tracked-change navigation does not accept unverified arguments";
      m_error = m_redlineNavigationError;
      emit changed();
      return;
    }
    int selected = -1;
    for (int i = 0; i < m_redlines.size(); ++i)
      if (m_redlines.at(i).toMap().value("id").toString() ==
          m_selectedRedlineId) {
        selected = i;
        break;
      }
    const int next = lowered == ".uno:nexttrackedchange"
        ? (selected < 0 ? 0 : (selected + 1) % m_redlines.size())
        : (selected < 0 ? m_redlines.size() - 1
                        : (selected + m_redlines.size() - 1) % m_redlines.size());
    goToRedline(m_redlines.at(next).toMap().value("id").toString(),
                m_redlineCatalogueGeneration, m_epoch);
    return;
  }
  if (lowered == ".uno:accepttrackedchange" ||
      lowered == ".uno:rejecttrackedchange") {
    if (!args.isEmpty() || !redlineDecisionAvailable()) {
      m_redlineDecisionState->error = args.isEmpty()
          ? "Select a current tracked change before accepting or rejecting it"
          : "Tracked-change decisions do not accept unverified arguments";
      m_error = m_redlineDecisionState->error;
      emit changed();
      return;
    }
    decideRedline(m_selectedRedlineId,
                  lowered == ".uno:accepttrackedchange",
                  m_redlineCatalogueGeneration, m_epoch);
    return;
  }
  if (lowered == ".uno:accepttrackedchangetonext" ||
      lowered == ".uno:rejecttrackedchangetonext") {
    if (!args.isEmpty() || !redlineDecisionToNextAvailable()) {
      m_redlineDecisionState->error = args.isEmpty()
          ? "Select a current tracked change before deciding it and moving to the next"
          : "Tracked-change next decisions do not accept unverified arguments";
      m_error = m_redlineDecisionState->error;
      emit changed();
      return;
    }
    decideRedlineAndMoveToNext(
        m_selectedRedlineId,
        lowered == ".uno:accepttrackedchangetonext",
        m_redlineCatalogueGeneration, m_epoch);
    return;
  }
  if (lowered == ".uno:acceptalltrackedchanges" ||
      lowered == ".uno:rejectalltrackedchanges") {
    if (!args.isEmpty() || !redlineBulkDecisionAvailable()) {
      m_redlineDecisionState->error = args.isEmpty()
          ? "A current writable revision list is required before accepting or rejecting all changes"
          : "Bulk tracked-change decisions do not accept unverified arguments";
      m_error = m_redlineDecisionState->error;
      emit changed();
      return;
    }
    decideAllRedlines(lowered == ".uno:acceptalltrackedchanges",
                      m_redlineCatalogueGeneration, m_epoch);
    return;
  }
  if (lowered == ".uno:reinstatetrackedchange") {
    if (!args.isEmpty() || !redlineReinstateAvailable()) {
      m_redlineDecisionState->error = args.isEmpty()
          ? tr("Select a tracked insertion or deletion before rejecting it with tracking")
          : tr("Tracked-change decisions do not accept unverified arguments");
      m_error = m_redlineDecisionState->error;
      emit changed();
      return;
    }
    reinstateRedline(m_selectedRedlineId, m_redlineCatalogueGeneration, m_epoch);
    return;
  }
  if (lowered == ".uno:reinstatetrackedchangetonext" ||
      lowered == ".uno:reinstatealltrackedchanges") {
    m_redlineDecisionState->error = tr("Use a supported tracked-change action");
    m_error = m_redlineDecisionState->error;
    emit changed();
    return;
  }
  if (isImageWrapCommandCi(uno, lowered)) {
    if (args.isEmpty()) imageWrap(uno, m_epoch);
    else { m_error = "Image wrapping does not accept unverified arguments"; emit changed(); emit imageWrapRejected(m_error); }
    return;
  }
  if (isImageAnchorCommandCi(uno, lowered)) {
    m_imageAnchorError = m_error =
        "Image anchoring requires the validated selected-image API";
    emit changed();
    emit imageAnchorFinished(m_epoch, m_graphicGeneration,
                             m_writerGraphicId, uno, false,
                             m_imageAnchorError);
    return;
  }
  if (isImageArrangeCommandCi(uno, lowered)) {
    m_imageArrangeState->error = m_error = tr(
        "Image arrangement requires the validated selected-image API");
    emit changed();
    emit imageArrangeFinished(m_epoch, m_graphicGeneration,
                              m_writerGraphicId, uno, false, false,
                              m_imageArrangeState->error);
    return;
  }
  if (isImageAlignCommandCi(uno, lowered)) {
    m_imageAlignState->error = m_error = tr(
        "Image alignment requires the validated selected-image API");
    emit changed();
    emit imageAlignFinished(m_epoch, m_graphicGeneration,
                            m_writerGraphicId, uno, false, false,
                            m_imageAlignState->error);
    return;
  }
  if (lowered == ".uno:changepicture" || lowered == ".uno:insertgraphic") {
    m_imageReplacementError = m_error =
        lowered == ".uno:changepicture"
            ? "Replace Image requires the validated selected-image API"
            : "Image insertion requires the validated picker API";
    emit changed();
    return;
  }
  // Writer25.8 SDI/ExecMoveMisc and native evidence verify this as read-only
  // cursor navigation, only with its empty argument contract.
  if (lowered == ".uno:jumptonexttable" && !args.isEmpty()) {
    m_error = "Table navigation does not accept unverified arguments";
    emit changed(); return;
  }
  if (lowered == ".uno:styleupdatebyexample") {
    m_paragraphStyleUpdateError = m_error =
        "Paragraph-style update requires the typed API";
    emit changed();
    return;
  }
  if (lowered == ".uno:stylenewbyexample") {
    m_paragraphStyleCreationError = m_error =
        "Paragraph-style creation requires the typed API";
    emit changed();
    return;
  }
  if (lowered == ".uno:deletestyle") {
    m_paragraphStyleDeletionError = m_error =
        "Paragraph-style deletion requires the typed API";
    emit changed();
    return;
  }
  if (lowered == ".uno:paragraphdialog" ||
      lowered == ".uno:leftrightparamargin") {
    m_paragraphIndentState->error = m_error = tr(
        "Paragraph indents requires the typed API");
    emit changed();
    return;
  }
  if (lowered == ".uno:formatcolumns") {
    m_pageColumnsState->error = m_error = tr(
        "Page columns require the typed API");
    emit changed();
    return;
  }
  if (isSplitTableCellCommandCi(uno, lowered)) {
    m_splitTableCellError = m_error =
        "Use the typed Split Cells API; raw dialog arguments are unavailable";
    emit changed();
    return;
  }
  if (isSplitTableCommandCi(uno, lowered)) {
    m_tableSplitState->error = m_error = tr(
        "Use the typed Split Table API; raw dialog and mode arguments are unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:setborderstyle" || lowered == ".uno:tabledialog") {
    m_tableBorderError = m_error =
        "Use the typed Table Borders API; raw border arguments are unavailable";
    emit changed();
    return;
  }
  if (lowered == ".uno:tablecellbackgroundcolor") {
    m_tableCellBackgroundError = m_error =
        "Use the typed Cell Background API; raw color arguments are unavailable";
    emit changed();
    return;
  }
  if (isTableCellVerticalAlignmentCommandCi(uno, lowered)) {
    m_tableCellVerticalAlignmentError = m_error =
        "Use the typed cell vertical-alignment API; raw dispatch is unavailable";
    emit changed();
    return;
  }
  if (isTableDistributeRowsCommandCi(uno, lowered)) {
    m_tableDistributeRowsState->error = m_error = tr(
        "Use the typed Distribute Rows Evenly API; raw dispatch is unavailable");
    emit changed();
    return;
  }
  if (isTableDistributeColumnsCommandCi(uno, lowered)) {
    m_error = tr(
        "Distribute Columns Evenly is unavailable; raw dispatch is disabled");
    emit changed();
    return;
  }
  if (isTableMergeCommandCi(uno, lowered)) {
    m_error = tr("Merge Table is unavailable; raw dispatch is disabled");
    emit changed();
    return;
  }
  if (lowered == ".uno:converttabletotext") {
    m_tableToTextError = m_error = tr(
        "Use the typed Table to Text API; raw delimiters are unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:converttexttotable") {
    m_textToTableError = m_error = tr(
        "Use the typed Text to Table API; raw arguments are unavailable");
    emit changed();
    return;
  }
  if (lowered == ".uno:converttabletext") {
    m_tableToTextError = m_textToTableError = m_error = tr(
        "Use the typed table conversion APIs; the direction-sensitive raw command is unavailable");
    emit changed();
    return;
  }
  if (isTableStructureCommandCi(uno, lowered)) {
    if (args.isEmpty()) tableStructure(uno, m_epoch);
    else {
      m_error = "Table row/column actions do not accept unverified arguments";
      emit changed(); emit tableStructureRejected(m_error);
    }
    return;
  }
  if (imageAnchorPending()) {
    m_imageAnchorError = m_error =
        "Wait for image anchoring to finish before sending another command";
    emit changed();
    return;
  }
  if (!m_ready)
    return;
  invalidateGraphicContext();
  const auto semantics = commandSemantics(uno);
  if (m_readOnly && semantics != ReadOnly && semantics != Navigation)
    return;
  if (semantics != ReadOnly)
    invalidateBookmarkNavigationSelection();
  const bool trackedCommentHistory =
      (lowered == ".uno:undo" || lowered == ".uno:redo") &&
      m_validatedHistoryBoundary && m_unconfirmedEdits.isEmpty();
  const auto input = reserveInput(inputEpoch, semantics != ReadOnly &&
                                 semantics != Navigation && !trackedCommentHistory);
  if (!input)
    return;
  QMetaObject::invokeMethod(m_engine, [this, uno, args, intent = *input] {
    m_engine->command(uno, args, intent);
  });
}
void DocumentSession::key(int type, int character, int code, quint64 navigationTicket) {
  if (!m_ready || exclusiveDocumentOperationPending() || literalReplacePending())
    return;
  const auto epoch = m_epoch;
  invalidateFindMatch();
  if (type == LOK_KEYEVENT_KEYINPUT)
    invalidateBookmarkNavigationSelection();
  const int base = code & 0x0fff;
  // A modifier by itself carries neither a Writer key nor a character.
  // Keep the graphic target until input can move or change the selection.
  if (type == LOK_KEYEVENT_KEYINPUT && (character || base))
    invalidateGraphicContext();
  if (navigationTicket && (type != LOK_KEYEVENT_KEYINPUT || character || base < 1024 || base > 1031 || (code & 0xc000))) return;
  if (m_readOnly && (character || base == 1280 || base == 1283 || base == 1286))
    return;
  const auto input = reserveInput(epoch, type == LOK_KEYEVENT_KEYINPUT &&
                                  (character || base == 1280 || base == 1283 || base == 1286));
  if (!input)
    return;
  QMetaObject::invokeMethod(m_engine, [this, type, character, code, intent = *input, navigationTicket, epoch] {
    m_engine->key(type, character, code, intent, navigationTicket, epoch);
  });
  expectHistoryAfter(*input);
}
void DocumentSession::mouse(int type, QPoint p, int count, int buttons,
                            int modifiers) {
  const auto epoch = m_epoch;
  const bool continuingFormatPaintbrush =
      m_formatPaintbrushMouseIntent &&
      type != LOK_MOUSEEVENT_MOUSEBUTTONDOWN;
  if ((exclusiveDocumentOperationPending() &&
       !continuingFormatPaintbrush) ||
      literalReplacePending())
    return;
  invalidateFindMatch();
  if (type == LOK_MOUSEEVENT_MOUSEBUTTONDOWN ||
      (type == LOK_MOUSEEVENT_MOUSEMOVE && buttons)) invalidateGraphicContext();
  if (type == LOK_MOUSEEVENT_MOUSEBUTTONDOWN)
    invalidateBookmarkNavigationSelection();
  quint64 intent = m_formatPaintbrushMouseIntent;
  if (m_ready && !m_readOnly && m_formatPaintbrushActive &&
      type == LOK_MOUSEEVENT_MOUSEBUTTONDOWN && (buttons & 1)) {
    const auto input = reserveInput(epoch, true);
    if (!input)
      return;
    intent = *input;
    m_formatPaintbrushMouseIntent = intent;
    m_formatPaintbrushError.clear();
    m_error.clear();
    emit changed();
  }
  if (m_ready && epoch == m_epoch)
    QMetaObject::invokeMethod(m_engine, [=, this] {
      m_engine->mouse(type, p.x(), p.y(), count, buttons, modifiers,
                      intent ? epoch : 0, intent);
    });
}
bool DocumentSession::requestPointerMenu(QPoint twips, quint64 ticket) {
  if (!ticket || !m_ready || m_readOnly || exclusiveDocumentOperationPending() ||
      literalReplacePending() || m_formatPaintbrushActive || formatPaintbrushPending() ||
      !QRect(QPoint(), m_size).contains(twips))
    return false;
  const auto epoch = m_epoch;
  invalidateFindMatch();
  invalidateGraphicContext();
  invalidateBookmarkNavigationSelection();
  if (!m_ready || epoch != m_epoch)
    return false;
  QMetaObject::invokeMethod(m_engine, [this, twips, epoch, ticket] {
    m_engine->requestPointerMenu(twips, epoch, ticket);
  });
  return true;
}
void DocumentSession::composition(int type, const QString &text) {
  if (exclusiveDocumentOperationPending() || literalReplacePending())
    return;
  const auto epoch = m_epoch;
  invalidateFindMatch();
  invalidateGraphicContext();
  if (m_ready && !m_readOnly) {
    if (!text.isEmpty())
      invalidateBookmarkNavigationSelection();
    if (!reserveInput(epoch, !text.isEmpty()))
      return;
    QMetaObject::invokeMethod(
        m_engine, [this, type, text] { m_engine->composition(type, text); });
  }
}
void DocumentSession::paste(const QString &text) {
  if (exclusiveDocumentOperationPending() || literalReplacePending())
    return;
  const auto epoch = m_epoch;
  invalidateFindMatch();
  invalidateGraphicContext();
  if (m_ready && !m_readOnly && !text.isEmpty()) {
    invalidateBookmarkNavigationSelection();
    const auto input = reserveInput(epoch, true);
    if (!input)
      return;
    QMetaObject::invokeMethod(m_engine, [this, text, epoch, intent = *input] {
      m_engine->paste(text.toUtf8(), "text/plain;charset=utf-8", epoch,
                      intent);
    });
    expectHistoryAfter(*input);
  }
}
void DocumentSession::pasteClipboard() {
  if (exclusiveDocumentOperationPending() || literalReplacePending())
    return;
  const auto epoch = m_epoch;
  const auto *current = QGuiApplication::clipboard()->mimeData();
  if (current && current->hasFormat("image/png") &&
      !current->hasText() && !current->hasHtml()) {
    pastePngClipboard(epoch, false);
    return;
  }
  invalidateFindMatch();
  invalidateGraphicContext();
  const auto *data = QGuiApplication::clipboard()->mimeData();
  if (!data || !m_ready || m_readOnly)
    return;
  const QByteArray mime = data->hasHtml()
                              ? QByteArray("text/html")
                              : QByteArray("text/plain;charset=utf-8");
  const auto bytes = (data->hasHtml() ? data->html() : data->text()).toUtf8();
  if (bytes.isEmpty())
    return;
  invalidateBookmarkNavigationSelection();
  const auto input = reserveInput(epoch, true);
  if (!input)
    return;
  QMetaObject::invokeMethod(
      m_engine, [this, bytes, mime, epoch, intent = *input] {
        m_engine->paste(bytes, mime, epoch, intent);
      });
  expectHistoryAfter(*input);
}
bool DocumentSession::pasteImageClipboard(quint64 expectedEpoch) {
  return pastePngClipboard(expectedEpoch, true);
}
bool DocumentSession::pastePngClipboard(quint64 expectedEpoch, bool useWriterDefaultAnchor) {
  if (expectedEpoch != m_epoch)
    return false;
  if (!imageClipboardPasteAvailable()) {
    m_error = tr("Place the text cursor in the body of a writable document before pasting an image.");
    emit changed();
    return false;
  }
  const auto paragraph = m_contextText;
  const auto cursor = m_contextCursor;
  const auto generation = m_textContextGeneration;
  const auto caret = m_caret;
  const auto *data = QGuiApplication::clipboard()->mimeData();
  if (!data || !data->hasFormat("image/png"))
    return false;
  const auto png = data->data("image/png");
  if (expectedEpoch != m_epoch || generation != m_textContextGeneration ||
      caret != m_caret || !imageClipboardPasteAvailable())
    return false;
  if (png.isEmpty() || png.size() > imageClipboardPngLimit) {
    m_error = tr("The clipboard did not provide a valid PNG within 2 MiB.");
    emit changed();
    return false;
  }
  invalidateFindMatch();
  invalidateGraphicContext();
  const auto input = reserveInput(expectedEpoch, true);
  if (!input)
    return false;
  QMetaObject::invokeMethod(m_engine, [this, png, paragraph, cursor, caret,
                                       expectedEpoch, intent = *input, useWriterDefaultAnchor] {
    m_engine->pasteImage(png, paragraph, cursor, caret, expectedEpoch, intent,
                         useWriterDefaultAnchor);
  });
  return true;
}
bool DocumentSession::pastePlainClipboard(quint64 expectedEpoch) {
  if (expectedEpoch != m_epoch || !plainTextPasteAvailable())
    return false;
  const auto *data = QGuiApplication::clipboard()->mimeData();
  if (!data || !data->hasText())
    return false;
  const auto bytes = data->text().toUtf8();
  // Stay well below the 64 MiB protocol-frame boundary after envelope overhead.
  if (bytes.isEmpty() || bytes.size() > 16 * 1024 * 1024)
    return false;
  invalidateFindMatch();
  invalidateGraphicContext();
  invalidateBookmarkNavigationSelection();
  const auto input = reserveInput(expectedEpoch, true);
  if (!input)
    return false;
  QMetaObject::invokeMethod(m_engine, [this, bytes, expectedEpoch, intent = *input] {
    m_engine->paste(bytes, "text/plain;charset=utf-8", expectedEpoch, intent);
  });
  expectHistoryAfter(*input);
  return true;
}
void DocumentSession::cancelImageCopy() {
  m_imageClipboardState.clear();
}

bool DocumentSession::imageCopyAvailable() const {
  return m_ready && !m_readOnly && !m_viewReadOnly && !m_recoveryRequired &&
         m_graphicSelectionKnown && m_graphicSelectionActive &&
         !m_writerGraphicId.isEmpty() && m_graphicGeneration &&
         !exclusiveDocumentOperationPending() && !literalReplacePending();
}

void DocumentSession::copy(bool cut) {
  if (exclusiveDocumentOperationPending() || literalReplacePending())
    return;
  if (!m_writerGraphicId.isEmpty() || (cut && m_graphicSelectionActive)) {
    if (!imageCopyAvailable())
      return;
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this,
            &DocumentSession::cancelImageCopy, Qt::UniqueConnection);
    const auto epoch = m_epoch;
    const auto id = m_writerGraphicId;
    const auto generation = m_graphicGeneration;
    const auto action = cut ? ImageClipboardState::Action::Cut : ImageClipboardState::Action::Copy;
    const auto ticket = m_imageClipboardState.begin(id, generation, action);
    if (!ticket)
      return;
    if (m_error == tr("The selected image could not be copied.")) {
      m_error.clear();
      emit changed();
    }
    QMetaObject::invokeMethod(m_engine, [this, id, generation, epoch, ticket] {
      m_engine->copyImage(id, generation, epoch, ticket);
    });
    return;
  }
  const auto epoch = m_epoch;
  cancelImageCopy();
  if (cut) invalidateFindMatch();
  if (cut) invalidateGraphicContext();
  if (cut) invalidateBookmarkNavigationSelection();
  if (m_ready && (!cut || !m_readOnly)) {
    const auto input = reserveInput(epoch, cut);
    if (!input)
      return;
    QMetaObject::invokeMethod(
        m_engine, [this, cut, intent = *input] { m_engine->copy(cut, intent); });
  }
}
QString DocumentSession::insertionUnavailableReason(quint64 expectedEpoch) const {
  // Diagnostics only: both APIs retain their original availability/epoch gate.
  if (expectedEpoch != m_epoch)
    return "The document changed; choose insertion again";
  if (!m_ready || m_recoveryRequired)
    return "The document is unavailable; insertion was not sent";
  if (m_readOnly)
    return "The document is read-only; insertion was not sent";
  if (savePending() || exportPending())
    return "Wait for saving or export to finish before insertion";
  if (!textContextValid())
    return "Native text context is unavailable; insertion was not sent";
  if (!m_graphicSelectionKnown || m_graphicSelectionActive)
    return "Insertion requires a verified text cursor outside a graphic selection";
  return "Insertion requires a text cursor without a selection";
}
bool DocumentSession::imageWrapAvailable(const QString &uno) const {
  return isImageWrapCommand(uno) && m_imageWrapEnabled.contains(uno) &&
         !m_writerGraphicId.isEmpty() && m_graphicGeneration && m_pendingWrapCommand.isEmpty() &&
         !imageAnchorPending() &&
         m_ready && !m_readOnly && !m_recoveryRequired &&
         !exclusiveDocumentOperationPending() && !savePending() && !exportPending();
}
bool DocumentSession::imageWrap(const QString &uno, quint64 expectedEpoch) {
  if (expectedEpoch != m_epoch || !imageWrapAvailable(uno)) {
    m_error = "Image wrapping requires the current writable image selection and native action";
    emit changed(); emit imageWrapRejected(m_error); return false;
  }
  const auto id = m_writerGraphicId; const auto generation = m_graphicGeneration, epoch = m_epoch;
  m_pendingWrapCommand = uno;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingWrapCommand != uno) return false;
  m_pendingWrapIntent = intent;
  m_error.clear(); emit changed();
  QMetaObject::invokeMethod(m_engine, [this, uno, id, generation, epoch, intent] {
    m_engine->imageWrap(uno, id, generation, epoch, intent);
  });
  QTimer::singleShot(15000, this, [this, epoch, intent] {
    if (epoch != m_epoch || intent != m_pendingWrapIntent) return;
    m_error = "Image wrap has no native acknowledgement; unsaved state remains protected";
    emit changed(); emit imageWrapRejected(m_error);
  });
  return true;
}
bool DocumentSession::imageAnchorAvailable(const QString &uno) const {
  return isImageAnchorCommand(uno) && !m_imageAnchorBlocked &&
      !imageAnchorPending() && m_pendingWrapCommand.isEmpty() &&
      m_ready && m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && !exclusiveDocumentOperationPending() &&
      !savePending() && !exportPending() && m_graphicSelectionKnown &&
      m_graphicSelectionActive && !m_writerGraphicId.isEmpty() &&
      m_graphicGeneration != 0;
}
bool DocumentSession::imageAnchor(const QString &uno, quint64 expectedEpoch,
                                  quint64 expectedGraphicGeneration) {
  const auto reject = [&](const QString &reason) {
    m_imageAnchorError = m_error = reason;
    emit changed();
    emit imageAnchorFinished(m_epoch, expectedGraphicGeneration,
                             m_writerGraphicId, uno, false, reason);
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedGraphicGeneration != m_graphicGeneration ||
      !imageAnchorAvailable(uno))
    return reject(
        "Image anchoring requires the current writable image selection; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_graphicGeneration;
  const auto id = m_writerGraphicId;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingImageAnchorIntent = reservation;
  m_pendingImageAnchorGraphicGeneration = generation;
  m_pendingImageAnchorGraphicId = id;
  m_pendingImageAnchorCommand = uno;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingImageAnchorIntent != reservation)
    return false;
  m_pendingImageAnchorIntent = intent;
  m_imageAnchorError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_graphicGeneration ||
      id != m_writerGraphicId || intent != m_pendingImageAnchorIntent ||
      !m_ready || m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == m_pendingImageAnchorIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingImageAnchorIntent =
          m_pendingImageAnchorGraphicGeneration = 0;
      m_pendingImageAnchorGraphicId.clear();
      m_pendingImageAnchorCommand.clear();
      m_imageAnchorError = m_error =
          "The selected image changed before image anchoring was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_imageAnchorDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine, [this, uno, id, generation, epoch, intent] {
        m_engine->imageAnchor(uno, id, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::imageArrangeAvailable(const QString &uno) const {
  return isImageArrangeCommand(uno) && !m_imageArrangeState->blocked &&
      !imageArrangePending() && m_pendingWrapCommand.isEmpty() &&
      m_imageArrangeState->enabledCommands.contains(uno) &&
      m_ready && m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && !exclusiveDocumentOperationPending() &&
      !savePending() && !exportPending() && m_graphicSelectionKnown &&
      m_graphicSelectionActive && !m_writerGraphicId.isEmpty() &&
      m_graphicGeneration != 0;
}
bool DocumentSession::imageArrange(const QString &uno, quint64 expectedEpoch,
                                   quint64 expectedGraphicGeneration) {
  const auto reject = [&](const QString &reason) {
    m_imageArrangeState->error = m_error = reason;
    emit changed();
    emit imageArrangeFinished(m_epoch, expectedGraphicGeneration,
                              m_writerGraphicId, uno, false, false, reason);
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedGraphicGeneration != m_graphicGeneration ||
      !imageArrangeAvailable(uno))
    return reject(tr(
        "Image arrangement requires the current writable image selection; choose it again"));
  const auto epoch = m_epoch;
  const auto generation = m_graphicGeneration;
  const auto id = m_writerGraphicId;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_imageArrangeState->reserve(generation, id, uno, wasDirty,
                               wasConfirmedDirty, wasValidatedHistory,
                               previousDirtyReason);
  const auto intent = markEdited();
  if (epoch != m_epoch || m_imageArrangeState->intent != reservation)
    return false;
  m_imageArrangeState->intent = intent;
  m_imageArrangeState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_graphicGeneration ||
      id != m_writerGraphicId || intent != m_imageArrangeState->intent ||
      !m_ready || !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || m_imageArrangeState->blocked ||
      !m_graphicSelectionKnown || !m_graphicSelectionActive ||
      !m_imageArrangeState->enabledCommands.contains(uno)) {
    if (epoch == m_epoch && intent == m_imageArrangeState->intent) {
      m_unconfirmedEdits.remove(intent);
      m_imageArrangeState->clearPending();
      m_imageArrangeState->error = m_error = tr(
          "The selected image changed before image arrangement was sent");
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
      emit imageArrangeFinished(epoch, generation, id, uno, false, false,
                                m_imageArrangeState->error);
    }
    return false;
  }
  m_imageArrangeState->deadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine, [this, uno, id, generation, epoch, intent] {
        m_engine->imageArrange(uno, id, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::imageAlignAvailable(const QString &uno) const {
  return isImageAlignCommand(uno) && !m_imageAlignState->blocked &&
      !imageAlignPending() && m_pendingWrapCommand.isEmpty() &&
      (!isImageHorizontalAlignCommand(uno) || !m_graphicAnchorAsChar) &&
      m_ready && m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && !exclusiveDocumentOperationPending() &&
      !savePending() && !exportPending() && m_graphicSelectionKnown &&
      m_graphicSelectionActive && !m_writerGraphicId.isEmpty() &&
      m_graphicGeneration != 0;
}
bool DocumentSession::imageAlignChecked(const QString &uno) const {
  return isImageHorizontalAlignCommand(uno) && m_ready &&
      m_graphicSelectionKnown && m_graphicSelectionActive &&
      !m_writerGraphicId.isEmpty() && m_graphicGeneration != 0 &&
      !m_graphicAnchorAsChar && m_imageAlignState->isChecked(uno);
}
bool DocumentSession::imageAlign(const QString &uno, quint64 expectedEpoch,
                                 quint64 expectedGraphicGeneration) {
  const auto reject = [&](const QString &reason) {
    m_imageAlignState->error = m_error = reason;
    emit changed();
    emit imageAlignFinished(m_epoch, expectedGraphicGeneration,
                            m_writerGraphicId, uno, false, false, reason);
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedGraphicGeneration != m_graphicGeneration ||
      !imageAlignAvailable(uno))
    return reject(tr(
        "Image alignment requires the current writable image selection; choose it again"));
  const auto epoch = m_epoch;
  const auto generation = m_graphicGeneration;
  const auto id = m_writerGraphicId;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_imageAlignState->reserve(generation, id, uno, wasDirty,
                             wasConfirmedDirty, wasValidatedHistory,
                             previousDirtyReason);
  const auto intent = markEdited();
  if (epoch != m_epoch || m_imageAlignState->intent != reservation)
    return false;
  m_imageAlignState->intent = intent;
  m_imageAlignState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_graphicGeneration ||
      id != m_writerGraphicId || intent != m_imageAlignState->intent ||
      !m_ready || !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || m_imageAlignState->blocked ||
      !m_graphicSelectionKnown || !m_graphicSelectionActive ||
      (isImageHorizontalAlignCommand(uno) && m_graphicAnchorAsChar)) {
    if (epoch == m_epoch && intent == m_imageAlignState->intent) {
      m_unconfirmedEdits.remove(intent);
      m_imageAlignState->clearPending();
      m_imageAlignState->error = m_error = tr(
          "The selected image changed before image alignment was sent");
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
      emit imageAlignFinished(epoch, generation, id, uno, false, false,
                              m_imageAlignState->error);
    }
    return false;
  }
  m_imageAlignState->deadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine, [this, uno, id, generation, epoch, intent] {
        m_engine->imageAlign(uno, id, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::resizeImage(int handle, QPoint start, QPoint end,
                                  quint64 expectedEpoch,
                                  quint64 expectedGraphicGeneration,
                                  const QString &expectedGraphicId) {
  const auto reject = [&](const QString &reason) {
    m_imageResizeError = m_error = reason;
    emit changed();
    emit imageResizeFinished(m_epoch, expectedGraphicGeneration,
                             expectedGraphicId, m_graphicBounds, false,
                             reason);
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedGraphicGeneration != m_graphicGeneration ||
      expectedGraphicId != m_writerGraphicId || !imageResizeAvailable() ||
      handle < 1 || handle > 8 || m_graphicHandles.size() != 8 ||
      m_graphicHandles.at(handle - 1).toPoint() != start || end == start)
    return reject(tr(
        "Image resizing requires the current writable image and native handle; select it again"));
  const auto epoch = m_epoch;
  const auto generation = m_graphicGeneration;
  const auto id = m_writerGraphicId;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingImageResizeIntent = reservation;
  m_pendingImageResizeGraphicGeneration = generation;
  m_pendingImageResizeGraphicId = id;
  m_pendingImageResizeHandle = handle;
  m_pendingImageResizeStart = start;
  m_pendingImageResizeEnd = end;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingImageResizeIntent != reservation)
    return false;
  m_pendingImageResizeIntent = intent;
  m_imageResizeError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_graphicGeneration ||
      id != m_writerGraphicId || intent != m_pendingImageResizeIntent ||
      !m_ready || m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == m_pendingImageResizeIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingImageResizeIntent =
          m_pendingImageResizeGraphicGeneration = 0;
      m_pendingImageResizeGraphicId.clear();
      m_pendingImageResizeHandle = 0;
      m_pendingImageResizeStart = m_pendingImageResizeEnd = {};
      m_imageResizeError = m_error =
          tr("The selected image changed before resizing was sent");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  QMetaObject::invokeMethod(
      m_engine,
      [this, id, generation, handle, start, end, epoch, intent] {
        m_engine->resizeImage(id, generation, handle, start, end, epoch,
                              intent);
      });
  QTimer::singleShot(17000, this, [this, epoch, intent] {
    if (epoch != m_epoch || intent != m_pendingImageResizeIntent)
      return;
    const auto generation = m_pendingImageResizeGraphicGeneration;
    const auto id = m_pendingImageResizeGraphicId;
    m_pendingImageResizeIntent =
        m_pendingImageResizeGraphicGeneration = 0;
    m_pendingImageResizeGraphicId.clear();
    m_pendingImageResizeHandle = 0;
    m_pendingImageResizeStart = m_pendingImageResizeEnd = {};
    m_imageResizeBlocked = true;
    m_imageResizeError = m_error = tr(
        "Image resizing confirmation timed out; reopen before retrying. Unsaved state remains protected");
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
    emit changed();
    emit imageResizeFinished(epoch, generation, id, m_graphicBounds, false,
                             m_imageResizeError);
  });
  return true;
}
bool DocumentSession::tableStructureAvailable(const QString &uno) const {
  return isTableStructureCommand(uno) && m_tableCommandsEnabled.contains(uno) &&
         m_pendingTableCommand.isEmpty() && tableInsertionAvailable();
}
bool DocumentSession::tableStructure(const QString &uno, quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_error = reason; emit changed(); emit tableStructureRejected(reason); return false;
  };
  if (expectedEpoch != m_epoch || !tableInsertionAvailable())
    return reject(insertionUnavailableReason(expectedEpoch));
  if (!tableStructureAvailable(uno) || m_contextText.size() > 65536)
    return reject("The native table action is unavailable or already pending");
  const auto text = m_contextText; const auto cursor = m_contextCursor;
  const auto epoch = m_epoch;
  // One structural request at a time. No optimistic native state or duplicate
  // queue; a native result/rejection, document reset or helper exit releases it.
  m_pendingTableCommand = uno;
  const auto intent = m_pendingTableIntent = markEdited();
  m_error.clear(); emit changed();
  QMetaObject::invokeMethod(m_engine, [this, uno, text, cursor, epoch, intent] {
    m_engine->tableStructure(uno, text, cursor, epoch, intent);
  });
  QTimer::singleShot(15000, this, [this, epoch, intent] {
    if (epoch != m_epoch || intent != m_pendingTableIntent) return;
    m_error = "Table action has no native acknowledgement; unsaved state remains protected";
    // A late native result may still arrive. Do not retry or clear dirty on a
    // timeout: keep this action fenced until acknowledgement/close/recovery.
    emit changed(); emit tableStructureRejected(m_error);
  });
  return true;
}
bool DocumentSession::splitTableCellAvailable() const {
  return m_tableCommandsEnabled.contains(".uno:SplitCell") &&
      !m_splitTableCellBlocked && !splitTableCellPending() &&
      m_tableContextValid && m_tableContextGeneration && m_contextNoSelection &&
      tableInsertionAvailable();
}
bool DocumentSession::splitTableAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly &&
      !m_viewReadOnly && !m_recoveryRequired &&
      m_tableCommandsEnabled.contains(".uno:SplitTable") &&
      !m_tableSplitState->blocked && !splitTablePending() &&
      !savePending() && !exportPending() && !findPending() &&
      !literalReplacePending() && !pageNavigationPending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
      m_unconfirmedEdits.isEmpty() && m_tableContextValid &&
      m_tableContextGeneration != 0 && m_tableRows >= 2 &&
      m_tableColumns >= 1 && m_tableRow >= 1 && m_tableRow < m_tableRows &&
      m_tableColumn >= 0 && m_tableColumn < m_tableColumns &&
      m_contextNoSelection && textContextValid() &&
      m_graphicSelectionKnown && !m_graphicSelectionActive;
}
bool DocumentSession::splitTable(
    int mode, quint64 expectedEpoch, quint64 expectedTableGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableSplitState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (!isValidSplitTableMode(mode))
    return reject(tr("Split Table requires a valid split mode"));
  if (expectedEpoch != m_epoch || !expectedTableGeneration ||
      expectedTableGeneration != m_tableContextGeneration ||
      !splitTableAvailable() || m_contextText.size() > 65536)
    return reject(tr(
        "Split Table requires the current writable single-level table cell at row 2 or below; choose it again"));

  const auto epoch = m_epoch;
  const auto generation = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_tableSplitState->reserve(generation, mode, wasDirty, wasConfirmedDirty,
                             wasValidatedHistory, previousDirtyReason);
  const auto intent = markEdited();
  if (epoch != m_epoch || m_tableSplitState->intent != reservation)
    return false;
  m_tableSplitState->intent = intent;
  m_tableSplitState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_tableContextGeneration ||
      intent != m_tableSplitState->intent || !m_ready ||
      !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || m_tableSplitState->blocked ||
      context != m_contextText || cursor != m_contextCursor ||
      row != m_tableRow || column != m_tableColumn || rows != m_tableRows ||
      columns != m_tableColumns || m_tableRow < 1 || m_tableRows < 2 ||
      !m_contextNoSelection || !textContextValid() ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      !m_tableCommandsEnabled.contains(".uno:SplitTable")) {
    if (epoch == m_epoch && intent == m_tableSplitState->intent) {
      m_unconfirmedEdits.remove(intent);
      m_tableSplitState->clearPending();
      m_tableSplitState->error = m_error = tr(
          "The table cell changed before Split Table was sent");
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_tableSplitState->deadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, mode, context, cursor, row, column, rows, columns, generation,
       epoch, intent] {
        m_engine->splitTable(mode, context, cursor, row, column, rows, columns,
                             generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::tableDistributeRowsAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly &&
      !m_viewReadOnly && !m_recoveryRequired &&
      m_tableCommandsEnabled.contains(".uno:SplitCell") &&
      !m_tableDistributeRowsState->blocked && !tableDistributeRowsPending() &&
      !savePending() && !exportPending() && !findPending() &&
      !literalReplacePending() && !pageNavigationPending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
      m_unconfirmedEdits.isEmpty() && m_tableContextValid &&
      m_tableContextGeneration != 0 && m_tableRows >= 2 &&
      m_tableColumns >= 1 && m_tableRow >= 0 && m_tableRow < m_tableRows &&
      m_tableColumn >= 0 && m_tableColumn < m_tableColumns &&
      m_nativeTextSelectionActive &&
      m_tableDistributeRowsState->multiRowSelected && textContextValid() &&
      m_graphicSelectionKnown && !m_graphicSelectionActive;
}
bool DocumentSession::distributeTableRows(quint64 expectedEpoch,
                                          quint64 expectedTableGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableDistributeRowsState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedTableGeneration ||
      expectedTableGeneration != m_tableContextGeneration ||
      !tableDistributeRowsAvailable() || m_contextText.size() > 65536)
    return reject(tr(
        "Distribute Rows Evenly requires a writable single-level table with at least two selected rows"));

  const auto epoch = m_epoch;
  const auto generation = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_tableDistributeRowsState->reserve(generation, wasDirty, wasConfirmedDirty,
                                      wasValidatedHistory, previousDirtyReason);
  const auto intent = markEdited();
  if (epoch != m_epoch || m_tableDistributeRowsState->intent != reservation)
    return false;
  m_tableDistributeRowsState->intent = intent;
  m_tableDistributeRowsState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_tableContextGeneration ||
      intent != m_tableDistributeRowsState->intent || !m_ready ||
      !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || m_tableDistributeRowsState->blocked ||
      context != m_contextText || cursor != m_contextCursor ||
      row != m_tableRow || column != m_tableColumn || rows != m_tableRows ||
      columns != m_tableColumns || m_tableRows < 2 ||
      !m_nativeTextSelectionActive ||
      !m_tableDistributeRowsState->multiRowSelected || !textContextValid() ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell")) {
    if (epoch == m_epoch && intent == m_tableDistributeRowsState->intent) {
      m_unconfirmedEdits.remove(intent);
      m_tableDistributeRowsState->clearPending();
      m_tableDistributeRowsState->error = m_error = tr(
          "The table context changed before Distribute Rows Evenly was sent");
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_tableDistributeRowsState->deadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, context, cursor, row, column, rows, columns, generation, epoch,
       intent] {
        m_engine->distributeTableRows(context, cursor, row, column, rows,
                                      columns, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::splitTableCell(
    int amount, bool horizontal, bool proportional, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_splitTableCellError = m_error = reason;
    emit changed();
    return false;
  };
  if (amount < 2 || amount > 20 || (!horizontal && proportional))
    return reject(
        "Split Cells accepts 2–20 cells; equal proportions apply only horizontally");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_tableContextGeneration ||
      !splitTableCellAvailable() || m_contextText.size() > 65536)
    return reject(
        "Split Cells requires the current writable single-level table cell; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingSplitCellIntent = reservation;
  m_pendingSplitCellContextGeneration = generation;
  m_pendingSplitCellAmount = amount;
  m_pendingSplitCellHorizontal = horizontal;
  m_pendingSplitCellProportional = proportional;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingSplitCellIntent != reservation)
    return false;
  m_pendingSplitCellIntent = intent;
  m_splitTableCellError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_tableContextGeneration ||
      intent != m_pendingSplitCellIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingSplitCellIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingSplitCellIntent =
          m_pendingSplitCellContextGeneration = 0;
      m_pendingSplitCellAmount = 0;
      m_pendingSplitCellHorizontal = true;
      m_pendingSplitCellProportional = false;
      m_splitTableCellError = m_error =
          "The table cell changed before Split Cells was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_splitTableCellDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, amount, horizontal, proportional, context, cursor, row, column,
       rows, columns, generation, epoch, intent] {
        m_engine->splitTableCell(amount, horizontal, proportional, context,
                                 cursor, row, column, rows, columns,
                                 generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::tableLayoutAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && !m_tableLayoutState->blocked &&
      !savePending() && !exportPending() && !findPending() &&
      !literalReplacePending() && !tableSelectionPending() &&
      !exclusiveDocumentOperationPending() && m_tableCommandsEnabled.contains(".uno:SplitCell") &&
      m_graphicSelectionKnown && !m_graphicSelectionActive && m_contextNoSelection &&
      textContextValid() && tableContextGeneration() != 0;
}

bool DocumentSession::requestTableLayout(quint64 epoch, quint64 generation) {
  auto *state = m_tableLayoutState;
  if (epoch != m_epoch || generation != tableContextGeneration() ||
      !tableLayoutAvailable()) {
    state->error = m_error = tr("Table Properties needs the current writable table cell");
    emit changed();
    return false;
  }
  const auto ticket = state->preparation.begin(epoch, generation);
  if (!ticket)
    return false;
  state->generation = generation;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != tableContextGeneration() || !m_ready ||
      state->preparation.pendingTicket() != ticket) {
    if (epoch == m_epoch && state->preparation.pendingTicket() == ticket) {
      state->preparation.reset();
      state->error = m_error = tr("The table cell changed before Table Properties opened");
      emit changed();
    }
    return false;
  }
  const TableLayoutCellContext cell{generation, m_tableRow, m_tableColumn,
                                    m_tableRows, m_tableColumns, m_contextText,
                                    m_contextCursor};
  state->deadline->start(25000);
  QMetaObject::invokeMethod(m_engine, [this, cell, epoch, ticket] {
    m_engine->requestTableLayout(cell, epoch, ticket);
  });
  return true;
}

bool DocumentSession::updateTableLayout(
    int alignment, int widthHundredths, quint64 epoch, quint64 generation,
    quint64 preparationTicket) {
  return applyTableLayoutChange(static_cast<TableHorizontalAlignment>(alignment),
                                widthHundredths, -1, epoch, generation,
                                preparationTicket);
}

bool DocumentSession::resizeTableColumn(
    int column, int widthHundredths, quint64 epoch, quint64 generation,
    quint64 preparationTicket) {
  return applyTableLayoutChange(std::nullopt, widthHundredths, column, epoch,
                                generation, preparationTicket);
}

bool DocumentSession::applyTableLayoutChange(
    std::optional<TableHorizontalAlignment> alignment, int widthHundredths,
    int column, quint64 epoch, quint64 generation, quint64 preparationTicket) {
  auto *state = m_tableLayoutState;
  const auto reject = [&](const QString &error) {
    state->error = m_error = error;
    emit changed();
    return false;
  };
  if (epoch != m_epoch || generation != tableContextGeneration() ||
      !tableLayoutAvailable())
    return reject(tr("Table Properties needs the current writable table cell"));
  if (!alignment && (column < 0 || column >= 2 || m_tableColumns != 2))
    return reject(tr("Table Properties needs the current writable table cell"));
  const auto original = state->preparation.take(epoch, generation,
      preparationTicket, alignment, widthHundredths, column);
  if (!original)
    return reject(tr("The table layout is unchanged or its prepared values expired"));
  const auto target = alignment.value_or(original->alignment);
  state->original = original;
  state->alignment = target;
  state->width = widthHundredths;
  state->column = column;
  state->generation = generation;
  state->preparationTicket = preparationTicket;
  state->wasDirty = m_dirty;
  state->wasConfirmedDirty = m_confirmedDirty;
  state->hadValidatedHistory = m_validatedHistoryBoundary;
  state->dirtyReason = m_dirtyReason;
  const auto reservation = std::numeric_limits<quint64>::max();
  state->intent = reservation;
  const auto intent = markEdited();
  if (epoch != m_epoch || state->intent != reservation)
    return false;
  state->intent = intent;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != tableContextGeneration() ||
      intent != state->intent || !m_ready || m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == state->intent) {
      restoreUnsentTableLayout();
      return reject(tr("The table cell changed before the layout edit was sent"));
    }
    return false;
  }
  const TableLayoutCellContext cell{generation, m_tableRow, m_tableColumn,
                                    m_tableRows, m_tableColumns, m_contextText,
                                    m_contextCursor};
  state->deadline->start(35000);
  QMetaObject::invokeMethod(m_engine,
      [this, cell, original = *original, target, widthHundredths, column, epoch, intent] {
    m_engine->updateTableLayout(cell, original, target, widthHundredths,
                                column, epoch, intent);
  });
  return true;
}

void DocumentSession::restoreUnsentTableLayout() {
  auto *state = m_tableLayoutState;
  m_unconfirmedEdits.remove(state->intent);
  m_confirmedDirty = state->wasConfirmedDirty;
  m_dirty = state->wasDirty || !m_unconfirmedEdits.isEmpty();
  m_validatedHistoryBoundary = state->hadValidatedHistory;
  m_dirtyReason = state->dirtyReason;
  if (m_unconfirmedEdits.isEmpty())
    m_visualEditPending = false;
  if (!savePending())
    m_lifecycle = m_dirty ? Editing : DocumentOpen;
  state->reset();
}

void DocumentSession::failTableLayout(const QString &error) {
  auto *state = m_tableLayoutState;
  const auto epoch = m_epoch;
  const auto generation = state->generation;
  const auto pending = state->preparation.pendingTicket();
  const auto ticket = state->preparationTicket;
  const bool editing = state->intent != 0;
  state->reset();
  state->blocked = true;
  state->error = m_error = error;
  if (editing) {
    m_dirty = true;
    m_ready = false;
    m_recoveryRequired = true;
    m_lifecycle = TimedOut;
  }
  emit changed();
  if (pending)
    emit tableLayoutPrepared(epoch, generation, pending, {}, false, error);
  if (editing)
    emit tableLayoutUpdated(epoch, generation, ticket, {}, false, error);
}
bool DocumentSession::tableBorderAvailable() const {
  // SplitCell's native enabled state is the conservative Writer-table-shell
  // signal available through this pinned LOK. The border slot itself exposes
  // a complex item rather than a reliable scalar state callback.
  return m_tableCommandsEnabled.contains(".uno:SplitCell") &&
      !m_tableBorderBlocked && !tableBorderPending() &&
      m_tableContextValid && m_tableContextGeneration && m_contextNoSelection &&
      tableInsertionAvailable();
}
bool DocumentSession::setTableBorder(
    const QString &preset, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableBorderError = m_error = reason;
    emit changed();
    return false;
  };
  if (!isTableBorderPreset(preset))
    return reject("Table Borders requires an official single-cell preset");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_tableContextGeneration ||
      !tableBorderAvailable() || m_contextText.size() > 65536)
    return reject(
        "Table Borders requires the current writable ordinary table cell; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableBorderIntent = reservation;
  m_pendingTableBorderContextGeneration = generation;
  m_pendingTableBorderPreset = preset;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingTableBorderIntent != reservation)
    return false;
  m_pendingTableBorderIntent = intent;
  m_tableBorderError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_tableContextGeneration ||
      intent != m_pendingTableBorderIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingTableBorderIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableBorderIntent =
          m_pendingTableBorderContextGeneration = 0;
      m_pendingTableBorderPreset.clear();
      m_tableBorderError = m_error =
          "The table cell changed before Table Borders was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableBorderDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, preset, context, cursor, row, column, rows, columns, generation,
       epoch, intent] {
        m_engine->setTableBorder(preset, context, cursor, row, column, rows,
                                 columns, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::tableCellBackgroundAvailable() const {
  // SplitCell's native enabled state is the conservative Writer-table-shell
  // signal available through this pinned LOK. The color slot's callback does
  // not reliably restore the saved cell color after Redo or reopen, so this
  // availability contract does not claim a readable current color.
  return m_tableCommandsEnabled.contains(".uno:SplitCell") &&
      !m_tableCellBackgroundBlocked && !tableCellBackgroundPending() &&
      m_tableContextValid && m_tableContextGeneration && m_contextNoSelection &&
      tableInsertionAvailable();
}
bool DocumentSession::setTableCellBackground(
    const QString &requestedColor, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto color = canonicalTableCellBackground(requestedColor);
  const auto reject = [&](const QString &reason) {
    m_tableCellBackgroundError = m_error = reason;
    emit changed();
    return false;
  };
  if (color.isEmpty())
    return reject(
        "Cell Background requires No Fill or a six-digit RGB color");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_tableContextGeneration ||
      !tableCellBackgroundAvailable() || m_contextText.size() > 65536)
    return reject(
        "Cell Background requires the current writable ordinary table cell; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableCellBackgroundIntent = reservation;
  m_pendingTableCellBackgroundContextGeneration = generation;
  m_pendingTableCellBackgroundColor = color;
  const auto intent = markEdited();
  if (epoch != m_epoch ||
      m_pendingTableCellBackgroundIntent != reservation)
    return false;
  m_pendingTableCellBackgroundIntent = intent;
  m_tableCellBackgroundError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_tableContextGeneration ||
      intent != m_pendingTableCellBackgroundIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingTableCellBackgroundIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableCellBackgroundIntent =
          m_pendingTableCellBackgroundContextGeneration = 0;
      m_pendingTableCellBackgroundColor.clear();
      m_tableCellBackgroundError = m_error =
          "The table cell changed before Cell Background was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableCellBackgroundDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, color, context, cursor, row, column, rows, columns, generation,
       epoch, intent] {
        m_engine->setTableCellBackground(
            color, context, cursor, row, column, rows, columns, generation,
            epoch, intent);
      });
  return true;
}
bool DocumentSession::tableCellVerticalAlignmentAvailable() const {
  // Pinned LOK exposes no bool state callback/command-values for the three
  // official slots. SplitCell's enabled payload plus the revalidated ordinary
  // cell identity is the conservative availability contract; v1 is action-only.
  return m_tableCommandsEnabled.contains(".uno:SplitCell") &&
      !m_tableCellVerticalAlignmentBlocked &&
      !tableCellVerticalAlignmentPending() && m_tableContextValid &&
      m_tableContextGeneration && m_contextNoSelection &&
      tableInsertionAvailable();
}
bool DocumentSession::setTableCellVerticalAlignment(
    const QString &alignment, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto uno = tableCellVerticalAlignmentUno(alignment);
  const auto reject = [&](const QString &reason) {
    m_tableCellVerticalAlignmentError = m_error = reason;
    emit changed();
    return false;
  };
  if (uno.isEmpty())
    return reject(
        "Cell vertical alignment requires Top, Center, or Bottom");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_tableContextGeneration ||
      !tableCellVerticalAlignmentAvailable() || m_contextText.size() > 65536)
    return reject(
        "Cell vertical alignment requires the current writable ordinary table cell; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableCellVerticalAlignmentIntent = reservation;
  m_pendingTableCellVerticalAlignmentContextGeneration = generation;
  m_pendingTableCellVerticalAlignment = alignment;
  const auto intent = markEdited();
  if (epoch != m_epoch ||
      m_pendingTableCellVerticalAlignmentIntent != reservation)
    return false;
  m_pendingTableCellVerticalAlignmentIntent = intent;
  m_tableCellVerticalAlignmentError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_tableContextGeneration ||
      intent != m_pendingTableCellVerticalAlignmentIntent || !m_ready ||
      m_readOnly) {
    if (epoch == m_epoch &&
        intent == m_pendingTableCellVerticalAlignmentIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableCellVerticalAlignmentIntent =
          m_pendingTableCellVerticalAlignmentContextGeneration = 0;
      m_pendingTableCellVerticalAlignment.clear();
      m_tableCellVerticalAlignmentError = m_error =
          "The table cell changed before vertical alignment was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableCellVerticalAlignmentDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, alignment, context, cursor, row, column, rows, columns,
       generation, epoch, intent] {
        m_engine->setTableCellVerticalAlignment(
            alignment, context, cursor, row, column, rows, columns,
            generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::tableToTextAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly &&
      !m_viewReadOnly && !m_recoveryRequired &&
      m_tableCommandsEnabled.contains(".uno:SplitCell") &&
      !m_tableToTextBlocked && !tableToTextPending() &&
      !savePending() && !exportPending() && !findPending() &&
      !literalReplacePending() && !pageNavigationPending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
      m_unconfirmedEdits.isEmpty() && m_tableContextValid &&
      m_tableContextGeneration && m_tableRows > 0 && m_tableColumns > 0 &&
      m_tableRow >= 0 && m_tableRow < m_tableRows && m_tableColumn >= 0 &&
      m_tableColumn < m_tableColumns && m_contextNoSelection &&
      textContextValid() && m_graphicSelectionKnown &&
      !m_graphicSelectionActive;
}
bool DocumentSession::convertTableToText(
    const QString &delimiter, quint64 expectedEpoch,
    quint64 expectedTableGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableToTextError = m_error = reason;
    emit changed();
    return false;
  };
  if (delimiter != QStringLiteral("\t"))
    return reject(tr("Table to Text v1 accepts only the tab delimiter"));
  if (expectedEpoch != m_epoch || !expectedTableGeneration ||
      expectedTableGeneration != m_tableContextGeneration ||
      !tableToTextAvailable() || m_contextText.size() > 65536)
    return reject(tr(
        "Table to Text requires the current writable ordinary single-level table cell; choose it again"));

  const auto epoch = m_epoch;
  const auto generation = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;
  // Reserve ownership before markEdited() emits changed. Reentrant UI cannot
  // queue another conversion against the same table identity.
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableToTextIntent = reservation;
  m_pendingTableToTextContextGeneration = generation;
  m_pendingTableToTextDelimiter = delimiter;
  m_pendingTableToTextWasDirty = wasDirty;
  m_pendingTableToTextWasConfirmedDirty = wasConfirmedDirty;
  m_pendingTableToTextValidatedHistoryBoundary = wasValidatedHistory;
  m_pendingTableToTextNoMutationObserved = false;
  m_pendingTableToTextDirtyReason = previousDirtyReason;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingTableToTextIntent != reservation)
    return false;
  m_pendingTableToTextIntent = intent;
  m_tableToTextError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_tableContextGeneration ||
      intent != m_pendingTableToTextIntent || !m_ready ||
      !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || context != m_contextText ||
      cursor != m_contextCursor || row != m_tableRow ||
      column != m_tableColumn || rows != m_tableRows ||
      columns != m_tableColumns || !m_contextNoSelection ||
      !textContextValid() || !m_graphicSelectionKnown ||
      m_graphicSelectionActive ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell")) {
    if (epoch == m_epoch && intent == m_pendingTableToTextIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableToTextIntent =
          m_pendingTableToTextContextGeneration = 0;
      m_pendingTableToTextDelimiter.clear();
      m_pendingTableToTextWasDirty = false;
      m_pendingTableToTextWasConfirmedDirty = false;
      m_pendingTableToTextValidatedHistoryBoundary = false;
      m_pendingTableToTextNoMutationObserved = false;
      m_pendingTableToTextDirtyReason.clear();
      m_tableToTextError = m_error = tr(
          "The table cell changed before Table to Text was sent");
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_tableToTextDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, delimiter, context, cursor, row, column, rows, columns,
       generation, epoch, intent] {
        m_engine->convertTableToText(delimiter, context, cursor, row, column,
                                     rows, columns, generation, epoch,
                                     intent);
      });
  return true;
}
bool DocumentSession::textToTableAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly &&
      !m_viewReadOnly && !m_recoveryRequired &&
      !m_textToTableBlocked && !textToTablePending() &&
      !savePending() && !exportPending() && !findPending() &&
      !literalReplacePending() && !pageNavigationPending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
      m_unconfirmedEdits.isEmpty() && m_nativeTextSelectionActive &&
      !m_tableContextValid && textContextValid() &&
      m_contextText.size() <= 65536 && m_graphicSelectionKnown &&
      !m_graphicSelectionActive && m_redlineCatalogueGeneration &&
      m_redlineCatalogueError.isEmpty() && m_redlines.isEmpty();
}
bool DocumentSession::prepareTextToTable(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_textToTableError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !textToTableAvailable())
    return reject(tr(
        "Text to Table requires the current writable native text selection outside a table; choose it again"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_selectionValid ? m_contextAnchor : -1;
  clearTextToTablePreparation();
  auto ticket = ++m_nextTextToTableCaptureTicket;
  if (!ticket)
    ticket = ++m_nextTextToTableCaptureTicket;
  m_pendingTextToTableCaptureTicket = ticket;
  m_pendingTextToTableCaptureGeneration = generation;
  m_textToTableError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != m_pendingTextToTableCaptureTicket || !m_ready ||
      !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || !m_nativeTextSelectionActive ||
      !textContextValid() || m_tableContextValid ||
      context != m_contextText || cursor != m_contextCursor ||
      anchor != (m_selectionValid ? m_contextAnchor : -1) ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      !m_redlineCatalogueGeneration ||
      !m_redlineCatalogueError.isEmpty() || !m_redlines.isEmpty()) {
    if (epoch == m_epoch && ticket == m_pendingTextToTableCaptureTicket) {
      clearTextToTablePreparation();
      m_textToTableError = m_error = tr(
          "The text selection changed before Text to Table preparation was sent");
      emit changed();
    }
    return false;
  }
  m_textToTableCaptureDeadline->start(10000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, context, cursor, anchor, generation, epoch, ticket] {
        m_engine->captureTextSelectionIdentity(
            context, cursor, anchor, generation, epoch, ticket);
      });
  return true;
}
bool DocumentSession::convertTextToTable(
    quint64 expectedEpoch, quint64 expectedContextGeneration,
    quint64 expectedSelectionTicket) {
  const auto reject = [&](const QString &reason) {
    m_textToTableError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !expectedSelectionTicket ||
      expectedSelectionTicket != m_preparedTextToTableSelectionTicket ||
      expectedContextGeneration !=
          m_preparedTextToTableContextGeneration ||
      m_preparedTextToTableSelectionSha256.size() != 32 ||
      m_preparedTextToTableSelectionUtf8Bytes < 1 ||
      m_preparedTextToTableSelectionUtf8Bytes > 65536 ||
      !textToTableAvailable())
    return reject(tr(
        "Text to Table requires the prepared current text selection; choose it again"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto ticket = m_preparedTextToTableSelectionTicket;
  const auto sha256 = m_preparedTextToTableSelectionSha256;
  const int utf8Bytes = m_preparedTextToTableSelectionUtf8Bytes;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_selectionValid ? m_contextAnchor : -1;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;

  // Reserve ownership before any signal-emitting invalidation or markEdited().
  // Reentrant UI cannot reuse the captured native selection identity.
  const auto reservation = std::numeric_limits<quint64>::max();
  clearTextToTablePreparation();
  m_pendingTextToTableIntent = reservation;
  m_pendingTextToTableContextGeneration = generation;
  m_pendingTextToTableSelectionTicket = ticket;
  m_pendingTextToTableWasDirty = wasDirty;
  m_pendingTextToTableWasConfirmedDirty = wasConfirmedDirty;
  m_pendingTextToTableValidatedHistoryBoundary = wasValidatedHistory;
  m_pendingTextToTableNoMutationObserved = false;
  m_pendingTextToTableDirtyReason = previousDirtyReason;
  invalidateFindMatch();
  invalidateBookmarkNavigationSelection();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      m_pendingTextToTableIntent != reservation || !m_ready ||
      !m_nativeTextSelectionActive || !textContextValid() ||
      m_tableContextValid || context != m_contextText ||
      cursor != m_contextCursor ||
      anchor != (m_selectionValid ? m_contextAnchor : -1) ||
      !m_redlineCatalogueGeneration ||
      !m_redlineCatalogueError.isEmpty() || !m_redlines.isEmpty()) {
    if (epoch == m_epoch && m_pendingTextToTableIntent == reservation) {
      clearTextToTableConversion();
      m_textToTableError = m_error = tr(
          "The text selection changed before Text to Table was reserved");
      emit changed();
    }
    return false;
  }
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingTextToTableIntent != reservation)
    return false;
  m_pendingTextToTableIntent = intent;
  m_textToTableError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingTextToTableIntent || !m_ready ||
      !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || !m_nativeTextSelectionActive ||
      !textContextValid() || m_tableContextValid ||
      context != m_contextText || cursor != m_contextCursor ||
      anchor != (m_selectionValid ? m_contextAnchor : -1) ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      !m_redlineCatalogueGeneration ||
      !m_redlineCatalogueError.isEmpty() || !m_redlines.isEmpty()) {
    if (epoch == m_epoch && intent == m_pendingTextToTableIntent) {
      m_unconfirmedEdits.remove(intent);
      clearTextToTableConversion();
      m_textToTableError = m_error = tr(
          "The text selection changed before Text to Table was sent");
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_textToTableDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, sha256, utf8Bytes, context, cursor, anchor, generation, epoch,
       intent] {
        m_engine->convertTextToTable(sha256, utf8Bytes, context, cursor,
                                     anchor, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::sortContextCurrent(
    const QString &mode, quint64 generation) const {
  const bool table = mode == QStringLiteral("table");
  return (mode == QStringLiteral("text") || table) && generation &&
      generation == m_textContextGeneration && m_ready &&
      m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && m_nativeTextSelectionActive &&
      textContextValid() && m_graphicSelectionKnown &&
      !m_graphicSelectionActive &&
      (table ? m_tableContextValid : !m_tableContextValid) &&
      m_redlineCatalogueGeneration && m_redlineCatalogueError.isEmpty() &&
      m_redlines.isEmpty();
}
bool DocumentSession::sortAvailable(const QString &mode) const {
  return !m_sortBlocked && !sortPending() &&
      !savePending() && !exportPending() && !findPending() &&
      !literalReplacePending() && !tableSelectionPending() &&
      !exclusiveDocumentOperationPending() && m_unconfirmedEdits.isEmpty() &&
      sortContextCurrent(mode, m_textContextGeneration);
}
bool DocumentSession::prepareSortSelection(
    const QString &mode, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_sortError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !sortAvailable(mode))
    return reject(tr(
        "Sort requires the current writable text or table selection"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_selectionValid ? m_contextAnchor : -1;
  const int row = mode == QStringLiteral("table") ? m_tableRow : -1;
  const int column = mode == QStringLiteral("table") ? m_tableColumn : -1;
  const int rows = mode == QStringLiteral("table") ? m_tableRows : 0;
  const int columns = mode == QStringLiteral("table") ? m_tableColumns : 0;
  const quint64 tableGeneration =
      mode == QStringLiteral("table") ? m_tableContextGeneration : 0;
  clearSortPreparation();
  auto ticket = ++m_nextSortCaptureTicket;
  if (!ticket)
    ticket = ++m_nextSortCaptureTicket;
  m_pendingSortCaptureTicket = ticket;
  m_pendingSortCaptureGeneration = generation;
  m_pendingSortCaptureMode = mode;
  m_sortError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != m_pendingSortCaptureTicket || !m_ready ||
      !sortContextCurrent(mode, generation)) {
    if (epoch == m_epoch && ticket == m_pendingSortCaptureTicket) {
      clearSortPreparation();
      m_sortError = m_error = tr(
          "The selection changed before Sort preparation was sent");
      emit changed();
    }
    return false;
  }
  m_sortCaptureDeadline->start(10000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, mode, context, cursor, anchor, row, column, rows, columns,
       generation, tableGeneration, epoch, ticket] {
        m_engine->captureSortSelectionIdentity(
            mode, context, cursor, anchor, row, column, rows, columns,
            generation, tableGeneration, epoch, ticket);
      });
  return true;
}
bool DocumentSession::sortSelection(
    const QString &mode, bool descending, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedSelectionTicket) {
  const auto reject = [&](const QString &reason) {
    m_sortError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !expectedSelectionTicket ||
      expectedSelectionTicket != m_preparedSortSelectionTicket ||
      expectedContextGeneration != m_preparedSortContextGeneration ||
      mode != m_preparedSortMode ||
      m_preparedSortSelectionSha256.size() != 32 ||
      m_preparedSortSelectionUtf8Bytes < 1 ||
      m_preparedSortSelectionUtf8Bytes > 65536 || !sortAvailable(mode))
    return reject(tr(
        "Sort requires the prepared current selection; choose it again"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto ticket = m_preparedSortSelectionTicket;
  const auto sha256 = m_preparedSortSelectionSha256;
  const int utf8Bytes = m_preparedSortSelectionUtf8Bytes;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_selectionValid ? m_contextAnchor : -1;
  const int row = mode == QStringLiteral("table") ? m_tableRow : -1;
  const int column = mode == QStringLiteral("table") ? m_tableColumn : -1;
  const int rows = mode == QStringLiteral("table") ? m_tableRows : 0;
  const int columns = mode == QStringLiteral("table") ? m_tableColumns : 0;
  const quint64 tableGeneration =
      mode == QStringLiteral("table") ? m_tableContextGeneration : 0;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;

  const auto reservation = std::numeric_limits<quint64>::max();
  clearSortPreparation();
  m_pendingSortIntent = reservation;
  m_pendingSortContextGeneration = generation;
  m_pendingSortSelectionTicket = ticket;
  m_pendingSortMode = mode;
  m_pendingSortDescending = descending;
  m_pendingSortWasDirty = wasDirty;
  m_pendingSortWasConfirmedDirty = wasConfirmedDirty;
  m_pendingSortValidatedHistoryBoundary = wasValidatedHistory;
  m_pendingSortNoMutationObserved = false;
  m_pendingSortDirtyReason = previousDirtyReason;
  invalidateFindMatch();
  invalidateBookmarkNavigationSelection();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      m_pendingSortIntent != reservation ||
      !sortContextCurrent(mode, generation)) {
    if (epoch == m_epoch && m_pendingSortIntent == reservation) {
      clearSortOperation();
      m_sortError = m_error = tr(
          "The selection changed before Sort was reserved");
      emit changed();
    }
    return false;
  }
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingSortIntent != reservation)
    return false;
  m_pendingSortIntent = intent;
  m_sortError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingSortIntent ||
      !sortContextCurrent(mode, generation)) {
    if (epoch == m_epoch && intent == m_pendingSortIntent) {
      m_unconfirmedEdits.remove(intent);
      clearSortOperation();
      m_sortError = m_error = tr(
          "The selection changed before Sort was sent");
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_sortDeadline->start(25000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, mode, descending, sha256, utf8Bytes, context, cursor, anchor,
       row, column, rows, columns, generation, tableGeneration, epoch,
       intent] {
        m_engine->sortSelection(
            mode, descending, sha256, utf8Bytes, context, cursor, anchor,
            row, column, rows, columns, generation, tableGeneration, epoch,
            intent);
      });
  return true;
}
bool DocumentSession::wordCountAvailable() const {
  return m_ready && !m_recoveryRequired && !m_wordCount.blocked &&
      !m_wordCount.liveTicket &&
      !wordCountPending() && !savePending() && !exportPending() &&
      !findPending() && !literalReplacePending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending();
}
bool DocumentSession::requestWordCount(
    quint64 expectedEpoch, quint64 expectedContextGeneration, bool live) {
  const auto reject = [&](const QString &reason) {
    m_wordCount.error = m_error = reason;
    emit changed();
    return false;
  };
  // A newly opened, empty document may have no paragraph context yet.
  // The snapshot still belongs to the current native view and exact epoch.
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !wordCountAvailable())
    return reject(tr("Word Count requires the current Writer document context"));
  auto ticket = ++m_wordCount.nextTicket;
  if (!ticket)
    ticket = ++m_wordCount.nextTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  m_wordCount.ticket = ticket;
  m_wordCount.contextGeneration = generation;
  m_wordCount.requestedLive = live;
  m_wordCount.error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != m_wordCount.ticket || !m_ready) {
    if (epoch == m_epoch && ticket == m_wordCount.ticket) {
      m_wordCount.ticket = m_wordCount.contextGeneration = 0;
      m_wordCount.requestedLive = false;
      m_wordCount.error = m_error =
          tr("The document context changed before Word Count was sent");
      emit changed();
    }
    return false;
  }
  m_wordCount.deadline->start(25000);
  QMetaObject::invokeMethod(
      m_engine, [this, generation, epoch, ticket, live] {
        m_engine->requestWordCount(generation, epoch, ticket, live);
      });
  return true;
}
void DocumentSession::closeLiveWordCount(quint64 expectedEpoch, quint64 ticket) {
  if (expectedEpoch != m_epoch || !ticket || ticket != m_wordCount.liveTicket ||
      m_wordCount.closing)
    return;
  m_wordCount.closing = true;
  m_wordCount.deadline->start(8000);
  QMetaObject::invokeMethod(m_engine, [this, expectedEpoch, ticket] {
    m_engine->closeLiveWordCount(expectedEpoch, ticket);
  });
}
bool DocumentSession::spellingDialogAvailable() const {
  return m_ready && !m_readOnly && !m_viewReadOnly &&
      m_spellcheckDictionaryAvailable &&
      !m_recoveryRequired && !m_spellingState->blocked &&
      !spellingDialogPending() && !savePending() && !exportPending() &&
      !pageNavigationPending() && !findPending() &&
      !literalReplacePending() && !tableSelectionPending() &&
      !commentNavigationPending() && !redlineNavigationPending() &&
      !exclusiveDocumentOperationPending() && m_textContextGeneration != 0;
}
bool DocumentSession::requestSpellingDialog(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_spellingState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !spellingDialogAvailable())
    return reject(tr(
        "Spelling requires the current Writer document and verified dictionary"));
  auto ticket = ++m_spellingState->nextTicket;
  if (!ticket)
    ticket = ++m_spellingState->nextTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  m_spellingState->preparedTicket =
      m_spellingState->preparedContextGeneration = 0;
  m_spellingState->preparedData.clear();
  m_spellingState->ticket = ticket;
  m_spellingState->contextGeneration = generation;
  m_spellingState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != m_spellingState->ticket || !m_ready) {
    if (epoch == m_epoch && ticket == m_spellingState->ticket) {
      m_spellingState->ticket = m_spellingState->contextGeneration = 0;
      m_spellingState->error = m_error = tr(
          "The document context changed before Spelling was sent");
      emit changed();
    }
    return false;
  }
  m_spellingState->deadline->start(25000);
  QMetaObject::invokeMethod(m_engine, [this, generation, epoch, ticket] {
    m_engine->requestSpellingDialog(generation, epoch, ticket);
  });
  return true;
}
bool DocumentSession::applySpellingSuggestion(
    const QString &suggestion, int suggestionIndex, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket) {
  const auto reject = [&](const QString &reason) {
    m_spellingState->error = m_error = reason;
    emit changed();
    return false;
  };
  const auto suggestions =
      m_spellingState->preparedData.value("suggestions").toList();
  if (expectedEpoch != m_epoch || m_readOnly || m_viewReadOnly ||
      !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !expectedPreparationTicket ||
      expectedPreparationTicket != m_spellingState->preparedTicket ||
      expectedContextGeneration !=
          m_spellingState->preparedContextGeneration ||
      suggestionIndex < 0 || suggestionIndex >= suggestions.size() ||
      suggestions.value(suggestionIndex).toString() != suggestion ||
      m_spellingState->preparedData.value("identity").toByteArray().size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      !spellingDialogAvailable())
    return reject(tr(
        "Spelling correction requires the current prepared writable suggestion"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_spellingState->intent = reservation;
  m_spellingState->preparationTicket = expectedPreparationTicket;
  m_spellingState->pendingContextGeneration = generation;
  m_spellingState->wasDirty = m_dirty;
  m_spellingState->wasConfirmedDirty = m_confirmedDirty;
  m_spellingState->validatedHistoryBoundary =
      m_validatedHistoryBoundary;
  m_spellingState->dirtyReason = m_dirtyReason;
  const auto identity =
      m_spellingState->preparedData.value("identity").toByteArray();
  const auto intent = markEdited();
  if (epoch != m_epoch || m_spellingState->intent != reservation)
    return false;
  m_spellingState->intent = intent;
  m_spellingState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_spellingState->intent || !m_ready || m_readOnly ||
      m_viewReadOnly) {
    if (epoch == m_epoch && intent == m_spellingState->intent) {
      m_unconfirmedEdits.remove(intent);
      m_spellingState->intent = 0;
      m_spellingState->preparationTicket = 0;
      m_spellingState->pendingContextGeneration = 0;
      m_spellingState->error = m_error = tr(
          "The document context changed before Spelling was sent");
      m_confirmedDirty = m_spellingState->wasConfirmedDirty;
      m_validatedHistoryBoundary =
          m_spellingState->validatedHistoryBoundary;
      m_dirty = m_spellingState->wasDirty ||
          !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = m_spellingState->dirtyReason;
      m_spellingState->wasDirty = false;
      m_spellingState->wasConfirmedDirty = false;
      m_spellingState->validatedHistoryBoundary = false;
      m_spellingState->dirtyReason.clear();
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_spellingState->deadline->start(25000);
  QMetaObject::invokeMethod(
      m_engine, [this, identity, suggestion, suggestionIndex, generation,
                 epoch, intent] {
        m_engine->applySpellingSuggestion(identity, suggestion,
                                          suggestionIndex, generation, epoch,
                                          intent);
      });
  return true;
}
bool DocumentSession::thesaurusAvailable() const {
  return m_ready && !m_readOnly && !m_viewReadOnly &&
      m_spellcheckDictionaryAvailable && !m_recoveryRequired &&
      !m_thesaurusState->blocked && !thesaurusPending() && !savePending() &&
      !exportPending() && !pageNavigationPending() && !findPending() &&
      !literalReplacePending() && !tableSelectionPending() &&
      !commentNavigationPending() && !redlineNavigationPending() &&
      !exclusiveDocumentOperationPending() && m_textContextGeneration != 0 &&
      textContextValid() && m_contextNoSelection;
}
bool DocumentSession::requestThesaurusDialog(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  auto *state = m_thesaurusState;
  const auto reject = [&](const QString &reason) {
    state->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !thesaurusAvailable())
    return reject(tr(
        "Thesaurus requires the current word in a writable Writer document and verified dictionary"));
  auto ticket = ++state->nextTicket;
  if (!ticket)
    ticket = ++state->nextTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  state->preparedTicket = state->preparedContextGeneration = 0;
  state->preparedData.clear();
  state->ticket = ticket;
  state->contextGeneration = generation;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != state->ticket || !m_ready) {
    if (epoch == m_epoch && ticket == state->ticket) {
      state->ticket = state->contextGeneration = 0;
      state->error = m_error = tr(
          "The document context changed before Thesaurus was sent");
      emit changed();
    }
    return false;
  }
  state->deadline->start(25000);
  QMetaObject::invokeMethod(m_engine, [this, generation, epoch, ticket] {
    m_engine->requestThesaurusDialog(generation, epoch, ticket);
  });
  return true;
}
bool DocumentSession::applyThesaurusAlternative(
    int candidateIndex, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket) {
  auto *state = m_thesaurusState;
  const auto reject = [&](const QString &reason) {
    state->error = m_error = reason;
    emit changed();
    return false;
  };
  const auto candidates = state->preparedData.value("candidates").toList();
  const auto candidate = candidateIndex >= 0 && candidateIndex < candidates.size()
      ? candidates.value(candidateIndex).toMap() : QVariantMap();
  if (expectedEpoch != m_epoch || m_readOnly || m_viewReadOnly ||
      !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !expectedPreparationTicket ||
      expectedPreparationTicket != state->preparedTicket ||
      expectedContextGeneration != state->preparedContextGeneration ||
      candidate.isEmpty() ||
      candidate.value("nativeRow").metaType() != QMetaType::fromType<int>() ||
      candidate.value("text").toString().isEmpty() ||
      state->preparedData.value("identity").toByteArray().size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      !thesaurusAvailable())
    return reject(tr(
        "Thesaurus replacement requires the current prepared writable alternative"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto reservation = std::numeric_limits<quint64>::max();
  state->intent = reservation;
  state->preparationTicket = expectedPreparationTicket;
  state->contextGeneration = generation;
  state->wasDirty = m_dirty;
  state->wasConfirmedDirty = m_confirmedDirty;
  state->validatedHistoryBoundary = m_validatedHistoryBoundary;
  state->dirtyReason = m_dirtyReason;
  const auto identity = state->preparedData.value("identity").toByteArray();
  const auto alternative = candidate.value("text").toString();
  const int nativeRow = candidate.value("nativeRow").toInt();
  const auto intent = markEdited();
  if (epoch != m_epoch || state->intent != reservation)
    return false;
  state->intent = intent;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != state->intent || !m_ready || m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == state->intent) {
      m_unconfirmedEdits.remove(intent);
      state->intent = state->preparationTicket = 0;
      state->contextGeneration = 0;
      state->error = m_error = tr(
          "The document context changed before Thesaurus was sent");
      m_confirmedDirty = state->wasConfirmedDirty;
      m_validatedHistoryBoundary = state->validatedHistoryBoundary;
      m_dirty = state->wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = state->dirtyReason;
      state->wasDirty = state->wasConfirmedDirty =
          state->validatedHistoryBoundary = false;
      state->dirtyReason.clear();
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  state->deadline->start(25000);
  QMetaObject::invokeMethod(
      m_engine, [this, identity, alternative, nativeRow, generation, epoch,
                 intent] {
        m_engine->applyThesaurusAlternative(identity, alternative, nativeRow,
                                            generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::documentPropertiesAvailable() const {
  return m_ready && !m_recoveryRequired && !m_documentPropertiesBlocked &&
      !documentPropertiesPending() && !savePending() && !exportPending() &&
      !findPending() && !literalReplacePending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
      m_textContextGeneration != 0;
}
bool DocumentSession::requestDocumentProperties(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_documentPropertiesError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !documentPropertiesAvailable())
    return reject(tr(
        "Document Properties requires the current Writer document context"));
  auto ticket = ++m_nextDocumentPropertiesTicket;
  if (!ticket)
    ticket = ++m_nextDocumentPropertiesTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  m_preparedDocumentPropertiesTicket =
      m_preparedDocumentPropertiesContextGeneration = 0;
  m_preparedDocumentPropertiesData.clear();
  m_documentPropertiesTicket = ticket;
  m_documentPropertiesContextGeneration = generation;
  m_documentPropertiesError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != m_documentPropertiesTicket || !m_ready) {
    if (epoch == m_epoch && ticket == m_documentPropertiesTicket) {
      m_documentPropertiesTicket = m_documentPropertiesContextGeneration = 0;
      m_documentPropertiesError = m_error = tr(
          "The document context changed before Document Properties was sent");
      emit changed();
    }
    return false;
  }
  m_documentPropertiesDeadline->start(25000);
  QMetaObject::invokeMethod(
      m_engine, [this, generation, epoch, ticket] {
        m_engine->requestDocumentProperties(generation, epoch, ticket);
      });
  return true;
}
bool DocumentSession::updateDocumentProperties(
    const QString &title, const QString &subject, const QString &keywords,
    const QString &comments, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket) {
  const auto reject = [&](const QString &reason) {
    m_documentPropertiesError = m_error = reason;
    emit changed();
    return false;
  };
  const QVariantMap values{
      {"title", title}, {"subject", subject}, {"keywords", keywords},
      {"comments", comments}};
  if (!validDocumentProperties(values))
    return reject(tr(
        "Document Properties values are too large or contain unsupported characters"));
  if (expectedEpoch != m_epoch || m_readOnly ||
      !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !expectedPreparationTicket ||
      expectedPreparationTicket != m_preparedDocumentPropertiesTicket ||
      expectedContextGeneration !=
          m_preparedDocumentPropertiesContextGeneration ||
      m_preparedDocumentPropertiesData.size() != 4 ||
      !documentPropertiesAvailable())
    return reject(tr(
        "Document Properties requires the current prepared writable document"));
  const auto expected = m_preparedDocumentPropertiesData;
  if (values == expected)
    return reject(tr("Document Properties values are unchanged"));
  if (!validDocumentPropertiesUpdate(expected, values))
    return reject(tr(
        "Document Properties values are too large or contain unsupported characters"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingDocumentPropertiesIntent = reservation;
  m_pendingDocumentPropertiesPreparationTicket =
      expectedPreparationTicket;
  m_pendingDocumentPropertiesContextGeneration = generation;
  m_pendingDocumentPropertiesData = values;
  m_pendingDocumentPropertiesWasDirty = m_dirty;
  m_pendingDocumentPropertiesWasConfirmedDirty = m_confirmedDirty;
  m_pendingDocumentPropertiesValidatedHistoryBoundary =
      m_validatedHistoryBoundary;
  m_pendingDocumentPropertiesDirtyReason = m_dirtyReason;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingDocumentPropertiesIntent != reservation)
    return false;
  m_pendingDocumentPropertiesIntent = intent;
  m_documentPropertiesError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingDocumentPropertiesIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingDocumentPropertiesIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingDocumentPropertiesIntent = 0;
      m_pendingDocumentPropertiesPreparationTicket = 0;
      m_pendingDocumentPropertiesContextGeneration = 0;
      m_pendingDocumentPropertiesData.clear();
      m_documentPropertiesError = m_error = tr(
          "The document context changed before Document Properties was sent");
      m_confirmedDirty = m_pendingDocumentPropertiesWasConfirmedDirty;
      m_dirty = m_pendingDocumentPropertiesWasDirty ||
          !m_unconfirmedEdits.isEmpty();
      m_validatedHistoryBoundary =
          m_pendingDocumentPropertiesValidatedHistoryBoundary;
      m_dirtyReason = m_pendingDocumentPropertiesDirtyReason;
      m_pendingDocumentPropertiesWasDirty = false;
      m_pendingDocumentPropertiesWasConfirmedDirty = false;
      m_pendingDocumentPropertiesValidatedHistoryBoundary = false;
      m_pendingDocumentPropertiesDirtyReason.clear();
      m_preparedDocumentPropertiesTicket =
          m_preparedDocumentPropertiesContextGeneration = 0;
      m_preparedDocumentPropertiesData.clear();
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_documentPropertiesDeadline->start(25000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, expected, values, generation, epoch, intent] {
        m_engine->updateDocumentProperties(expected, values, generation,
                                           epoch, intent);
      });
  return true;
}
bool DocumentSession::paragraphIndentsAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && !m_paragraphIndentState->blocked &&
      !paragraphIndentsPending() && !savePending() && !exportPending() &&
      !findPending() && !literalReplacePending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
      m_graphicSelectionKnown && !m_graphicSelectionActive &&
      textContextValid() && m_contextNoSelection;
}
bool DocumentSession::pageColumnsAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && !m_pageColumnsState->blocked &&
      !pageColumnsPending() && !savePending() && !exportPending() &&
      !findPending() && !literalReplacePending() &&
      !tableSelectionPending() && !exclusiveDocumentOperationPending() &&
      m_graphicSelectionKnown && !m_graphicSelectionActive &&
      textContextValid() && m_contextNoSelection;
}
void DocumentSession::clearCharacterSelectionState() {
  emit commandState(QStringLiteral(".uno:CharFontName"),
                    QStringLiteral("disabled"));
  emit commandState(QStringLiteral(".uno:FontHeight"),
                    QStringLiteral("disabled"));
  emit commandState(QStringLiteral(".uno:Bold"), QStringLiteral("disabled"));
  emit commandState(QStringLiteral(".uno:Italic"), QStringLiteral("disabled"));
}
void DocumentSession::publishCharacterSelectionState(const QVariantMap &data) {
  const auto snapshot = KitCharacterState::fromPayload(data);
  if (!snapshot) {
    clearCharacterSelectionState();
    return;
  }
  const auto textState = [](const auto &field) {
    if (field.state == CharacterValueState::Mixed)
      return QString();
    if (field.state == CharacterValueState::Unavailable || !field.value)
      return QStringLiteral("disabled");
    return *field.value;
  };
  emit commandState(QStringLiteral(".uno:CharFontName"),
                    textState(snapshot->fontName));
  QString height = QStringLiteral("disabled");
  if (snapshot->fontHeightTwips.state == CharacterValueState::Mixed) {
    height = QStringLiteral("0");
  } else if (snapshot->fontHeightTwips.state == CharacterValueState::Uniform &&
             snapshot->fontHeightTwips.value) {
    height = QString::number(*snapshot->fontHeightTwips.value / 20.0, 'f', 2);
    while (height.endsWith(QLatin1Char('0')))
      height.chop(1);
    if (height.endsWith(QLatin1Char('.')))
      height.chop(1);
  }
  emit commandState(QStringLiteral(".uno:FontHeight"), height);
  const auto booleanState = [](const CharacterValue<bool> &field) {
    if (field.state == CharacterValueState::Mixed)
      return QStringLiteral("mixed");
    if (field.state == CharacterValueState::Unavailable || !field.value)
      return QStringLiteral("disabled");
    return *field.value ? QStringLiteral("true") : QStringLiteral("false");
  };
  emit commandState(QStringLiteral(".uno:Bold"),
                    booleanState(snapshot->bold));
  emit commandState(QStringLiteral(".uno:Italic"),
                    booleanState(snapshot->italic));
}
void DocumentSession::requestCharacterSelectionState() {
  auto *state = m_characterFormatState;
  if (!m_ready || m_recoveryRequired || !textContextValid() ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      !m_textContextGeneration) {
    state->selectionDeadline->stop();
    state->selectionTicket = state->selectionContextGeneration = 0;
    state->selectionData.clear();
    clearCharacterSelectionState();
    return;
  }
  auto ticket = ++state->nextSelectionTicket;
  if (!ticket)
    ticket = ++state->nextSelectionTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  state->selectionTicket = ticket;
  state->selectionContextGeneration = generation;
  state->selectionData.clear();
  state->selectionError.clear();
  state->selectionDeadline->start(8000);
  QMetaObject::invokeMethod(
      m_engine, [this, text, cursor, anchor, generation, epoch, ticket] {
        if (epoch != m_epoch || generation != m_textContextGeneration ||
            ticket != m_characterFormatState->selectionTicket || !m_ready)
          return;
        m_engine->requestCharacterSelectionState(
            text, cursor, anchor, generation, epoch, ticket);
      });
}
bool DocumentSession::characterFormatAvailable() const {
  return textMutationContextAvailable() && !m_characterFormatState->blocked &&
      !characterFormatPending();
}
bool DocumentSession::requestCharacterFormat(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_characterFormatState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !characterFormatAvailable())
    return reject(tr(
        "Character format requires the current writable Writer text context"));
  auto *state = m_characterFormatState;
  auto ticket = ++state->nextTicket;
  if (!ticket)
    ticket = ++state->nextTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  state->preparedTicket = state->preparedContextGeneration = 0;
  state->preparedData.clear();
  state->ticket = ticket;
  state->contextGeneration = generation;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != state->ticket || !m_ready) {
    if (epoch == m_epoch && ticket == state->ticket) {
      state->ticket = state->contextGeneration = 0;
      state->error = m_error = tr(
          "The document context changed before Character format was sent");
      emit changed();
    }
    return false;
  }
  state->deadline->start(30000);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  QMetaObject::invokeMethod(
      m_engine, [this, text, cursor, anchor, generation, epoch, ticket] {
        m_engine->requestCharacterFormat(text, cursor, anchor, generation,
                                         epoch, ticket);
      });
  return true;
}
bool DocumentSession::updateCharacterFormat(
    int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
    quint64 expectedEpoch, quint64 expectedContextGeneration,
    quint64 expectedPreparationTicket) {
  const auto &prepared = m_characterFormatState->preparedData;
  if (!characterFormatDataValid(prepared))
    return updateCharacterFormatWithEffects(
        fontNameIndex, fontStyleIndex, fontSizeIndex, -2, -2, -2, -2, -2, false,
        false, false, false, expectedEpoch, expectedContextGeneration,
        expectedPreparationTicket);
  return updateCharacterFormatWithEffects(
      fontNameIndex, fontStyleIndex, fontSizeIndex,
      prepared.value("caseEffectIndex").toInt(),
      prepared.value("reliefIndex").toInt(),
      prepared.value("overlineIndex").toInt(),
      prepared.value("strikeoutIndex").toInt(),
      prepared.value("underlineIndex").toInt(),
      prepared.value("outline").toBool(), prepared.value("shadow").toBool(),
      prepared.value("hidden").toBool(),
      prepared.value("individualWords").toBool(), expectedEpoch,
      expectedContextGeneration, expectedPreparationTicket);
}
bool DocumentSession::updateCharacterFormatWithEffects(
    int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
    int caseEffectIndex, int reliefIndex, int overlineIndex, int strikeoutIndex,
    int underlineIndex, bool outline, bool shadow, bool hidden,
    bool individualWords, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket) {
  const auto &prepared = m_characterFormatState->preparedData;
  return updateCharacterFormatWithPosition(
      fontNameIndex, fontStyleIndex, fontSizeIndex, caseEffectIndex,
      reliefIndex, overlineIndex, strikeoutIndex, underlineIndex, outline,
      shadow, hidden, individualWords,
      prepared.value("positionModeIndex", -1).toInt(),
      prepared.value("rotationIndex", -1).toInt(),
      prepared.value("pairKerning").toBool(),
      prepared.value("noHyphenation").toBool(), expectedEpoch,
      expectedContextGeneration, expectedPreparationTicket);
}

bool DocumentSession::updateCharacterFormatWithPosition(
    int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
    int caseEffectIndex, int reliefIndex, int overlineIndex, int strikeoutIndex,
    int underlineIndex, bool outline, bool shadow, bool hidden,
    bool individualWords, int positionModeIndex, int rotationIndex,
    bool pairKerning, bool noHyphenation, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket) {
  const auto &prepared = m_characterFormatState->preparedData;
  return updateCharacterFormatWithAsianLayout(
      fontNameIndex, fontStyleIndex, fontSizeIndex, caseEffectIndex,
      reliefIndex, overlineIndex, strikeoutIndex, underlineIndex, outline,
      shadow, hidden, individualWords, positionModeIndex, rotationIndex,
      pairKerning, noHyphenation, prepared.value("twoLines").toBool(),
      prepared.value("startBracketIndex", -1).toInt(),
      prepared.value("endBracketIndex", -1).toInt(), expectedEpoch,
      expectedContextGeneration, expectedPreparationTicket);
}

bool DocumentSession::updateCharacterFormatWithAsianLayout(
    int fontNameIndex, int fontStyleIndex, int fontSizeIndex,
    int caseEffectIndex, int reliefIndex, int overlineIndex, int strikeoutIndex,
    int underlineIndex, bool outline, bool shadow, bool hidden,
    bool individualWords, int positionModeIndex, int rotationIndex,
    bool pairKerning, bool noHyphenation, bool twoLines,
    int startBracketIndex, int endBracketIndex, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket,
    int typedFontSizeTenths) {
  const auto reject = [&](const QString &reason) {
    m_characterFormatState->error = m_error = reason;
    emit changed();
    return false;
  };
  auto *state = m_characterFormatState;
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !expectedPreparationTicket ||
      expectedPreparationTicket != state->preparedTicket ||
      expectedContextGeneration != state->preparedContextGeneration ||
      !characterFormatDataValid(state->preparedData) ||
      !characterFormatAvailable())
    return reject(tr(
        "Character format requires the current prepared writable text context"));
  QVariantMap target = state->preparedData;
  const auto setField = [&](const char *listKey, const char *valueKey,
                            const char *indexKey, int index) {
    const auto values = target.value(QString::fromLatin1(listKey)).toStringList();
    if (index < -1 || index >= values.size())
      return false;
    target.insert(QString::fromLatin1(indexKey), index);
    target.insert(QString::fromLatin1(valueKey),
                  index < 0 ? QString() : values.at(index));
    return true;
  };
  if (typedFontSizeTenths) {
    if (fontSizeIndex != -1 || typedFontSizeTenths < 20 ||
        typedFontSizeTenths > 9999)
      return reject(tr("Character format selections are outside the native catalogue"));
    // The native dialog reports canonical point text, including for unlisted sizes.
    const QString value = QString::number(typedFontSizeTenths / 10.0) + " pt";
    target.insert("fontSize", value);
    target.insert("fontSizeIndex", static_cast<int>(
        target.value("fontSizes").toStringList().indexOf(value)));
  }
  const bool preserveNativeSize = typedFontSizeTenths ||
      (fontSizeIndex == -1 && target.value("fontSizeIndex").toInt() == -1);
  if (!setField("fontNames", "fontName", "fontNameIndex", fontNameIndex) ||
      !setField("fontStyles", "fontStyle", "fontStyleIndex", fontStyleIndex) ||
      (!preserveNativeSize &&
       !setField("fontSizes", "fontSize", "fontSizeIndex", fontSizeIndex)))
    return reject(tr("Character format selections are outside the native catalogue"));
  if (!target.value(QStringLiteral("basicMode")).toBool()) {
    if (!setField("caseEffects", "caseEffect", "caseEffectIndex",
                  caseEffectIndex) ||
        !setField("reliefs", "relief", "reliefIndex", reliefIndex) ||
        !setField("overlines", "overline", "overlineIndex", overlineIndex) ||
        !setField("strikeouts", "strikeout", "strikeoutIndex",
                  strikeoutIndex) ||
        !setField("underlines", "underline", "underlineIndex",
                  underlineIndex))
      return reject(
          tr("Character format selections are outside the native catalogue"));
    target.insert("outline", outline);
    target.insert("shadow", shadow);
    target.insert("hidden", hidden);
    target.insert("individualWords", individualWords);
    if (positionModeIndex < 0 || positionModeIndex > 2 || rotationIndex < 0 ||
        rotationIndex > 2)
      return reject(
          tr("Character format selections are outside the native catalogue"));
    target.insert("positionModeIndex", positionModeIndex);
    target.insert("rotationIndex", rotationIndex);
    target.insert("pairKerning", pairKerning);
    target.insert("noHyphenation", noHyphenation);
    if (startBracketIndex < -1 || startBracketIndex > 4 ||
        endBracketIndex < -1 || endBracketIndex > 4 ||
        twoLines != (startBracketIndex >= 0) ||
        twoLines != (endBracketIndex >= 0))
      return reject(
          tr("Character format selections are outside the native catalogue"));
    target.insert("twoLines", twoLines);
    target.insert("startBracketIndex", startBracketIndex);
    target.insert("endBracketIndex", endBracketIndex);
  }
  if (!characterFormatDataValid(target))
    return reject(
        tr("Character format selections are outside the native catalogue"));
  if (characterFormatValuesEqual(state->preparedData, target))
    return reject(tr("Character format values are unchanged"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto expected = state->preparedData;
  const auto reservation = std::numeric_limits<quint64>::max();
  state->intent = reservation;
  state->preparationTicket = expectedPreparationTicket;
  state->contextGeneration = generation;
  state->targetData = target;
  state->wasDirty = m_dirty;
  state->wasConfirmedDirty = m_confirmedDirty;
  state->validatedHistoryBoundary = m_validatedHistoryBoundary;
  state->dirtyReason = m_dirtyReason;
  const auto intent = markEdited();
  if (epoch != m_epoch || state->intent != reservation)
    return false;
  state->intent = intent;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != state->intent || !m_ready || m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == state->intent) {
      m_unconfirmedEdits.remove(intent);
      m_confirmedDirty = state->wasConfirmedDirty;
      m_dirty = state->wasDirty || !m_unconfirmedEdits.isEmpty();
      m_validatedHistoryBoundary = state->validatedHistoryBoundary;
      m_dirtyReason = state->dirtyReason;
      state->intent = state->contextGeneration =
          state->preparationTicket = 0;
      state->targetData.clear();
      state->wasDirty = state->wasConfirmedDirty =
          state->validatedHistoryBoundary = false;
      state->dirtyReason.clear();
      state->preparedTicket = state->preparedContextGeneration = 0;
      state->preparedData.clear();
      state->error = m_error = tr(
          "The document context changed before Character format was sent");
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  state->deadline->start(35000);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  QMetaObject::invokeMethod(
      m_engine,
      [this, expected, target, text, cursor, anchor, generation, epoch,
       intent] {
        m_engine->updateCharacterFormat(expected, target, text, cursor,
                                        anchor, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::requestParagraphIndents(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_paragraphIndentState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !paragraphIndentsAvailable())
    return reject(tr(
        "Paragraph indents requires the current writable Writer text context"));
  auto ticket = ++m_paragraphIndentState->nextTicket;
  if (!ticket)
    ticket = ++m_paragraphIndentState->nextTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  m_paragraphIndentState->preparedTicket =
      m_paragraphIndentState->preparedContextGeneration = 0;
  m_paragraphIndentState->preparedData.clear();
  m_paragraphIndentState->ticket = ticket;
  m_paragraphIndentState->contextGeneration = generation;
  m_paragraphIndentState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != m_paragraphIndentState->ticket || !m_ready) {
    if (epoch == m_epoch && ticket == m_paragraphIndentState->ticket) {
      m_paragraphIndentState->ticket =
          m_paragraphIndentState->contextGeneration = 0;
      m_paragraphIndentState->error = m_error = tr(
          "The document context changed before Paragraph indents was sent");
      emit changed();
    }
    return false;
  }
  m_paragraphIndentState->deadline->start(25000);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  QMetaObject::invokeMethod(
      m_engine, [this, text, cursor, anchor, generation, epoch, ticket] {
        m_engine->requestParagraphIndents(text, cursor, anchor, generation,
                                          epoch, ticket);
      });
  return true;
}
bool DocumentSession::updateParagraphIndents(
    double beforeText, double afterText, double firstLine,
    quint64 expectedEpoch, quint64 expectedContextGeneration,
    quint64 expectedPreparationTicket) {
  return updateParagraphIndentsAndSpacing(
      beforeText, afterText, firstLine,
      m_paragraphIndentState->preparedData.value("aboveParagraph").toDouble(),
      m_paragraphIndentState->preparedData.value("belowParagraph").toDouble(),
      m_paragraphIndentState->preparedData.value("lineSpacingIndex").toInt(),
      m_paragraphIndentState->preparedData.value("alignmentIndex").toInt(),
      m_paragraphIndentState->preparedData.value("hyphenateAutomatically").toBool(),
      m_paragraphIndentState->preparedData.value("breakEnabled").toBool(),
      m_paragraphIndentState->preparedData.value("breakTypeIndex").toInt(),
      m_paragraphIndentState->preparedData.value("breakPositionIndex").toInt(),
      m_paragraphIndentState->preparedData.value("allowSplitParagraph").toBool(),
      m_paragraphIndentState->preparedData.value("keepWithNextParagraph").toBool(),
      m_paragraphIndentState->preparedData.value("orphanControl").toBool(),
      m_paragraphIndentState->preparedData.value("widowControl").toBool(),
      expectedEpoch, expectedContextGeneration, expectedPreparationTicket);
}
bool DocumentSession::updateParagraphIndentsAndSpacing(
    double beforeText, double afterText, double firstLine,
    double aboveParagraph, double belowParagraph, int lineSpacingIndex,
    int alignmentIndex, bool hyphenateAutomatically, bool breakEnabled,
    int breakTypeIndex, int breakPositionIndex, bool allowSplitParagraph,
    bool keepWithNextParagraph, bool orphanControl, bool widowControl,
    quint64 expectedEpoch, quint64 expectedContextGeneration,
    quint64 expectedPreparationTicket, int lineSpacingPercentage,
    int lineSpacingHundredths) {
  const auto reject = [&](const QString &reason) {
    m_paragraphIndentState->error = m_error = reason;
    emit changed();
    return false;
  };
  auto *state = m_paragraphIndentState;
  if (!std::isfinite(beforeText) || !std::isfinite(afterText) ||
      !std::isfinite(firstLine) || !std::isfinite(aboveParagraph) ||
      !std::isfinite(belowParagraph) || lineSpacingIndex < 0 ||
      alignmentIndex < 0 || alignmentIndex >= 4 || breakTypeIndex < 0 ||
      breakTypeIndex >= 2 || breakPositionIndex < 0 ||
      breakPositionIndex >= 2 ||
      !paragraphIndentPreparationCurrent(expectedEpoch, expectedContextGeneration,
                                         expectedPreparationTicket))
    return reject(tr(
        "Paragraph indents requires the current prepared writable text context"));
  QVariantMap target = state->preparedData;
  if (lineSpacingHundredths < -1 ||
      (lineSpacingPercentage != 0 && lineSpacingHundredths >= 0))
    return reject(tr("Enter line spacing in one supported unit"));
  if (lineSpacingHundredths >= 0) {
    target = paragraphWithAbsoluteSpacing(target, lineSpacingIndex,
                                          lineSpacingHundredths);
    if (target.isEmpty())
      return reject(tr("The line spacing length is outside the supported range"));
  } else if (lineSpacingPercentage != 0) {
    if (lineSpacingIndex != 4)
      return reject(tr("Select proportional line spacing to enter a percentage"));
    target = paragraphWithProportionalSpacing(target, lineSpacingPercentage);
    if (target.isEmpty())
      return reject(tr("The line spacing percentage is outside the supported range"));
  } else {
    const auto spacings = target.value("lineSpacings").toStringList();
    if (lineSpacingIndex >= spacings.size() ||
        (lineSpacingIndex > 3 &&
         lineSpacingIndex != state->preparedData.value("lineSpacingIndex").toInt()))
      return reject(tr("This advanced line spacing mode is not yet editable"));
    target.insert("lineSpacingIndex", lineSpacingIndex);
    target.insert("lineSpacing", spacings.at(lineSpacingIndex));
  }
  target.insert("beforeText", beforeText);
  target.insert("afterText", afterText);
  target.insert("firstLine", firstLine);
  target.insert("aboveParagraph", aboveParagraph);
  target.insert("belowParagraph", belowParagraph);
  target.insert("alignmentIndex", alignmentIndex);
  target.insert("hyphenateAutomatically", hyphenateAutomatically);
  target.insert("breakEnabled", breakEnabled);
  target.insert("breakTypeIndex", breakTypeIndex);
  target.insert("breakPositionIndex", breakPositionIndex);
  target.insert("allowSplitParagraph", allowSplitParagraph);
  target.insert("keepWithNextParagraph", keepWithNextParagraph);
  target.insert("orphanControl", orphanControl);
  target.insert("widowControl", widowControl);
  if (!paragraphIndentDataValid(target))
    return reject(tr("Paragraph values are outside the supported range"));
  if (paragraphIndentValuesEqual(state->preparedData, target))
    return reject(tr("Paragraph values are unchanged"));
  return beginParagraphIndentUpdate(target, expectedPreparationTicket);
}

bool DocumentSession::paragraphIndentPreparationCurrent(
    quint64 epoch, quint64 generation, quint64 ticket) const {
  const auto *state = m_paragraphIndentState;
  return epoch == m_epoch && generation &&
      generation == m_textContextGeneration && ticket &&
      ticket == state->preparedTicket &&
      generation == state->preparedContextGeneration &&
      paragraphIndentDataValid(state->preparedData) &&
      paragraphIndentsAvailable();
}

bool DocumentSession::addParagraphTabStop(
    int positionHundredths, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket) {
  auto *state = m_paragraphIndentState;
  const auto reject = [&](const QString &reason) {
    state->error = m_error = reason;
    emit changed();
    return false;
  };
  if (!paragraphIndentPreparationCurrent(expectedEpoch, expectedContextGeneration,
                                         expectedPreparationTicket))
    return reject(tr("Paragraph tabs require the current prepared paragraph"));
  const auto target =
      paragraphWithAddedTabStop(state->preparedData, positionHundredths);
  if (target.isEmpty())
    return reject(tr("Enter a new tab stop within the supported range"));
  return beginParagraphIndentUpdate(target, expectedPreparationTicket);
}

bool DocumentSession::removeParagraphTabStop(
    int positionHundredths, quint64 expectedEpoch,
    quint64 expectedContextGeneration, quint64 expectedPreparationTicket) {
  auto *state = m_paragraphIndentState;
  const auto reject = [&](const QString &reason) {
    state->error = m_error = reason;
    emit changed();
    return false;
  };
  if (!paragraphIndentPreparationCurrent(expectedEpoch, expectedContextGeneration,
                                         expectedPreparationTicket))
    return reject(tr("Deleting a tab stop needs the current prepared paragraph"));
  const auto target =
      paragraphWithRemovedTabStop(state->preparedData, positionHundredths);
  if (target.isEmpty())
    return reject(tr("Select an existing tab stop to delete"));
  return beginParagraphIndentUpdate(target, expectedPreparationTicket);
}

bool DocumentSession::beginParagraphIndentUpdate(
    const QVariantMap &target, quint64 preparationTicket) {
  auto *state = m_paragraphIndentState;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto expected = state->preparedData;
  const auto reservation = std::numeric_limits<quint64>::max();
  state->intent = reservation;
  state->preparationTicket = preparationTicket;
  state->contextGeneration = generation;
  state->targetData = target;
  state->wasDirty = m_dirty;
  state->wasConfirmedDirty = m_confirmedDirty;
  state->validatedHistoryBoundary = m_validatedHistoryBoundary;
  state->dirtyReason = m_dirtyReason;
  const auto intent = markEdited();
  if (epoch != m_epoch || state->intent != reservation)
    return false;
  state->intent = intent;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != state->intent || !m_ready || m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == state->intent) {
      m_unconfirmedEdits.remove(intent);
      m_confirmedDirty = state->wasConfirmedDirty;
      m_dirty = state->wasDirty || !m_unconfirmedEdits.isEmpty();
      m_validatedHistoryBoundary = state->validatedHistoryBoundary;
      m_dirtyReason = state->dirtyReason;
      state->intent = state->contextGeneration =
          state->preparationTicket = 0;
      state->targetData.clear();
      state->wasDirty = state->wasConfirmedDirty =
          state->validatedHistoryBoundary = false;
      state->dirtyReason.clear();
      state->preparedTicket = state->preparedContextGeneration = 0;
      state->preparedData.clear();
      state->error = m_error = tr(
          "The document context changed before Paragraph indents was sent");
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  state->deadline->start(25000);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  QMetaObject::invokeMethod(
      m_engine,
      [this, expected, target, text, cursor, anchor, generation, epoch,
       intent] {
        m_engine->updateParagraphIndents(expected, target, text, cursor,
                                         anchor, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::requestPageColumns(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_pageColumnsState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !pageColumnsAvailable())
    return reject(tr(
        "Page columns require the current writable Writer text context"));
  auto *state = m_pageColumnsState;
  auto ticket = ++state->nextTicket;
  if (!ticket)
    ticket = ++state->nextTicket;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  state->preparedTicket = state->preparedContextGeneration = 0;
  state->preparedData.clear();
  state->ticket = ticket;
  state->contextGeneration = generation;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != state->ticket || !m_ready) {
    if (epoch == m_epoch && ticket == state->ticket) {
      state->ticket = state->contextGeneration = 0;
      state->error = m_error = tr(
          "The document context changed before Page columns were sent");
      emit changed();
    }
    return false;
  }
  state->deadline->start(25000);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  QMetaObject::invokeMethod(
      m_engine, [this, text, cursor, anchor, generation, epoch, ticket] {
        m_engine->requestPageColumns(text, cursor, anchor, generation, epoch,
                                     ticket);
      });
  return true;
}

bool DocumentSession::updatePageColumns(
    int count, quint64 expectedEpoch, quint64 expectedContextGeneration,
    quint64 expectedPreparationTicket) {
  const auto reject = [&](const QString &reason) {
    m_pageColumnsState->error = m_error = reason;
    emit changed();
    return false;
  };
  auto *state = m_pageColumnsState;
  if (count < 1 || count > 3 || expectedEpoch != m_epoch ||
      !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !expectedPreparationTicket ||
      expectedPreparationTicket != state->preparedTicket ||
      expectedContextGeneration != state->preparedContextGeneration ||
      !pageColumnsDataValid(state->preparedData) ||
      !pageColumnsAvailable())
    return reject(tr(
        "Page columns require current prepared writable page-style values"));
  if (count == state->preparedData.value("count").toInt())
    return reject(tr("Page column count is unchanged"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto expected = state->preparedData;
  auto target = expected;
  target.insert("count", count);
  const auto reservation = std::numeric_limits<quint64>::max();
  state->intent = reservation;
  state->preparationTicket = expectedPreparationTicket;
  state->contextGeneration = generation;
  state->targetData = target;
  state->wasDirty = m_dirty;
  state->wasConfirmedDirty = m_confirmedDirty;
  state->validatedHistoryBoundary = m_validatedHistoryBoundary;
  state->dirtyReason = m_dirtyReason;
  const auto intent = markEdited();
  if (epoch != m_epoch || state->intent != reservation)
    return false;
  state->intent = intent;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != state->intent || !m_ready || m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == state->intent) {
      m_unconfirmedEdits.remove(intent);
      m_confirmedDirty = state->wasConfirmedDirty;
      m_dirty = state->wasDirty || !m_unconfirmedEdits.isEmpty();
      m_validatedHistoryBoundary = state->validatedHistoryBoundary;
      m_dirtyReason = state->dirtyReason;
      state->intent = state->contextGeneration =
          state->preparationTicket = 0;
      state->targetData.clear();
      state->wasDirty = state->wasConfirmedDirty =
          state->validatedHistoryBoundary = false;
      state->dirtyReason.clear();
      state->preparedTicket = state->preparedContextGeneration = 0;
      state->preparedData.clear();
      state->error = m_error = tr(
          "The document context changed before Page columns were sent");
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  state->deadline->start(30000);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  QMetaObject::invokeMethod(
      m_engine,
      [this, expected, count, text, cursor, anchor, generation, epoch,
       intent] {
        m_engine->updatePageColumns(expected, count, text, cursor, anchor,
                                    generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::tableSelectionAvailable() const {
  return m_ready && !m_recoveryRequired && !savePending() && !exportPending() &&
         !findPending() && !literalReplacePending() &&
         !pageNavigationPending() && !tableSelectionPending() &&
         !exclusiveDocumentOperationPending() &&
         !m_tableSelectionBlocked && m_tableContextValid && m_contextNoSelection &&
         textContextValid() && m_graphicSelectionKnown && !m_graphicSelectionActive;
}
bool DocumentSession::selectTableSelection(const QString &uno, quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_tableSelectionError = reason; emit changed(); return false;
  };
  if (!isTableSelectionCommand(uno))
    return reject("Unsupported table selection action");
  if (expectedEpoch != m_epoch)
    return reject("The document changed; choose the table selection again");
  if (!tableSelectionAvailable() || m_contextText.size() > 65536)
    return reject("Table selection requires the current single-level table cell");
  invalidateBookmarkNavigationSelection();
  const auto epoch = m_epoch, ticket = ++m_nextTableSelectionTicket;
  const auto text = m_contextText; const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const auto generation = m_tableContextGeneration;
  m_tableSelectionTicket = ticket; m_tableSelectionCommand = uno;
  m_tableSelectionError.clear();
  emit changed();
  if (epoch != m_epoch || m_tableSelectionTicket != ticket || !m_ready) return false;
  m_tableSelectionDeadline->start(15000);
  QMetaObject::invokeMethod(m_engine,
      [this, uno, text, cursor, row, column, rows, columns, generation, epoch, ticket] {
        m_engine->selectTable(uno, text, cursor, row, column, rows, columns,
                              generation, epoch, ticket);
      });
  return true;
}
bool DocumentSession::bookmarkDeletionAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly &&
      !m_viewReadOnly && !m_recoveryRequired &&
      !m_bookmarkState->deletionBlocked && !bookmarkDeletionPending() &&
      !savePending() && !exportPending() && !pageNavigationPending() &&
      !findPending() && !literalReplacePending() &&
      !tableSelectionPending() && !commentNavigationPending() &&
      !redlineNavigationPending() && !exclusiveDocumentOperationPending() &&
      !bookmarkNavigationConflictPending() && m_unconfirmedEdits.isEmpty() &&
      m_bookmarkState->catalogueError.isEmpty() && m_bookmarkState->catalogueGeneration &&
      !m_bookmarkState->catalogue.isEmpty();
}
bool DocumentSession::deleteBookmark(
    const QString &name, quint64 expectedCatalogueGeneration,
    quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_bookmarkState->deletionError = m_error =
        localizedBookmarkDeletionError(reason);
    emit changed();
    return false;
  };
  if (!bookmarkIdentityError(name).isEmpty())
    return reject(tr("Invalid bookmark identity"));
  if (expectedEpoch != m_epoch || !expectedCatalogueGeneration ||
      expectedCatalogueGeneration != m_bookmarkState->catalogueGeneration ||
      !bookmarkDeletionAvailable())
    return reject(QStringLiteral(
        "Bookmark deletion requires the current writable bookmark list and native document context"));
  if (!m_bookmarkState->catalogue.contains(name))
    return reject(QStringLiteral(
        "The selected bookmark is no longer available"));

  const auto epoch = m_epoch;
  const auto generation = m_bookmarkState->catalogueGeneration;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool wasValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;
  // Reserve ownership before markEdited() emits changed. Reentrant UI cannot
  // queue another deletion against the same catalogue generation.
  const auto reservation = std::numeric_limits<quint64>::max();
  m_bookmarkState->deletionIntent = reservation;
  m_bookmarkState->deletionGeneration = generation;
  m_bookmarkState->deletionName = name;
  m_bookmarkState->deletionWasDirty = wasDirty;
  m_bookmarkState->deletionWasConfirmedDirty = wasConfirmedDirty;
  m_bookmarkState->deletionValidatedHistoryBoundary = wasValidatedHistory;
  m_bookmarkState->deletionDirtyReason = previousDirtyReason;
  const auto intent = markEdited();
  if (epoch != m_epoch ||
      m_bookmarkState->deletionIntent != reservation)
    return false;
  m_bookmarkState->deletionIntent = intent;
  m_bookmarkState->deletionError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_bookmarkState->catalogueGeneration ||
      intent != m_bookmarkState->deletionIntent ||
      name != m_bookmarkState->deletionName || !m_ready ||
      !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || !m_bookmarkState->catalogue.contains(name)) {
    if (epoch == m_epoch && intent == m_bookmarkState->deletionIntent) {
      m_unconfirmedEdits.remove(intent);
      m_bookmarkState->deletionIntent = 0;
      m_bookmarkState->deletionGeneration = 0;
      m_bookmarkState->deletionName.clear();
      m_bookmarkState->deletionWasDirty = false;
      m_bookmarkState->deletionWasConfirmedDirty = false;
      m_bookmarkState->deletionValidatedHistoryBoundary = false;
      m_bookmarkState->deletionDirtyReason.clear();
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = wasValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      m_bookmarkState->deletionError = m_error =
          localizedBookmarkDeletionError(QStringLiteral(
              "The document changed before bookmark deletion"));
      emit changed();
    }
    return false;
  }
  m_bookmarkState->deletionDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine, [this, name, generation, epoch, intent] {
        m_engine->deleteBookmark(name, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::goToBookmark(
    const QString &name, quint64 expectedCatalogueGeneration,
    quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_bookmarkState->navigationError = reason;
    emit changed();
    return false;
  };
  const bool hasControl = std::any_of(
      name.cbegin(), name.cend(), [](QChar character) {
        const auto code = character.unicode();
        return code < 0x20 || code == 0x7f;
      });
  if (name.isEmpty() || name.toUtf8().size() > 4096 || hasControl)
    return reject(tr("Invalid bookmark identity"));
  if (expectedEpoch != m_epoch || !expectedCatalogueGeneration ||
      expectedCatalogueGeneration != m_bookmarkState->catalogueGeneration ||
      !bookmarkNavigationAvailable())
    return reject(tr(
        "Bookmark navigation requires the current bookmark list"));
  if (!m_bookmarkState->catalogue.contains(name))
    return reject(tr("The selected bookmark is no longer available"));

  const auto epoch = m_epoch;
  const auto generation = m_bookmarkState->catalogueGeneration;
  const auto ticket = ++m_bookmarkState->nextNavigationTicket;
  m_bookmarkState->navigationTicket = ticket;
  m_bookmarkState->navigationGeneration = generation;
  m_bookmarkState->navigationName = name;
  m_bookmarkState->navigationError.clear();
  m_bookmarkState->navigationConfirmation.clear();
  m_bookmarkState->navigationPage = 0;
  m_bookmarkState->selectedName.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_bookmarkState->catalogueGeneration ||
      ticket != m_bookmarkState->navigationTicket || !m_ready) {
    // resetDocument/catalogue replacement owns cancellation and its terminal
    // signal. Only clear a still-owned reservation here.
    if (epoch == m_epoch && ticket == m_bookmarkState->navigationTicket) {
      m_bookmarkState->navigationTicket = 0;
      m_bookmarkState->navigationGeneration = 0;
      m_bookmarkState->navigationName.clear();
      return reject(tr(
          "The document changed before bookmark navigation"));
    }
    return false;
  }
  m_bookmarkState->navigationDeadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine, [this, name, generation, epoch, ticket] {
        m_engine->goToBookmark(name, generation, epoch, ticket);
      });
  return true;
}
bool DocumentSession::goToPage(int page, quint64 expectedEpoch) {
  if (expectedEpoch != m_epoch || !pageNavigationAvailable() || page < 1 || page > physicalPageCount()) {
    m_pageError = "Choose a physical page in the current available text document"; emit changed(); return false;
  }
  invalidateBookmarkNavigationSelection();
  const auto epoch = m_epoch, ticket = ++m_nextPageTicket;
  const auto text = m_contextText; const auto cursor = m_contextCursor, anchor = m_contextAnchor; const auto caret = m_caret;
  m_pageTicket = ticket; m_requestedPage = page; m_pageError.clear();
  emit changed();
  if (epoch != m_epoch || m_pageTicket != ticket || !m_ready) return false;
  m_pageDeadline->start(15000);
  QMetaObject::invokeMethod(m_engine, [this, page, text, cursor, caret, epoch, ticket, anchor] {
    m_engine->goToPage(page, text, cursor, caret, epoch, ticket, anchor);
  });
  return true;
}
QString DocumentSession::currentTextSelection() const {
  if (!textSelectionValid()) return {};
  const int begin = qMin(m_contextAnchor, m_contextCursor);
  const int end = qMax(m_contextAnchor, m_contextCursor);
  return begin >= 0 && end <= m_contextText.size() && begin < end
      ? m_contextText.mid(begin, end - begin)
      : QString();
}
void DocumentSession::invalidateFindMatch() {
  if (!m_findMatchTicket && !m_findMatchContextGeneration &&
      m_findMatchText.isEmpty() && m_findMatchSelected.isEmpty() &&
      !m_findMatchRegularExpression)
    return;
  m_findMatchTicket = m_findMatchContextGeneration = 0;
  m_findMatchText.clear(); m_findMatchSelected.clear();
  m_findMatchRegularExpression = false;
  m_findMatchAwaitingContext = false;
  emit changed();
}
bool DocumentSession::literalReplaceAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly &&
      !m_viewReadOnly && !m_recoveryRequired &&
      !m_literalReplaceBlocked && !literalReplacePending() && !findPending() &&
      !pageNavigationPending() && !exclusiveDocumentOperationPending() && !savePending() &&
      !exportPending() && !m_graphicSelectionActive && m_findMatchTicket &&
      m_findMatchContextGeneration == m_textContextGeneration &&
      currentTextSelection() == m_findMatchSelected;
}
bool DocumentSession::literalReplaceAllAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly &&
      !m_viewReadOnly && !m_recoveryRequired && !m_literalReplaceBlocked &&
      !literalReplacePending() && !findPending() && !pageNavigationPending() &&
      !exclusiveDocumentOperationPending() && !savePending() && !exportPending() &&
      !m_graphicSelectionActive && textContextValid() &&
      (m_contextNoSelection || textSelectionValid());
}
bool DocumentSession::literalSelectionReady() const {
  if (!m_nativeTextSelectionActive || !textSelectionValid() ||
      m_caret.height() <= 0)
    return false;
  const auto selected = currentTextSelection();
  return !selected.isEmpty() && selected.size() <= 8192 &&
         selected.toUtf8().size() <= 8192;
}
bool DocumentSession::literalScopedReplaceAvailable() const {
  return m_scopedReplaceEpoch && m_scopedReplaceEpoch == m_epoch &&
      literalReplaceAllAvailable() && literalSelectionReady();
}
bool DocumentSession::literalScopedFindAllAvailable() const {
  return m_scopedFindAllEpoch && m_scopedFindAllEpoch == m_epoch &&
      findAvailable() && literalSelectionReady();
}
bool DocumentSession::findLiteral(const QString &text, bool backward, bool matchCase,
                                  quint64 expectedEpoch, bool wholeWords,
                                  bool matchDiacritics) {
  return startTextFind(text, backward, matchCase, expectedEpoch, wholeWords,
                       matchDiacritics, false);
}
bool DocumentSession::findRegularExpression(const QString &pattern, bool backward,
                                            bool matchCase, quint64 expectedEpoch,
                                            bool matchDiacritics) {
  return startTextFind(pattern, backward, matchCase, expectedEpoch, false,
                       matchDiacritics, true);
}
bool DocumentSession::startTextFind(const QString &text, bool backward,
                                    bool matchCase, quint64 expectedEpoch,
                                    bool wholeWords, bool matchDiacritics,
                                    bool regularExpression) {
  if (expectedEpoch != m_epoch || !findAvailable() || !validLiteralSearch(text) ||
      (regularExpression && !regularExpressionSearchSupported()) ||
      (wholeWords && !wholeWordSearchSupported()) ||
      (matchDiacritics && !diacriticSearchSupported())) {
    m_findError = regularExpression
        ? tr("Find requires a current text document and a nonempty regular expression of up to 1024 characters.")
        : QStringLiteral("Find requires a current text document and a bounded nonempty literal query");
    emit changed(); return false;
  }
  // Find moves the native selection without creating an edit intent.
  invalidateBookmarkNavigationSelection();
  const auto epoch = m_epoch, ticket = ++m_nextFindTicket;
  m_findTicket = ticket; m_pendingFindText = text;
  m_pendingFindBackward = backward; m_pendingFindCase = matchCase;
  m_pendingFindWholeWords = wholeWords;
  m_pendingFindMatchDiacritics = matchDiacritics;
  m_pendingFindAll = false;
  m_pendingFindRegularExpression = regularExpression;
  m_findMatchTicket = m_findMatchContextGeneration = 0;
  m_findMatchText.clear(); m_findMatchSelected.clear();
  m_findMatchRegularExpression = false;
  m_findMatchAwaitingContext = false;
  if (!m_literalReplaceBlocked) m_literalReplaceError.clear();
  m_findError.clear();
  emit changed();
  if (epoch != m_epoch || m_findTicket != ticket || !m_ready) return false;
  m_findDeadline->start(15000);
  QMetaObject::invokeMethod(m_engine, [this, text, backward, matchCase, epoch,
                                      ticket, wholeWords, matchDiacritics,
                                      regularExpression] {
    m_engine->findLiteral(text, backward, matchCase, epoch, ticket, wholeWords,
                          matchDiacritics, regularExpression);
  });
  return true;
}
bool DocumentSession::findAllLiteral(
    const QString &text, bool matchCase, quint64 expectedEpoch, bool wholeWords,
    bool selectionOnly, quint64 expectedSelectionGeneration, QRectF scopeCaret,
    bool matchDiacritics) {
  return startTextFindAll(text, matchCase, expectedEpoch, wholeWords, selectionOnly,
                          expectedSelectionGeneration, scopeCaret, matchDiacritics, false);
}
bool DocumentSession::findAllRegularExpression(
    const QString &pattern, bool matchCase, quint64 expectedEpoch,
    bool matchDiacritics, bool selectionOnly,
    quint64 expectedSelectionGeneration, QRectF scopeCaret) {
  return startTextFindAll(pattern, matchCase, expectedEpoch, false,
                          selectionOnly, expectedSelectionGeneration,
                          scopeCaret, matchDiacritics, true);
}
bool DocumentSession::startTextFindAll(
    const QString &text, bool matchCase, quint64 expectedEpoch, bool wholeWords,
    bool selectionOnly, quint64 expectedSelectionGeneration, QRectF scopeCaret,
    bool matchDiacritics, bool regularExpression) {
  const auto rangeCurrent = [&] {
    return expectedSelectionGeneration == m_textContextGeneration && scopeCaret == m_caret;
  };
  if (expectedEpoch != m_epoch || !findAvailable() ||
      !validLiteralSearch(text) || (wholeWords && !wholeWordSearchSupported()) ||
      (regularExpression && wholeWords) ||
      (regularExpression && !regularExpressionSearchSupported()) ||
      (regularExpression && selectionOnly && !scopedRegularExpressionSupported()) ||
      (matchDiacritics && !diacriticSearchSupported())) {
    m_findError = regularExpression
        ? tr("Find requires a current text document and a nonempty regular expression of up to 1024 characters.")
        : QStringLiteral("Find All requires a current text document and a bounded nonempty literal query");
    emit changed();
    return false;
  }
  if (selectionOnly && (!literalScopedFindAllAvailable() || !rangeCurrent())) {
    m_findError = tr("The selected range changed or cannot be verified");
    emit changed();
    return false;
  }
  // Find All changes only the native multi-selection. It must not create an
  // edit intent or preserve a single-match identity for Replace Current.
  std::optional<LiteralSearchRange> range;
  if (selectionOnly)
    range = LiteralSearchRange{m_contextText, m_contextCursor, m_contextAnchor, scopeCaret};
  invalidateBookmarkNavigationSelection();
  if (selectionOnly && (expectedEpoch != m_epoch ||
                        !literalScopedFindAllAvailable() || !rangeCurrent()))
    return false;
  const auto epoch = m_epoch, ticket = ++m_nextFindTicket;
  m_findTicket = ticket;
  m_pendingFindText = text;
  m_pendingFindBackward = false;
  m_pendingFindCase = matchCase;
  m_pendingFindWholeWords = wholeWords;
  m_pendingFindMatchDiacritics = matchDiacritics;
  m_pendingFindAll = true;
  m_pendingFindRegularExpression = regularExpression;
  m_findMatchTicket = m_findMatchContextGeneration = 0;
  m_findMatchText.clear();
  m_findMatchSelected.clear();
  m_findMatchRegularExpression = false;
  m_findMatchAwaitingContext = false;
  if (!m_literalReplaceBlocked) m_literalReplaceError.clear();
  m_findError.clear();
  emit changed();
  if (epoch != m_epoch || m_findTicket != ticket || !m_ready) return false;
  if (selectionOnly && (!rangeCurrent() || !literalSelectionReady())) {
    m_findTicket = 0;
    m_pendingFindText.clear();
    m_pendingFindAll = false;
    m_pendingFindRegularExpression = false;
    m_findError = tr("The selected range changed or cannot be verified");
    emit changed();
    return false;
  }
  m_findDeadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine, [this, text, matchCase, epoch, ticket, wholeWords, range,
                 matchDiacritics, regularExpression] {
        m_engine->findAllLiteral(text, matchCase, epoch, ticket, wholeWords, range,
                                 matchDiacritics, regularExpression);
      });
  return true;
}
bool DocumentSession::replaceCurrentLiteral(
    const QString &text, const QString &replacement, bool matchCase,
    quint64 expectedEpoch, quint64 expectedFindMatchTicket,
    quint64 expectedContextGeneration, bool wholeWords, bool matchDiacritics) {
  return startTextReplaceCurrent(
      text, replacement, matchCase, expectedEpoch, expectedFindMatchTicket,
      expectedContextGeneration, wholeWords, matchDiacritics, false);
}
bool DocumentSession::replaceCurrentRegularExpression(
    const QString &pattern, const QString &replacement, bool matchCase,
    quint64 expectedEpoch, quint64 expectedFindMatchTicket,
    quint64 expectedContextGeneration, bool matchDiacritics) {
  return startTextReplaceCurrent(
      pattern, replacement, matchCase, expectedEpoch, expectedFindMatchTicket,
      expectedContextGeneration, false, matchDiacritics, true);
}
bool DocumentSession::startTextReplaceCurrent(
    const QString &text, const QString &replacement, bool matchCase,
    quint64 expectedEpoch, quint64 expectedFindMatchTicket,
    quint64 expectedContextGeneration, bool wholeWords, bool matchDiacritics,
    bool regularExpression) {
  if (expectedEpoch != m_epoch ||
      expectedFindMatchTicket != m_findMatchTicket ||
      expectedContextGeneration != m_textContextGeneration ||
      text != m_findMatchText || matchCase != m_findMatchCase ||
      wholeWords != m_findMatchWholeWords ||
      matchDiacritics != m_findMatchDiacritics ||
      regularExpression != m_findMatchRegularExpression ||
      (regularExpression &&
       (!regularExpressionReplaceSupported() || wholeWords)) ||
      (matchDiacritics && !diacriticSearchSupported()) ||
      (wholeWords && !wholeWordSearchSupported()) ||
      !validLiteralSearch(text) || !validLiteralReplacement(replacement) ||
      (!regularExpression && replacement == m_findMatchSelected) ||
      !literalReplaceAvailable()) {
    m_literalReplaceError = regularExpression
        ? tr("Replace requires a current matched regular expression and a bounded replacement.")
        : QStringLiteral("Replace requires the current completed Find selection and a bounded replacement");
    emit changed();
    return false;
  }
  const auto epoch = m_epoch;
  const auto matchTicket = m_findMatchTicket;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  const auto selected = m_findMatchSelected;
  const bool backward = m_findMatchBackward;
  m_literalReplaceSourceMatchTicket = matchTicket;
  m_literalReplaceSearch = text;
  m_literalReplacement = replacement;
  m_literalReplaceBackward = backward;
  m_literalReplaceMatchCase = matchCase;
  m_literalReplaceWholeWords = wholeWords;
  m_literalReplaceMatchDiacritics = matchDiacritics;
  m_literalReplaceRegularExpression = regularExpression;
  m_literalReplaceAll = false;
  m_literalReplaceError.clear();
  const auto reservation = std::numeric_limits<quint64>::max();
  m_literalReplaceIntent = reservation;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_literalReplaceIntent != reservation)
    return false;
  m_literalReplaceIntent = intent;
  emit changed();
  if (epoch != m_epoch || intent != m_literalReplaceIntent ||
      matchTicket != m_findMatchTicket || generation != m_textContextGeneration ||
      !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_literalReplaceIntent) {
      m_unconfirmedEdits.remove(intent);
      m_literalReplaceIntent = m_literalReplaceSourceMatchTicket = 0;
      m_literalReplaceSearch.clear(); m_literalReplacement.clear();
      m_literalReplaceBackward = m_literalReplaceMatchCase =
          m_literalReplaceWholeWords = m_literalReplaceMatchDiacritics =
          m_literalReplaceRegularExpression = false;
      m_literalReplaceError =
          "The document context changed before replacement was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_literalReplaceDeadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, text, replacement, backward, matchCase, context, cursor, anchor,
       selected, epoch, intent, matchTicket, wholeWords, matchDiacritics,
       regularExpression] {
        m_engine->replaceCurrentLiteral(
            text, replacement, backward, matchCase, context, cursor, anchor,
            selected, epoch, intent, matchTicket, wholeWords, matchDiacritics,
            regularExpression);
      });
  return true;
}
bool DocumentSession::replaceAllLiteral(
    const QString &text, const QString &replacement, bool matchCase,
    quint64 expectedEpoch, quint64 expectedContextGeneration, bool wholeWords,
    bool selectionOnly, QRectF scopeCaret, bool matchDiacritics) {
  return startTextReplaceAll(text, replacement, matchCase, expectedEpoch,
                             expectedContextGeneration, wholeWords,
                             selectionOnly, scopeCaret, matchDiacritics, false);
}
bool DocumentSession::replaceAllRegularExpression(
    const QString &pattern, const QString &replacement, bool matchCase,
    quint64 expectedEpoch, quint64 expectedContextGeneration,
    bool matchDiacritics, bool selectionOnly, QRectF scopeCaret) {
  return startTextReplaceAll(pattern, replacement, matchCase, expectedEpoch,
                             expectedContextGeneration, false, selectionOnly,
                             scopeCaret, matchDiacritics, true);
}
bool DocumentSession::startTextReplaceAll(
    const QString &text, const QString &replacement, bool matchCase,
    quint64 expectedEpoch, quint64 expectedContextGeneration, bool wholeWords,
    bool selectionOnly, QRectF scopeCaret, bool matchDiacritics,
    bool regularExpression) {
  if (expectedEpoch != m_epoch ||
      (!selectionOnly && expectedContextGeneration != m_textContextGeneration) ||
      (regularExpression &&
       (!regularExpressionReplaceSupported() || wholeWords ||
        (selectionOnly && !scopedRegularExpressionSupported()))) ||
      (wholeWords && !wholeWordSearchSupported()) ||
      (matchDiacritics && !diacriticSearchSupported()) ||
      !validLiteralSearch(text) || !validLiteralReplacement(replacement) ||
      (!regularExpression && matchCase && replacement == text) ||
      !literalReplaceAllAvailable()) {
    m_literalReplaceError = regularExpression
        ? tr("Replace All requires a writable text document and a nonempty regular expression of up to 1024 characters.")
        : QStringLiteral("Replace All requires the current writable text context and bounded literal values");
    emit changed();
    return false;
  }
  if (selectionOnly &&
      (!literalScopedReplaceAvailable() ||
       expectedContextGeneration != m_textContextGeneration ||
       scopeCaret != m_caret)) {
    m_literalReplaceError = tr("The selected range changed or cannot be verified");
    emit changed();
    return false;
  }
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  m_literalReplaceSourceMatchTicket = 0;
  m_literalReplaceSearch = text;
  m_literalReplacement = replacement;
  m_literalReplaceBackward = false;
  m_literalReplaceMatchCase = matchCase;
  m_literalReplaceWholeWords = wholeWords;
  m_literalReplaceMatchDiacritics = matchDiacritics;
  m_literalReplaceRegularExpression = regularExpression;
  m_literalReplaceAll = true;
  m_literalReplaceError.clear();
  const auto reservation = std::numeric_limits<quint64>::max();
  m_literalReplaceIntent = reservation;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_literalReplaceIntent != reservation)
    return false;
  m_literalReplaceIntent = intent;
  emit changed();
  if (epoch != m_epoch || intent != m_literalReplaceIntent ||
      generation != m_textContextGeneration || !m_ready || m_readOnly ||
      (selectionOnly && scopeCaret != m_caret)) {
    if (epoch == m_epoch && intent == m_literalReplaceIntent) {
      m_unconfirmedEdits.remove(intent);
      m_literalReplaceIntent = 0;
      m_literalReplaceSearch.clear();
      m_literalReplacement.clear();
      m_literalReplaceMatchCase = m_literalReplaceWholeWords = false;
      m_literalReplaceMatchDiacritics = m_literalReplaceRegularExpression =
          m_literalReplaceAll = false;
      m_literalReplaceError =
          "The document context changed before Replace All was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_literalReplaceDeadline->start(45000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, text, replacement, matchCase, context, cursor, anchor,
       generation, epoch, intent, wholeWords, selectionOnly, scopeCaret,
       matchDiacritics, regularExpression] {
        m_engine->replaceAllLiteral(text, replacement, matchCase, context,
                                    cursor, anchor, generation, epoch, intent,
                                    wholeWords, selectionOnly, scopeCaret,
                                    matchDiacritics, regularExpression);
      });
  return true;
}
bool DocumentSession::changeTextCase(const QString &uno, quint64 expectedEpoch,
                                     quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_textCaseError = m_error = reason;
    emit changed();
    return false;
  };
  if (!isTextCaseCommand(uno))
    return reject("Unsupported text-case command");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !textCaseAvailable())
    return reject(
        "Text-case conversion requires the current writable text selection; choose the action again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTextCaseIntent = reservation;
  m_pendingTextCaseContextGeneration = generation;
  m_pendingTextCaseCommand = uno;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingTextCaseIntent != reservation)
    return false;
  m_pendingTextCaseIntent = intent;
  m_textCaseError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingTextCaseIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingTextCaseIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTextCaseIntent = m_pendingTextCaseContextGeneration = 0;
      m_pendingTextCaseCommand.clear();
      m_textCaseError = m_error =
          "The document context changed before text-case conversion was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  // Let the worker's 15 s deadline produce the structured command result.
  // This session deadline is only a fallback if transport or helper delivery
  // itself stalls.
  m_textCaseDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, uno, context, cursor, anchor, generation, epoch, intent] {
        m_engine->changeTextCase(uno, context, cursor, anchor, generation,
                                 epoch, intent);
      });
  return true;
}
bool DocumentSession::applyListAction(const QString &uno, quint64 expectedEpoch,
                                      quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_listActionError = m_error = reason;
    emit changed();
    return false;
  };
  if (!isListActionCommand(uno))
    return reject("Unsupported list action");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !listActionAvailable())
    return reject(
        "List action requires the current writable list item; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingListActionIntent = reservation;
  m_pendingListActionContextGeneration = generation;
  m_pendingListActionCommand = uno;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingListActionIntent != reservation)
    return false;
  m_pendingListActionIntent = intent;
  m_listActionError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingListActionIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingListActionIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingListActionIntent =
          m_pendingListActionContextGeneration = 0;
      m_pendingListActionCommand.clear();
      m_listActionError = m_error =
          "The document context changed before the list action was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_listActionDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, uno, context, cursor, anchor, generation, epoch, intent] {
        m_engine->applyListAction(uno, context, cursor, anchor, generation,
                                  epoch, intent);
      });
  return true;
}
bool DocumentSession::listStructureAvailable(const QString &uno) const {
  return textMutationContextAvailable() && !listStructurePending() &&
      !m_listStructureState->blocked &&
      m_listStructureState->commandAvailable(uno);
}
bool DocumentSession::applyListStructure(const QString &uno,
                                         quint64 expectedEpoch,
                                         quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_listStructureState->error = m_error = reason;
    emit changed();
    emit listStructureFinished(m_epoch, expectedContextGeneration, uno, false,
                               false, reason);
    return false;
  };
  if (!isListStructureCommand(uno))
    return reject(tr("Unsupported list structure command"));
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      !listStructureAvailable(uno) || m_contextText.size() > 65536)
    return reject(tr(
        "List structure action requires the current writable list item; choose it again"));
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  const bool wasDirty = m_dirty;
  const bool wasConfirmedDirty = m_confirmedDirty;
  const bool hadValidatedHistory = m_validatedHistoryBoundary;
  const QString previousDirtyReason = m_dirtyReason;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_listStructureState->reserve(generation, uno, wasDirty, wasConfirmedDirty,
                                hadValidatedHistory, previousDirtyReason);
  const auto intent = markEdited();
  if (epoch != m_epoch || m_listStructureState->intent != reservation)
    return false;
  m_listStructureState->intent = intent;
  m_listStructureState->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_listStructureState->intent || !m_ready ||
      !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || m_listStructureState->blocked ||
      context != m_contextText || cursor != m_contextCursor ||
      anchor != m_contextAnchor || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || !textContextValid() ||
      !(m_contextNoSelection || textSelectionValid()) ||
      !m_listStructureState->commandAvailable(uno)) {
    if (epoch == m_epoch && intent == m_listStructureState->intent) {
      m_unconfirmedEdits.remove(intent);
      m_listStructureState->clearPending();
      const QString reason = tr(
          "The document context changed before the list structure action was sent");
      m_listStructureState->error = m_error = reason;
      m_confirmedDirty = wasConfirmedDirty;
      m_validatedHistoryBoundary = hadValidatedHistory;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_dirtyReason = previousDirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
      emit listStructureFinished(epoch, generation, uno, false, false, reason);
    }
    return false;
  }
  m_listStructureState->deadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, uno, context, cursor, anchor, generation, epoch, intent] {
        m_engine->applyListStructure(uno, context, cursor, anchor, generation,
                                     epoch, intent);
      });
  return true;
}
bool DocumentSession::applyCharacterStyle(
    const QString &styleName, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_error = reason;
    emit changed();
    return false;
  };
  if (styleName.isEmpty() || styleName.size() > 256 ||
      styleName != styleName.trimmed() || styleName.contains(QChar::Null) ||
      styleName.contains('\n') || styleName.contains('\r') ||
      !m_characterStyles.contains(styleName))
    return reject(tr("Invalid character style identity"));
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !characterStyleApplicationAvailable())
    return reject(tr(
        "Character style requires the current writable text context; choose it again"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto intent = markEdited();
  if (epoch != m_epoch || generation != m_textContextGeneration || !m_ready ||
      m_readOnly || !m_characterStyles.contains(styleName)) {
    m_unconfirmedEdits.remove(intent);
    m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
    return reject(tr(
        "The document text context changed before the character style was sent"));
  }
  m_error.clear();
  const auto arguments = QJsonDocument(QJsonObject{
      {"Style", QJsonObject{{"type", "string"}, {"value", styleName}}},
      {"FamilyName",
       QJsonObject{{"type", "string"}, {"value", "CharacterStyles"}}}})
                             .toJson(QJsonDocument::Compact);
  QMetaObject::invokeMethod(m_engine, [this, arguments, intent] {
    m_engine->command(QStringLiteral(".uno:StyleApply"), arguments, intent);
  });
  return true;
}
bool DocumentSession::updateParagraphStyle(
    const QString &styleName, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_paragraphStyleUpdateError = m_error = reason;
    emit changed();
    return false;
  };
  if (styleName.isEmpty() || styleName.size() > 256 ||
      styleName.contains(QChar::Null) || styleName.contains('\n') ||
      styleName.contains('\r'))
    return reject("Invalid paragraph style identity");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !paragraphStyleUpdateAvailable())
    return reject(
        "Update Style requires the current writable paragraph; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingParagraphStyleIntent = reservation;
  m_pendingParagraphStyleContextGeneration = generation;
  m_pendingParagraphStyle = styleName;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingParagraphStyleIntent != reservation)
    return false;
  m_pendingParagraphStyleIntent = intent;
  m_paragraphStyleUpdateError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingParagraphStyleIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingParagraphStyleIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingParagraphStyleIntent =
          m_pendingParagraphStyleContextGeneration = 0;
      m_pendingParagraphStyle.clear();
      m_paragraphStyleUpdateError = m_error =
          "The paragraph context changed before Update Style was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_paragraphStyleDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, styleName, context, cursor, anchor, generation, epoch, intent] {
        m_engine->updateParagraphStyle(
            styleName, context, cursor, anchor, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::createParagraphStyle(
    const QString &styleName, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_paragraphStyleCreationError = m_error = reason;
    emit changed();
    return false;
  };
  if (styleName != styleName.trimmed() || styleName.isEmpty() ||
      styleName.size() > 256 || styleName.contains(QChar::Null) ||
      styleName.contains('\n') || styleName.contains('\r'))
    return reject("Invalid paragraph style name");
  if (m_paragraphStyles.contains(styleName))
    return reject("A paragraph style with this name already exists");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !paragraphStyleCreationAvailable())
    return reject(
        "New Style requires the current writable paragraph; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingParagraphStyleCreationIntent = reservation;
  m_pendingParagraphStyleCreationContextGeneration = generation;
  m_pendingParagraphStyleCreation = styleName;
  const auto intent = markEdited();
  if (epoch != m_epoch ||
      m_pendingParagraphStyleCreationIntent != reservation)
    return false;
  m_pendingParagraphStyleCreationIntent = intent;
  m_paragraphStyleCreationError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingParagraphStyleCreationIntent || !m_ready ||
      m_readOnly) {
    if (epoch == m_epoch &&
        intent == m_pendingParagraphStyleCreationIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingParagraphStyleCreationIntent =
          m_pendingParagraphStyleCreationContextGeneration = 0;
      m_pendingParagraphStyleCreation.clear();
      m_paragraphStyleCreationError = m_error =
          "The paragraph context changed before New Style was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_paragraphStyleCreationDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, styleName, context, cursor, anchor, generation, epoch, intent] {
        m_engine->createParagraphStyle(
            styleName, context, cursor, anchor, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::deleteParagraphStyle(
    const QString &styleName, quint64 expectedCatalogueGeneration,
    quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_paragraphStyleDeletionError = m_error = reason;
    emit changed();
    return false;
  };
  if (styleName != styleName.trimmed() || styleName.isEmpty() ||
      styleName.size() > 256 || styleName.contains(QChar::Null) ||
      styleName.contains('\n') || styleName.contains('\r'))
    return reject("Invalid paragraph style identity");
  if (!m_paragraphStyles.contains(styleName))
    return reject("The paragraph style is no longer present; refresh Styles and choose it again");
  if (expectedEpoch != m_epoch ||
      expectedCatalogueGeneration != m_paragraphStyleCatalogueGeneration ||
      !paragraphStyleDeletionAvailable())
    return reject(
        "Delete Style requires the current writable style catalogue; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_paragraphStyleCatalogueGeneration;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingParagraphStyleDeletionIntent = reservation;
  m_pendingParagraphStyleDeletionCatalogueGeneration = generation;
  m_pendingParagraphStyleDeletion = styleName;
  const auto intent = markEdited();
  if (epoch != m_epoch ||
      m_pendingParagraphStyleDeletionIntent != reservation)
    return false;
  m_pendingParagraphStyleDeletionIntent = intent;
  m_paragraphStyleDeletionError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch ||
      generation != m_paragraphStyleCatalogueGeneration ||
      intent != m_pendingParagraphStyleDeletionIntent || !m_ready ||
      m_readOnly) {
    if (epoch == m_epoch &&
        intent == m_pendingParagraphStyleDeletionIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingParagraphStyleDeletionIntent =
          m_pendingParagraphStyleDeletionCatalogueGeneration = 0;
      m_pendingParagraphStyleDeletion.clear();
      m_paragraphStyleDeletionError = m_error =
          "The style catalogue changed before Delete Style was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_paragraphStyleDeletionDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine, [this, styleName, generation, epoch, intent] {
        m_engine->deleteParagraphStyle(styleName, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::setLanguage(const QString &scope,
                                  const QString &language,
                                  quint64 expectedEpoch,
                                  quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_languageSelectionError = m_error = reason;
    emit changed();
    return false;
  };
  if (languageArgument(scope, language).isEmpty())
    return reject("Unsupported language selection");
  if (scope == "Current" &&
      languageStatusMatchesName(m_languageStatus, language))
    return reject("The current selection already uses this language");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !languageSelectionAvailable() ||
      (language == "LANGUAGE_NONE" && !textSelectionValid()))
    return reject(
        "Language selection requires the current writable text context; choose it again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingLanguageIntent = reservation;
  m_pendingLanguageContextGeneration = generation;
  m_pendingLanguageScope = scope;
  m_pendingLanguageName = language;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingLanguageIntent != reservation)
    return false;
  m_pendingLanguageIntent = intent;
  m_languageSelectionError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingLanguageIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingLanguageIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingLanguageIntent = m_pendingLanguageContextGeneration = 0;
      m_pendingLanguageScope.clear();
      m_pendingLanguageName.clear();
      m_languageSelectionError = m_error =
          "The document context changed before language selection was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_languageDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, scope, language, context, cursor, anchor, generation, epoch,
       intent] {
        m_engine->setLanguage(scope, language, context, cursor, anchor,
                              generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::insertSpecialCharacter(
    const QString &symbols, const QString &fontName, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_specialCharacterError = m_error = reason;
    emit changed();
    return false;
  };
  const auto validText = [](const QString &value, int maximum,
                            bool allowEmpty) {
    if ((!allowEmpty && value.isEmpty()) || value.size() > maximum)
      return false;
    for (int i = 0; i < value.size(); ++i) {
      const auto ch = value.at(i);
      if (ch.isHighSurrogate()) {
        if (i + 1 >= value.size() || !value.at(i + 1).isLowSurrogate())
          return false;
        ++i;
        continue;
      }
      if (ch.isLowSurrogate() || ch.category() == QChar::Other_Control ||
          ch.category() == QChar::Separator_Line ||
          ch.category() == QChar::Separator_Paragraph)
        return false;
    }
    return true;
  };
  if (!validText(symbols, 64, false) || !validText(fontName, 256, true) ||
      (!fontName.isEmpty() && !m_fontFamilies.contains(fontName)))
    return reject("Choose bounded characters and an available document font");
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !specialCharacterAvailable())
    return reject(
        "Special-character insertion requires the current writable text selection; choose the action again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor, anchor = m_contextAnchor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingSpecialCharacterIntent = reservation;
  m_pendingSpecialCharacterContextGeneration = generation;
  m_pendingSpecialCharacterSymbols = symbols;
  m_pendingSpecialCharacterFontName = fontName;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingSpecialCharacterIntent != reservation)
    return false;
  m_pendingSpecialCharacterIntent = intent;
  m_specialCharacterError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingSpecialCharacterIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingSpecialCharacterIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingSpecialCharacterIntent =
          m_pendingSpecialCharacterContextGeneration = 0;
      m_pendingSpecialCharacterSymbols.clear();
      m_pendingSpecialCharacterFontName.clear();
      m_specialCharacterError = m_error =
          "The document context changed before special-character insertion was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_specialCharacterDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, symbols, fontName, context, cursor, anchor, generation, epoch,
       intent] {
        m_engine->insertSpecialCharacter(symbols, fontName, context, cursor,
                                         anchor, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::insertTableOfContents(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableOfContentsError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !tableOfContentsAvailable())
    return reject(
        "Table-of-contents insertion requires the current writable text cursor; choose the action again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableOfContentsIntent = reservation;
  m_pendingTableOfContentsContextGeneration = generation;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingTableOfContentsIntent != reservation)
    return false;
  m_pendingTableOfContentsIntent = intent;
  m_tableOfContentsError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingTableOfContentsIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingTableOfContentsIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableOfContentsIntent =
          m_pendingTableOfContentsContextGeneration = 0;
      m_tableOfContentsError = m_error =
          "The document context changed before table-of-contents insertion was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableOfContentsDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, context, cursor, generation, epoch, intent] {
        m_engine->insertTableOfContents(context, cursor, generation, epoch,
                                        intent);
      });
  return true;
}
bool DocumentSession::insertIndexEntry(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  auto *state = m_indexEntryState.get();
  const auto reject = [&](const QString &reason) {
    state->error = m_error = reason;
    emit changed();
    return false;
  };
  const auto selected = currentTextSelection();
  if (expectedEpoch != m_epoch || !expectedContextGeneration ||
      expectedContextGeneration != m_textContextGeneration ||
      selected.isEmpty() || selected.size() > 4096 || !indexEntryAvailable())
    return reject(tr(
        "Index Entry insertion requires the current writable text selection"));
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  state->wasDirty = m_dirty;
  state->wasConfirmedDirty = m_confirmedDirty;
  state->validatedHistoryBoundary = m_validatedHistoryBoundary;
  state->dirtyReason = m_dirtyReason;
  const auto reservation = std::numeric_limits<quint64>::max();
  state->intent = reservation;
  state->contextGeneration = generation;
  state->selectedText = selected;
  const auto intent = markEdited();
  if (epoch != m_epoch || state->intent != reservation)
    return false;
  state->intent = intent;
  state->error.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != state->intent || selected != currentTextSelection() ||
      !m_ready || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || !state->enabled) {
    if (epoch == m_epoch && intent == state->intent) {
      m_unconfirmedEdits.remove(intent);
      const bool wasDirty = state->wasDirty;
      const bool wasConfirmedDirty = state->wasConfirmedDirty;
      const bool validated = state->validatedHistoryBoundary;
      const auto dirtyReason = state->dirtyReason;
      state->intent = state->contextGeneration = 0;
      state->selectedText.clear();
      state->wasDirty = state->wasConfirmedDirty =
          state->validatedHistoryBoundary = false;
      state->dirtyReason.clear();
      m_confirmedDirty = wasConfirmedDirty;
      m_dirty = wasDirty || !m_unconfirmedEdits.isEmpty();
      m_validatedHistoryBoundary = validated;
      m_dirtyReason = dirtyReason;
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      state->error = m_error = tr(
          "The text selection changed before Index Entry insertion was sent");
      emit changed();
    }
    return false;
  }
  state->deadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, selected, context, cursor, anchor, generation, epoch, intent] {
        m_engine->insertIndexEntry(selected, context, cursor, anchor,
                                   generation, epoch, intent);
      });
  return true;
}

bool DocumentSession::insertTableCaption(
    const QString &caption, quint64 expectedEpoch,
    quint64 expectedContextGeneration,
    quint64 expectedTableContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableCaptionError = m_error = reason;
    emit changed();
    return false;
  };
  const auto normalized = caption.trimmed();
  if (!validUserFacingSingleLineText(normalized))
    return reject(tr(
        "Enter one non-empty caption line of at most 256 characters"));
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      expectedTableContextGeneration != m_tableContextGeneration ||
      !tableCaptionAvailable())
    return reject(tr(
        "Caption insertion requires the current writable table cell; choose the action again"));
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto tableGeneration = m_tableContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int row = m_tableRow, column = m_tableColumn;
  const int rows = m_tableRows, columns = m_tableColumns;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableCaptionIntent = reservation;
  m_pendingTableCaptionContextGeneration = generation;
  m_pendingTableCaptionTableContextGeneration = tableGeneration;
  m_pendingTableCaptionText = normalized;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingTableCaptionIntent != reservation)
    return false;
  m_pendingTableCaptionIntent = intent;
  m_tableCaptionError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      tableGeneration != m_tableContextGeneration ||
      intent != m_pendingTableCaptionIntent || !m_ready || m_readOnly ||
      !m_tableContextValid || row != m_tableRow || column != m_tableColumn ||
      rows != m_tableRows || columns != m_tableColumns ||
      !m_contextNoSelection || !textContextValid()) {
    if (epoch == m_epoch && intent == m_pendingTableCaptionIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableCaptionIntent = m_pendingTableCaptionContextGeneration =
          m_pendingTableCaptionTableContextGeneration = 0;
      m_pendingTableCaptionText.clear();
      m_tableCaptionError = m_error = tr(
          "The table cell changed before caption insertion was sent");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableCaptionDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, normalized, context, cursor, row, column, rows, columns,
       generation, tableGeneration, epoch, intent] {
        m_engine->insertTableCaption(
            normalized, context, cursor, row, column, rows, columns,
            generation, tableGeneration, epoch, intent);
      });
  return true;
}
bool DocumentSession::insertImageCaption(
    const QString &caption, quint64 expectedEpoch,
    const QString &expectedGraphicId,
    quint64 expectedGraphicGeneration) {
  const auto reject = [&](const QString &reason) {
    m_imageCaptionError = m_error = reason;
    emit changed();
    return false;
  };
  const auto normalized = caption.trimmed();
  if (!validUserFacingSingleLineText(normalized))
    return reject(tr(
        "Enter one non-empty caption line of at most 256 characters"));
  if (expectedEpoch != m_epoch || expectedGraphicId != m_writerGraphicId ||
      expectedGraphicGeneration != m_graphicGeneration ||
      !imageCaptionAvailable())
    return reject(tr(
        "Caption insertion requires the current writable image selection; choose the action again"));
  const auto epoch = m_epoch;
  const auto graphicId = m_writerGraphicId;
  const auto graphicGeneration = m_graphicGeneration;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingImageCaptionIntent = reservation;
  m_pendingImageCaptionGraphicGeneration = graphicGeneration;
  m_pendingImageCaptionGraphicId = graphicId;
  m_pendingImageCaptionText = normalized;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingImageCaptionIntent != reservation)
    return false;
  m_pendingImageCaptionIntent = intent;
  m_imageCaptionError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || graphicId != m_writerGraphicId ||
      graphicGeneration != m_graphicGeneration ||
      intent != m_pendingImageCaptionIntent || !m_ready || m_readOnly ||
      !m_nativeEditStateKnown || m_viewReadOnly ||
      !m_graphicSelectionKnown || !m_graphicSelectionActive) {
    if (epoch == m_epoch && intent == m_pendingImageCaptionIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingImageCaptionIntent =
          m_pendingImageCaptionGraphicGeneration = 0;
      m_pendingImageCaptionGraphicId.clear();
      m_pendingImageCaptionText.clear();
      m_imageCaptionError = m_error = tr(
          "The selected image changed before caption insertion was sent");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_imageCaptionDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, normalized, graphicId, graphicGeneration, epoch, intent] {
        m_engine->insertImageCaption(normalized, graphicId,
                                     graphicGeneration, epoch, intent);
      });
  return true;
}
bool DocumentSession::updateTableOfContents(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableOfContentsUpdateError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !tableOfContentsUpdateAvailable())
    return reject(tr(
        "Table-of-contents update requires the current writable index cursor; choose the action again"));
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableOfContentsUpdateIntent = reservation;
  m_pendingTableOfContentsUpdateContextGeneration = generation;
  const auto intent = markEdited();
  if (epoch != m_epoch ||
      m_pendingTableOfContentsUpdateIntent != reservation)
    return false;
  m_pendingTableOfContentsUpdateIntent = intent;
  m_tableOfContentsUpdateError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingTableOfContentsUpdateIntent || !m_ready ||
      m_readOnly) {
    if (epoch == m_epoch &&
        intent == m_pendingTableOfContentsUpdateIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableOfContentsUpdateIntent =
          m_pendingTableOfContentsUpdateContextGeneration = 0;
      m_tableOfContentsUpdateError = m_error = tr(
          "The document context changed before the table of contents was updated");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableOfContentsUpdateDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, context, cursor, generation, epoch, intent] {
        m_engine->updateTableOfContents(context, cursor, generation, epoch,
                                        intent);
      });
  return true;
}
bool DocumentSession::updateFields(quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_fieldsUpdateError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !fieldsUpdateAvailable())
    return reject(tr(
        "Update Fields requires the current writable document; choose the action again"));
  const auto epoch = m_epoch;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingFieldsUpdateIntent = reservation;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingFieldsUpdateIntent != reservation)
    return false;
  m_pendingFieldsUpdateIntent = intent;
  m_fieldsUpdateError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || intent != m_pendingFieldsUpdateIntent || !m_ready ||
      m_readOnly || m_viewReadOnly) {
    if (epoch == m_epoch && intent == m_pendingFieldsUpdateIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingFieldsUpdateIntent = 0;
      m_fieldsUpdateError = m_error = tr(
          "The document context changed before its fields were updated");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_fieldsUpdateDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, epoch, intent] { m_engine->updateFields(epoch, intent); });
  return true;
}
bool DocumentSession::updateCurrentField(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_currentFieldUpdateState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !currentFieldUpdateAvailable())
    return reject(tr(
        "Update Selected Field requires the current supported writable field"));

  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  const auto ticket = m_currentFieldUpdateState->begin(generation);
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      ticket != m_currentFieldUpdateState->ticket || !m_ready || m_readOnly ||
      !m_contextNoSelection) {
    if (epoch == m_epoch && ticket == m_currentFieldUpdateState->ticket) {
      const auto problem = tr(
          "The selected field changed before it could be updated");
      m_currentFieldUpdateState->finish(problem, false);
      m_error = problem;
      emit changed();
    }
    return false;
  }
  m_currentFieldUpdateState->deadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, text, cursor, anchor, generation, epoch, ticket] {
        m_engine->updateCurrentField(text, cursor, anchor, generation, epoch,
                                     ticket);
      });
  return true;
}
bool DocumentSession::removeTableOfContents(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableOfContentsRemovalError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !tableOfContentsRemovalAvailable())
    return reject(tr(
        "Table-of-contents removal requires the current writable index cursor; choose the action again"));
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableOfContentsRemovalIntent = reservation;
  m_pendingTableOfContentsRemovalContextGeneration = generation;
  const auto intent = markEdited();
  if (epoch != m_epoch ||
      m_pendingTableOfContentsRemovalIntent != reservation)
    return false;
  m_pendingTableOfContentsRemovalIntent = intent;
  m_tableOfContentsRemovalError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingTableOfContentsRemovalIntent || !m_ready ||
      m_readOnly) {
    if (epoch == m_epoch &&
        intent == m_pendingTableOfContentsRemovalIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableOfContentsRemovalIntent =
          m_pendingTableOfContentsRemovalContextGeneration = 0;
      m_tableOfContentsRemovalError = m_error = tr(
          "The document context changed before the table of contents was removed");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableOfContentsRemovalDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, context, cursor, generation, epoch, intent] {
        m_engine->removeTableOfContents(context, cursor, generation, epoch,
                                        intent);
      });
  return true;
}
bool DocumentSession::editTableOfContents(
    const QString &title, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_tableOfContentsEditError = m_error = reason;
    emit changed();
    return false;
  };
  const auto normalized = title.trimmed();
  bool validTitle = !normalized.isEmpty() && normalized.size() <= 256;
  for (qsizetype i = 0; validTitle && i < normalized.size(); ++i) {
    const auto character = normalized.at(i);
    if (character.category() == QChar::Other_Control ||
        character == QChar::LineSeparator ||
        character == QChar::ParagraphSeparator ||
        (character.isHighSurrogate() &&
         (i + 1 >= normalized.size() ||
          !normalized.at(++i).isLowSurrogate())) ||
        character.isLowSurrogate())
      validTitle = false;
  }
  if (!validTitle)
    return reject(tr(
        "Enter a single non-empty table-of-contents title of at most 256 characters"));
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !tableOfContentsEditAvailable())
    return reject(tr(
        "Table-of-contents edit requires the current writable index cursor; choose the action again"));
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingTableOfContentsEditIntent = reservation;
  m_pendingTableOfContentsEditContextGeneration = generation;
  m_pendingTableOfContentsEditTitle = normalized;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingTableOfContentsEditIntent != reservation)
    return false;
  m_pendingTableOfContentsEditIntent = intent;
  m_tableOfContentsEditError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingTableOfContentsEditIntent || !m_ready ||
      m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingTableOfContentsEditIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingTableOfContentsEditIntent =
          m_pendingTableOfContentsEditContextGeneration = 0;
      m_pendingTableOfContentsEditTitle.clear();
      m_tableOfContentsEditError = m_error = tr(
          "The document changed before the table of contents was edited");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_tableOfContentsEditDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, normalized, context, cursor, generation, epoch, intent] {
        m_engine->editTableOfContents(normalized, context, cursor, generation,
                                     epoch, intent);
      });
  return true;
}
bool DocumentSession::insertFormulaObject(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_formulaObjectError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !formulaObjectAvailable())
    return reject(
        "Formula Object insertion requires the current writable text cursor; choose the action again");
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingFormulaObjectIntent = reservation;
  m_pendingFormulaObjectContextGeneration = generation;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingFormulaObjectIntent != reservation)
    return false;
  m_pendingFormulaObjectIntent = intent;
  m_formulaObjectError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      intent != m_pendingFormulaObjectIntent || !m_ready || m_readOnly) {
    if (epoch == m_epoch && intent == m_pendingFormulaObjectIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingFormulaObjectIntent =
          m_pendingFormulaObjectContextGeneration = 0;
      m_formulaObjectError = m_error =
          "The document context changed before Formula Object insertion was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_formulaObjectDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, context, cursor, generation, epoch, intent] {
        m_engine->insertFormulaObject(context, cursor, generation, epoch,
                                      intent);
      });
  return true;
}
bool DocumentSession::insertPageBreak(quint64 expectedEpoch) {
  if (expectedEpoch != m_epoch || !pageBreakAvailable()) {
    m_error = "Page break requires an available writable text cursor; choose the action again";
    emit changed(); return false;
  }
  const auto text = m_contextText; const int cursor = m_contextCursor;
  const auto epoch = m_epoch;
  // Reserve before markEdited emits signals: reentrant dispatch cannot queue a second insertion.
  m_pageBreakPending = true;
  const auto intent = markEdited();
  if (epoch != m_epoch || !m_pageBreakPending || !m_ready || m_readOnly) return false;
  m_pendingPageBreakIntent = intent; m_error.clear(); emit changed();
  QMetaObject::invokeMethod(m_engine, [this, text, cursor, epoch, intent] {
    m_engine->insertPageBreak(text, cursor, epoch, intent);
  });
  QTimer::singleShot(15000, this, [this, epoch, intent] {
    if (epoch != m_epoch || intent != m_pendingPageBreakIntent) return;
    m_error = "Page break has no native acknowledgement; unsaved state remains protected";
    emit changed(); // Keep the pending fence and dirty protection for late receipt/recovery.
  });
  return true;
}
bool DocumentSession::insertFootnote(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertFootnote", expectedEpoch);
}
bool DocumentSession::insertLineBreak(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertLinebreak", expectedEpoch);
}
bool DocumentSession::insertColumnBreak(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertColumnBreak", expectedEpoch);
}
bool DocumentSession::insertNonBreakingSpace(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertNonBreakingSpace", expectedEpoch);
}
bool DocumentSession::insertNonBreakingHyphen(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertHardHyphen", expectedEpoch);
}
bool DocumentSession::insertSoftHyphen(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertSoftHyphen", expectedEpoch);
}
bool DocumentSession::insertEndnote(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertEndnote", expectedEpoch);
}
bool DocumentSession::insertPlainTextContentControl(
    quint64 expectedEpoch, quint64 expectedContextGeneration) {
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !plainTextContentControlAvailable()) {
    m_error = tr(
        "Plain Text Content Control requires a current writable text selection outside a table; choose the action again");
    emit changed();
    return false;
  }
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  m_notePending = true;
  m_pendingNoteContextGeneration = generation;
  m_pendingNoteCommand = ".uno:InsertPlainTextContentControl";
  const auto intent = markEdited();
  if (epoch != m_epoch || !m_notePending || !m_ready || m_readOnly)
    return false;
  m_pendingNoteIntent = intent;
  m_error.clear();
  emit changed();
  QMetaObject::invokeMethod(
      m_engine,
      [this, text, cursor, anchor, generation, epoch, intent] {
        m_engine->insertPlainTextContentControl(
            text, cursor, anchor, generation, epoch, intent);
      });
  QTimer::singleShot(15000, this, [this, epoch, intent, generation] {
    if (epoch != m_epoch || intent != m_pendingNoteIntent ||
        generation != m_pendingNoteContextGeneration ||
        m_pendingNoteCommand != ".uno:InsertPlainTextContentControl")
      return;
    m_error = tr(
        "Plain Text Content Control has no native acknowledgement; unsaved state remains protected");
    emit changed();
  });
  return true;
}
bool DocumentSession::insertPageNumberField(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertPageNumberField", expectedEpoch);
}
bool DocumentSession::insertPageCountField(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertPageCountField", expectedEpoch);
}
bool DocumentSession::insertFixedDateField(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertDateField", expectedEpoch);
}
bool DocumentSession::insertTitleField(quint64 expectedEpoch) {
  return insertAutomaticContent(".uno:InsertTitleField", expectedEpoch);
}
bool DocumentSession::insertBookmark(const QString &name, quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_bookmarkState->insertionError = reason;
    m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !bookmarkInsertionAvailable())
    return reject("Bookmark insertion requires an available writable text cursor; choose the action again");
  if (const auto error = bookmarkNameError(name); !error.isEmpty())
    return reject(error);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const auto epoch = m_epoch;
  // Reserve before markEdited emits signals so reentrant UI cannot queue a
  // second name while Core still owns the first request.
  m_bookmarkState->insertionPending = true;
  const auto intent = markEdited();
  if (epoch != m_epoch || !m_bookmarkState->insertionPending || !m_ready || m_readOnly)
    return false;
  m_bookmarkState->insertionIntent = intent;
  m_bookmarkState->insertionName = name;
  m_bookmarkState->insertionError.clear(); m_error.clear(); emit changed();
  QMetaObject::invokeMethod(m_engine, [this, name, text, cursor, epoch, intent] {
    m_engine->insertBookmark(name, text, cursor, epoch, intent);
  });
  m_bookmarkState->insertionDeadline->start(15000);
  return true;
}
bool DocumentSession::insertSection(const QString &name,
                                    quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_sectionState->insertionError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !sectionInsertionAvailable())
    return reject(tr("Section insertion requires an available writable text cursor; choose the action again"));
  if (const auto error = sectionNameError(name); !error.isEmpty())
    return reject(error);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const auto epoch = m_epoch;
  m_sectionState->insertionPending = true;
  const auto intent = markEdited();
  if (epoch != m_epoch || !m_sectionState->insertionPending || !m_ready || m_readOnly)
    return false;
  m_sectionState->insertionIntent = intent;
  m_sectionState->insertionName = name;
  m_sectionState->insertionError.clear(); m_error.clear(); emit changed();
  QMetaObject::invokeMethod(
      m_engine, [this, name, text, cursor, epoch, intent] {
        m_engine->insertSection(name, text, cursor, epoch, intent);
      });
  m_sectionState->insertionDeadline->start(15000);
  return true;
}
bool DocumentSession::renameOnlySection(const QString &name,
                                        quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_sectionState->renameError = m_error = localizedSectionRenameError(reason);
    emit changed();
    return false;
  };
  if (const auto error = sectionNameError(name); !error.isEmpty())
    return reject(error);
  if (expectedEpoch != m_epoch || !sectionRenameAvailable())
    return reject(
        "Section rename is unavailable in the current native context");
  const auto epoch = m_epoch;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_sectionState->renameIntent = reservation;
  m_sectionState->renameName = name;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_sectionState->renameIntent != reservation)
    return false;
  m_sectionState->renameIntent = intent;
  m_sectionState->renameError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || intent != m_sectionState->renameIntent ||
      !m_ready || m_readOnly || !m_sectionState->renameEnabled) {
    if (epoch == m_epoch && intent == m_sectionState->renameIntent) {
      m_unconfirmedEdits.remove(intent);
      m_sectionState->renameIntent = 0;
      m_sectionState->renameName.clear();
      m_sectionState->renameError = m_error = localizedSectionRenameError(
          "The document changed before the section was renamed");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      emit changed();
    }
    return false;
  }
  m_sectionState->renameDeadline->start(16000);
  QMetaObject::invokeMethod(m_engine, [this, name, epoch, intent] {
    m_engine->renameOnlySection(name, epoch, intent);
  });
  return true;
}
bool DocumentSession::removeOnlySection(quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_sectionState->removalError = m_error = localizedSectionRemovalError(reason);
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !sectionRemovalAvailable())
    return reject(
        "Section removal is unavailable in the current native context");
  const auto epoch = m_epoch;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_sectionState->removalIntent = reservation;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_sectionState->removalIntent != reservation)
    return false;
  m_sectionState->removalIntent = intent;
  m_sectionState->removalError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || intent != m_sectionState->removalIntent ||
      !m_ready || m_readOnly || m_viewReadOnly || m_recoveryRequired ||
      !m_nativeEditStateKnown || !m_sectionState->renameEnabled) {
    if (epoch == m_epoch && intent == m_sectionState->removalIntent) {
      m_unconfirmedEdits.remove(intent);
      m_sectionState->removalIntent = 0;
      m_sectionState->removalError = m_error = localizedSectionRemovalError(
          "The document changed before the section was removed");
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      if (m_unconfirmedEdits.isEmpty())
        m_visualEditPending = false;
      if (!savePending())
        m_lifecycle = m_dirty ? Editing : DocumentOpen;
      emit changed();
    }
    return false;
  }
  m_sectionState->removalDeadline->start(16000);
  QMetaObject::invokeMethod(m_engine, [this, epoch, intent] {
    m_engine->removeOnlySection(epoch, intent);
  });
  return true;
}
bool DocumentSession::insertHyperlink(const QString &text, const QString &url,
                                      quint64 expectedEpoch,
                                      quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_hyperlinkState->insertionError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !hyperlinkInsertionAvailable())
    return reject("Hyperlink insertion requires the current writable text selection; choose the action again");
  if (const auto error = hyperlinkInputError(text, url); !error.isEmpty())
    return reject(error);
  if (textSelectionValid() && text != hyperlinkSelectionText())
    return reject("Selected-text hyperlink insertion must preserve the current text");
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  m_hyperlinkState->insertionPending = true;
  const auto intent = markEdited();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      !m_hyperlinkState->insertionPending || !m_ready || m_readOnly)
    return false;
  m_hyperlinkState->beginInsertion(intent, generation, text, url);
  m_error.clear();
  emit changed();
  QMetaObject::invokeMethod(m_engine,
      [this, text, url, context, cursor, anchor, generation, epoch, intent] {
    m_engine->insertHyperlink(text, url, context, cursor, anchor, generation,
                              epoch, intent);
  });
  m_hyperlinkState->insertionDeadline->start(15000);
  return true;
}
bool DocumentSession::confirmHyperlinkOpen(quint64 expectedEpoch,
                                           quint64 expectedRequestId) {
  if (expectedEpoch != m_epoch ||
      !m_hyperlinkState->matchesOpen(expectedRequestId) || !m_ready ||
      m_recoveryRequired) {
    m_hyperlinkState->openError =
        tr("The document or hyperlink request changed before it was opened");
    emit changed();
    return false;
  }
  const auto epoch = m_epoch;
  const auto request = m_hyperlinkState->openRequestId;
  const auto target = m_hyperlinkState->openUrl;
  m_hyperlinkState->resetOpen();
  const bool opened = QDesktopServices::openUrl(target);
  m_hyperlinkState->openError = opened
      ? QString()
      : tr("The operating system did not accept this hyperlink target");
  emit changed();
  emit hyperlinkOpenFinished(epoch, request, target, opened,
                             m_hyperlinkState->openError);
  return opened;
}
bool DocumentSession::cancelHyperlinkOpen(quint64 expectedEpoch,
                                          quint64 expectedRequestId) {
  if (expectedEpoch != m_epoch ||
      !m_hyperlinkState->matchesOpen(expectedRequestId))
    return false;
  const auto target = m_hyperlinkState->openUrl;
  m_hyperlinkState->resetOpen();
  m_hyperlinkState->openError.clear();
  emit changed();
  emit hyperlinkOpenFinished(expectedEpoch, expectedRequestId, target, false,
                             {});
  return true;
}
bool DocumentSession::requestHyperlinkOpenAtCursor(quint64 expectedEpoch) {
  if (expectedEpoch != m_epoch || !m_ready || m_recoveryRequired ||
      hyperlinkOpenPending() || exclusiveDocumentOperationPending() ||
      savePending() || exportPending())
    return false;
  QMetaObject::invokeMethod(m_engine, [this] {
    m_engine->command(".uno:OpenHyperlinkOnCursor", {}, 0);
  });
  return true;
}
bool DocumentSession::insertReference(
    const QString &target, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_referenceState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !referenceInsertionAvailable())
    return reject("Cross-reference insertion requires the current writable text cursor; choose the action again");
  if (const auto error = referenceTargetError(target); !error.isEmpty())
    return reject(error);
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  m_referenceState->pending = true;
  const auto intent = markEdited();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      !m_referenceState->pending || !m_ready || m_readOnly)
    return false;
  m_referenceState->begin(intent, generation, target);
  m_error.clear();
  emit changed();
  QMetaObject::invokeMethod(m_engine,
      [this, target, context, cursor, generation, epoch, intent] {
    m_engine->insertReference(target, context, cursor, generation, epoch, intent);
  });
  m_referenceState->deadline->start(15000);
  return true;
}
bool DocumentSession::insertComment(
    const QString &text, const QString &author, quint64 expectedEpoch,
    quint64 expectedContextGeneration) {
  const auto reject = [&](const QString &reason) {
    m_commentError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedContextGeneration != m_textContextGeneration ||
      !commentInsertionAvailable())
    return reject("Comment insertion requires the current writable text cursor or selection; choose the action again");
  if (const auto error = commentInputError(text, author); !error.isEmpty())
    return reject(error);
  const auto context = m_contextText;
  const int cursor = m_contextCursor;
  const int anchor = m_contextAnchor;
  const auto epoch = m_epoch;
  const auto generation = m_textContextGeneration;
  m_commentPending = true;
  const auto intent = markEdited();
  if (epoch != m_epoch || generation != m_textContextGeneration ||
      !m_commentPending || !m_ready || m_readOnly)
    return false;
  m_pendingCommentIntent = intent;
  m_pendingCommentContextGeneration = generation;
  m_pendingCommentText = text;
  m_pendingCommentAuthor = author;
  m_commentError.clear(); m_error.clear(); emit changed();
  QMetaObject::invokeMethod(
      m_engine,
      [this, text, author, context, cursor, anchor, generation, epoch, intent] {
        m_engine->insertComment(text, author, context, cursor, anchor,
                                generation, epoch, intent);
      });
  QTimer::singleShot(15000, this,
      [this, epoch, intent, generation, text, author] {
    if (epoch != m_epoch || intent != m_pendingCommentIntent ||
        generation != m_pendingCommentContextGeneration ||
        text != m_pendingCommentText || author != m_pendingCommentAuthor)
      return;
    m_commentPending = false;
    m_commentBlocked = true;
    m_pendingCommentIntent = m_pendingCommentContextGeneration = 0;
    m_pendingCommentText.clear(); m_pendingCommentAuthor.clear();
    m_commentError =
        "Comment insertion timed out; reopen before retrying. Unsaved state remains protected";
    m_error = m_commentError;
    emit changed();
    emit commentInsertionFinished(epoch, generation, text, author, false,
                                  m_commentError);
  });
  return true;
}
bool DocumentSession::goToComment(const QString &id,
                                  quint64 expectedCatalogueGeneration,
                                  quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_commentNavigationError = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !expectedCatalogueGeneration ||
      expectedCatalogueGeneration != m_commentCatalogueGeneration ||
      !commentNavigationAvailable())
    return reject("Comment navigation requires the current comment list");
  const auto found = std::find_if(
      m_comments.cbegin(), m_comments.cend(), [&](const QVariant &value) {
        return value.toMap().value("id").toString() == id;
      });
  if (!commentIdentityError(id).isEmpty() || found == m_comments.cend())
    return reject("The selected comment is no longer available");
  invalidateBookmarkNavigationSelection();
  const auto epoch = m_epoch;
  const auto generation = m_commentCatalogueGeneration;
  const auto ticket = ++m_nextCommentNavigationTicket;
  m_commentNavigationTicket = ticket;
  m_pendingCommentNavigationGeneration = generation;
  m_pendingCommentNavigationId = id;
  m_commentNavigationError.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_commentCatalogueGeneration ||
      ticket != m_commentNavigationTicket || !m_ready) {
    if (ticket == m_commentNavigationTicket) {
      m_commentNavigationTicket = 0;
      m_pendingCommentNavigationGeneration = 0;
      m_pendingCommentNavigationId.clear();
    }
    return reject("The document changed before comment navigation");
  }
  m_commentNavigationDeadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine, [this, id, generation, epoch, ticket] {
        m_engine->goToComment(id, generation, epoch, ticket);
      });
  return true;
}
bool DocumentSession::commentDeletionContextAvailable() const {
  if (!m_ready || !m_nativeEditStateKnown || m_readOnly ||
      m_recoveryRequired || savePending() ||
      exportPending() || pageNavigationPending() || findPending() ||
      literalReplacePending() ||
      tableSelectionPending() || commentNavigationPending() ||
      exclusiveDocumentOperationPending() || m_commentPending ||
      m_commentDeletionBlocked || !m_commentCatalogueError.isEmpty() ||
      !m_commentCatalogueGeneration)
    return false;
  return true;
}
bool DocumentSession::commentDeletionAvailable() const {
  if (!commentDeletionContextAvailable() ||
      !commentIdentityError(m_selectedCommentId).isEmpty())
    return false;
  return std::any_of(
      m_comments.cbegin(), m_comments.cend(), [this](const QVariant &value) {
        return value.toMap().value("id").toString() == m_selectedCommentId;
      });
}
bool DocumentSession::deleteComment(const QString &id,
                                    quint64 expectedCatalogueGeneration,
                                    quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_commentDeletionError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !m_ready || !m_nativeEditStateKnown ||
      m_readOnly ||
      m_recoveryRequired || savePending() || exportPending() ||
      pageNavigationPending() || findPending() || literalReplacePending() ||
      tableSelectionPending() ||
      commentNavigationPending() || exclusiveDocumentOperationPending() ||
      m_commentPending || m_commentDeletionBlocked ||
      !m_commentCatalogueError.isEmpty() || !expectedCatalogueGeneration ||
      expectedCatalogueGeneration != m_commentCatalogueGeneration)
    return reject("Comment deletion requires the current writable comment list");
  if (!commentIdentityError(id).isEmpty())
    return reject("Comment identity is unavailable or malformed");
  const auto found = std::find_if(
      m_comments.cbegin(), m_comments.cend(), [&](const QVariant &value) {
        return value.toMap().value("id").toString() == id;
      });
  if (found == m_comments.cend())
    return reject("The selected comment is no longer available");
  const auto epoch = m_epoch;
  const auto generation = m_commentCatalogueGeneration;
  const auto intent = markEdited();
  if (epoch != m_epoch || generation != m_commentCatalogueGeneration ||
      !m_ready || m_readOnly)
    return false;
  m_pendingCommentDeletionIntent = intent;
  m_pendingCommentDeletionGeneration = generation;
  m_pendingCommentDeletionId = id;
  m_commentDeletionError.clear();
  m_error.clear();
  emit changed();
  QMetaObject::invokeMethod(
      m_engine, [this, id, generation, epoch, intent] {
        m_engine->deleteComment(id, generation, epoch, intent);
      });
  QTimer::singleShot(15000, this, [this, epoch, intent, generation, id] {
    if (epoch != m_epoch || intent != m_pendingCommentDeletionIntent ||
        generation != m_pendingCommentDeletionGeneration ||
        id != m_pendingCommentDeletionId)
      return;
    m_pendingCommentDeletionIntent = 0;
    m_pendingCommentDeletionGeneration = 0;
    m_pendingCommentDeletionId.clear();
    m_commentDeletionBlocked = true;
    m_commentDeletionError =
        "Comment deletion timed out; reopen before retrying. Unsaved state remains protected";
    m_error = m_commentDeletionError;
    emit changed();
    emit commentDeletionFinished(epoch, generation, id, false,
                                 m_commentDeletionError);
  });
  return true;
}
bool DocumentSession::goToRedline(const QString &id,
                                  quint64 expectedCatalogueGeneration,
                                  quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_redlineNavigationError = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !m_ready || m_recoveryRequired ||
      savePending() || exportPending() || pageNavigationPending() ||
      findPending() || literalReplacePending() || tableSelectionPending() ||
      commentNavigationPending() ||
      exclusiveDocumentOperationPending() || redlineNavigationPending() ||
      m_redlineNavigationBlocked || !m_redlineCatalogueError.isEmpty() ||
      !expectedCatalogueGeneration ||
      expectedCatalogueGeneration != m_redlineCatalogueGeneration)
    return reject("Tracked-change navigation requires the current revision list");
  const auto found = std::find_if(
      m_redlines.cbegin(), m_redlines.cend(), [&](const QVariant &value) {
        return value.toMap().value("id").toString() == id;
      });
  if (!redlineIdentityError(id).isEmpty() || found == m_redlines.cend())
    return reject("The selected tracked change is no longer available");
  invalidateBookmarkNavigationSelection();
  const auto epoch = m_epoch;
  const auto generation = m_redlineCatalogueGeneration;
  const auto ticket = ++m_nextRedlineNavigationTicket;
  m_redlineNavigationTicket = ticket;
  m_pendingRedlineNavigationGeneration = generation;
  m_pendingRedlineNavigationId = id;
  m_redlineNavigationError.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_redlineCatalogueGeneration ||
      ticket != m_redlineNavigationTicket || !m_ready) {
    if (ticket == m_redlineNavigationTicket) {
      m_redlineNavigationTicket = 0;
      m_pendingRedlineNavigationGeneration = 0;
      m_pendingRedlineNavigationId.clear();
    }
    return reject("The document changed before tracked-change navigation");
  }
  m_redlineNavigationDeadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine, [this, id, generation, epoch, ticket] {
        m_engine->goToRedline(id, generation, epoch, ticket);
      });
  return true;
}
bool DocumentSession::redlineDecisionAvailable() const {
  if (!m_ready || !m_nativeEditStateKnown || m_readOnly || m_viewReadOnly ||
      m_recoveryRequired || savePending() || exportPending() ||
      pageNavigationPending() || findPending() || literalReplacePending() ||
      tableSelectionPending() ||
      commentNavigationPending() || exclusiveDocumentOperationPending() ||
      redlineNavigationPending() || m_commentPending ||
      m_redlineDecisionState->blocked || !m_redlineCatalogueError.isEmpty() ||
      !m_redlineCatalogueGeneration ||
      !redlineIdentityError(m_selectedRedlineId).isEmpty())
    return false;
  return std::any_of(
      m_redlines.cbegin(), m_redlines.cend(), [this](const QVariant &value) {
        return value.toMap().value("id").toString() == m_selectedRedlineId;
      });
}
bool DocumentSession::decideRedline(const QString &id, bool accept,
                                    quint64 expectedCatalogueGeneration,
                                    quint64 expectedEpoch) {
  return startRedlineDecision(
      id,
      accept ? RedlineDecisionAction::Accept : RedlineDecisionAction::Reject,
      false, false, expectedCatalogueGeneration, expectedEpoch);
}
bool DocumentSession::decideRedlineAndMoveToNext(
    const QString &id, bool accept, quint64 expectedCatalogueGeneration,
    quint64 expectedEpoch) {
  return startRedlineDecision(
      id,
      accept ? RedlineDecisionAction::Accept : RedlineDecisionAction::Reject,
      false, true, expectedCatalogueGeneration, expectedEpoch);
}
bool DocumentSession::redlineBulkDecisionAvailable() const {
  return m_ready && m_nativeEditStateKnown && !m_readOnly && !m_viewReadOnly &&
      !m_recoveryRequired && !savePending() && !exportPending() &&
      !pageNavigationPending() && !findPending() &&
      !literalReplacePending() && !tableSelectionPending() &&
      !commentNavigationPending() && !exclusiveDocumentOperationPending() &&
      !redlineNavigationPending() && !m_commentPending &&
      !m_redlineDecisionState->blocked && m_redlineCatalogueError.isEmpty() &&
      m_redlineCatalogueGeneration && !m_redlines.isEmpty();
}
bool DocumentSession::decideAllRedlines(
    bool accept, quint64 expectedCatalogueGeneration,
    quint64 expectedEpoch) {
  return startRedlineDecision(
      {},
      accept ? RedlineDecisionAction::Accept : RedlineDecisionAction::Reject,
      true, false, expectedCatalogueGeneration, expectedEpoch);
}
bool DocumentSession::redlineReinstateAvailable() const {
  if (!redlineDecisionAvailable())
    return false;
  const auto found = std::find_if(
      m_redlines.cbegin(), m_redlines.cend(), [this](const QVariant &value) {
        return value.toMap().value("id").toString() == m_selectedRedlineId;
      });
  if (found == m_redlines.cend())
    return false;
  return RedlineDecisionWorkerState::isReinstateSupportedType(
      found->toMap().value("type").toString());
}
bool DocumentSession::reinstateRedline(const QString &id,
                                       quint64 expectedCatalogueGeneration,
                                       quint64 expectedEpoch) {
  return startRedlineDecision(id, RedlineDecisionAction::Reinstate, false,
                              false, expectedCatalogueGeneration,
                              expectedEpoch);
}
bool DocumentSession::setTrackedChangesVisible(bool visible,
                                               quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_trackedChangesVisibilityError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !trackedChangesVisibilityAvailable())
    return reject(
        "Tracked-change visibility requires the current native view state");
  if (visible == m_trackedChangesVisible) {
    m_trackedChangesVisibilityError.clear();
    m_error.clear();
    emit changed();
    return true;
  }
  const auto epoch = m_epoch;
  const auto ticket = ++m_nextTrackedChangesVisibilityTicket;
  m_trackedChangesVisibilityTicket = ticket;
  m_trackedChangesVisibilityTarget = visible;
  m_trackedChangesVisibilityError.clear();
  m_error.clear();
  emit changed();
  m_trackedChangesVisibilityDeadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine, [this, visible, epoch, ticket] {
        m_engine->setTrackedChangesVisible(visible, epoch, ticket);
      });
  return true;
}
bool DocumentSession::setFormattingMarksVisible(bool visible,
                                                quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_formattingMarksError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !formattingMarksAvailable())
    return reject("Formatting marks require the current native view state");
  if (visible == m_formattingMarksVisible) {
    m_formattingMarksError.clear();
    m_error.clear();
    emit changed();
    return true;
  }
  const auto epoch = m_epoch;
  const auto ticket = ++m_nextFormattingMarksTicket;
  m_formattingMarksTicket = ticket;
  m_formattingMarksTarget = visible;
  m_formattingMarksError.clear();
  m_error.clear();
  emit changed();
  m_formattingMarksDeadline->start(15000);
  QMetaObject::invokeMethod(m_engine, [this, visible, epoch, ticket] {
    m_engine->setFormattingMarks(visible, epoch, ticket);
  });
  return true;
}
bool DocumentSession::setViewLayoutMode(const QString &mode,
                                        quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_viewLayoutState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !viewLayoutAvailable())
    return reject(tr("Page view layout requires the current Writer view"));
  if (mode != QStringLiteral("single") &&
      mode != QStringLiteral("automatic") &&
      mode != QStringLiteral("book"))
    return reject(tr("Page view layout mode is unavailable"));
  if (mode == m_viewLayoutState->mode) {
    m_viewLayoutState->error.clear();
    m_error.clear();
    emit changed();
    return true;
  }
  const auto epoch = m_epoch;
  const auto ticket = m_viewLayoutState->begin(mode);
  emit changed();
  m_viewLayoutState->deadline->start(15000);
  QMetaObject::invokeMethod(m_engine, [this, mode, epoch, ticket] {
    m_engine->setViewLayout(mode, epoch, ticket);
  });
  return true;
}
bool DocumentSession::setSelectionMode(int mode, quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_selectionModeState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !selectionModeAvailable())
    return reject(tr("Selection mode requires the current Writer view state"));
  if (mode < 0 || mode > 3)
    return reject(tr("Selection mode is unavailable"));
  if (mode == m_selectionModeState->mode) {
    m_selectionModeState->error.clear();
    m_error.clear();
    emit changed();
    return true;
  }
  const auto epoch = m_epoch;
  const auto ticket = m_selectionModeState->begin(mode);
  emit changed();
  m_selectionModeState->deadline->start(15000);
  QMetaObject::invokeMethod(m_engine, [this, mode, epoch, ticket] {
    m_engine->setSelectionMode(mode, epoch, ticket);
  });
  return true;
}
// Record dispatch order, not numeric intent order. Direct observers can
// submit another input while markEdited publishes a reservation.
void DocumentSession::expectHistoryAfter(quint64 intent) {
  if (!intent)
    return;
  m_historyInput = intent;
  m_historyInputPending = true;
  emit changed();
}
bool DocumentSession::applyUndoRedoHistory(
    const QString &commandId, int steps, quint64 expectedEpoch,
    quint64 expectedGeneration) {
  if (m_publishingEdit)
    return false;
  const auto reject = [&](const QString &reason) {
    m_error = reason;
    emit changed();
    return false;
  };
  if (!m_ready || m_readOnly || expectedEpoch != m_epoch ||
      !undoRedoHistoryKnown() ||
      expectedGeneration != m_undoRedoHistoryGeneration)
    return reject(tr("Undo/Redo history changed; open the list again"));
  const auto arguments = undoRedoStepArguments(commandId, steps);
  if (arguments.isEmpty())
    return reject(tr("Undo/Redo history command is unavailable"));
  const auto &history = commandId == QStringLiteral("edit.undo")
      ? m_undoHistory : m_redoHistory;
  if (steps > history.size())
    return reject(tr("Undo/Redo history step is unavailable"));
  if (listStructurePending()) {
    m_listStructureState->error = tr(
        "Wait for list structure action to finish before another document action");
    return reject(m_listStructureState->error);
  }
  if (tableDistributeRowsPending()) {
    m_tableDistributeRowsState->error = tr(
        "Wait for Distribute Rows Evenly to finish before another document action");
    return reject(m_tableDistributeRowsState->error);
  }
  m_error.clear();
  command(commandId == QStringLiteral("edit.undo")
              ? QStringLiteral(".uno:Undo")
              : QStringLiteral(".uno:Redo"),
          arguments);
  return true;
}
bool DocumentSession::setSpellcheckEnabled(bool enabled,
                                           quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_spellcheckError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !spellcheckAvailable())
    return reject(tr(
        "Automatic spellcheck requires a current native state and an isolated dictionary"));
  if (enabled == m_spellcheckEnabled) {
    m_spellcheckError.clear();
    m_error.clear();
    emit changed();
    return true;
  }
  const auto epoch = m_epoch;
  const auto ticket = ++m_nextSpellcheckTicket;
  m_spellcheckTicket = ticket;
  m_spellcheckTarget = enabled;
  m_spellcheckError.clear();
  m_error.clear();
  emit changed();
  m_spellcheckDeadline->start(15000);
  QMetaObject::invokeMethod(m_engine, [this, enabled, epoch, ticket] {
    m_engine->setSpellOnline(enabled, epoch, ticket);
  });
  return true;
}
bool DocumentSession::setOnlineAutoFormatEnabled(bool enabled,
                                                 quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_onlineAutoFormatState->error = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !onlineAutoFormatAvailable())
    return reject(tr(
        "Automatic formatting while typing requires an editable Writer text view"));
  if (enabled == m_onlineAutoFormatState->enabled) {
    m_onlineAutoFormatState->error.clear();
    m_error.clear();
    emit changed();
    return true;
  }
  const auto epoch = m_epoch;
  const auto ticket = m_onlineAutoFormatState->begin(enabled);
  m_error.clear();
  emit changed();
  m_onlineAutoFormatState->deadline->start(15000);
  QMetaObject::invokeMethod(m_engine, [this, enabled, epoch, ticket] {
    m_engine->setOnlineAutoFormat(enabled, epoch, ticket);
  });
  return true;
}
bool DocumentSession::setFormatPaintbrushActive(bool active, bool persistent,
                                                quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_formatPaintbrushError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !formatPaintbrushAvailable())
    return reject(tr(
        "Clone Formatting requires the current writable native state"));
  if (active == m_formatPaintbrushActive) {
    m_formatPaintbrushError.clear();
    m_error.clear();
    emit changed();
    return true;
  }
  const auto epoch = m_epoch;
  const auto ticket = ++m_nextFormatPaintbrushTicket;
  m_formatPaintbrushTicket = ticket;
  m_formatPaintbrushTarget = active;
  m_formatPaintbrushError.clear();
  m_error.clear();
  emit changed();
  m_formatPaintbrushDeadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine, [this, active, persistent, epoch, ticket] {
        m_engine->setFormatPaintbrush(active, persistent, epoch, ticket);
      });
  return true;
}
bool DocumentSession::startRedlineDecision(
    const QString &id, RedlineDecisionAction action, bool bulk, bool moveToNext,
    quint64 expectedCatalogueGeneration, quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    const auto localized = action == RedlineDecisionAction::Reinstate
        ? localizedRedlineDecisionError(reason)
        : reason;
    m_redlineDecisionState->error = m_error = localized;
    emit changed();
    return false;
  };
  if (!isValidRedlineDecisionAction(int(action)))
    return reject("Use a supported tracked-change action");
  if (action == RedlineDecisionAction::Reinstate && (bulk || moveToNext))
    return reject("Reject but Track operates on one selected tracked change");
  if (expectedEpoch != m_epoch || !m_ready || !m_nativeEditStateKnown ||
      m_readOnly || m_viewReadOnly || m_recoveryRequired || savePending() || exportPending() ||
      pageNavigationPending() || findPending() || literalReplacePending() ||
      tableSelectionPending() ||
      commentNavigationPending() || exclusiveDocumentOperationPending() ||
      redlineNavigationPending() || m_commentPending ||
      m_redlineDecisionState->blocked || !m_redlineCatalogueError.isEmpty() ||
      !expectedCatalogueGeneration ||
      expectedCatalogueGeneration != m_redlineCatalogueGeneration)
    return reject("Tracked-change decision requires the current writable revision list");
  if (m_redlines.isEmpty())
    return reject("No tracked changes are available for this decision");
  if (bulk && moveToNext)
    return reject("Bulk tracked-change decisions cannot move to one next revision");
  if (!bulk) {
    if (!redlineIdentityError(id).isEmpty())
      return reject("Tracked-change identity is unavailable or malformed");
    if ((moveToNext || action == RedlineDecisionAction::Reinstate) &&
        id != m_selectedRedlineId)
      return reject(action == RedlineDecisionAction::Reinstate
                        ? QStringLiteral(
                              "Reject but Track requires a selected tracked insertion or deletion")
                        : QStringLiteral(
                              "Select the current tracked change before deciding it"));
    const auto found = std::find_if(
        m_redlines.cbegin(), m_redlines.cend(), [&](const QVariant &value) {
          return value.toMap().value("id").toString() == id;
        });
    if (found == m_redlines.cend())
      return reject("The selected tracked change is no longer available");
    if (action == RedlineDecisionAction::Reinstate &&
        !RedlineDecisionWorkerState::isReinstateSupportedType(
            found->toMap().value("type").toString()))
      return reject("Reject but Track supports only tracked insertions and deletions");
  }
  const auto epoch = m_epoch;
  const auto generation = m_redlineCatalogueGeneration;
  const auto intent = markEdited();
  if (epoch != m_epoch || generation != m_redlineCatalogueGeneration ||
      !m_ready || m_readOnly)
    return false;
  m_redlineDecisionState->begin(intent, generation, id, action, bulk,
                                moveToNext);
  m_error.clear();
  emit changed();
  m_redlineDecisionState->deadline->start(15000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, id, generation, action, bulk, moveToNext, epoch, intent] {
        m_engine->decideRedline(id, generation, action, bulk, moveToNext,
                                epoch, intent);
      });
  return true;
}
bool DocumentSession::insertAutomaticContent(const QString &uno,
                                             quint64 expectedEpoch) {
  const bool available = uno == ".uno:InsertLinebreak" ? lineBreakAvailable()
      : uno == ".uno:InsertColumnBreak" ? columnBreakAvailable()
      : uno == ".uno:InsertNonBreakingSpace" ? nonBreakingSpaceAvailable()
      : uno == ".uno:InsertHardHyphen" ? nonBreakingHyphenAvailable()
      : uno == ".uno:InsertSoftHyphen" ? softHyphenAvailable()
      : uno == ".uno:InsertPageNumberField" ? pageNumberFieldAvailable()
      : uno == ".uno:InsertPageCountField" ? pageCountFieldAvailable()
      : uno == ".uno:InsertDateField" ? fixedDateFieldAvailable()
      : uno == ".uno:InsertTitleField" ? titleFieldAvailable()
      : uno == ".uno:InsertFootnote" ? footnoteAvailable()
      : uno == ".uno:InsertEndnote" ? endnoteAvailable() : false;
  if (expectedEpoch != m_epoch || !available) {
    m_error = "Automatic content insertion requires an available writable text cursor; choose the action again";
    emit changed(); return false;
  }
  const auto text = m_contextText; const int cursor = m_contextCursor;
  const auto epoch = m_epoch;
  m_notePending = true;
  const auto intent = markEdited();
  if (epoch != m_epoch || !m_notePending || !m_ready || m_readOnly) return false;
  m_pendingNoteIntent = intent; m_pendingNoteCommand = uno; m_error.clear(); emit changed();
  QMetaObject::invokeMethod(m_engine, [this, uno, text, cursor, epoch, intent] {
    m_engine->insertAutomaticContent(uno, text, cursor, epoch, intent);
  });
  QTimer::singleShot(15000, this, [this, epoch, intent, uno] {
    if (epoch != m_epoch || intent != m_pendingNoteIntent || uno != m_pendingNoteCommand) return;
    m_error = "Automatic content insertion has no native acknowledgement; unsaved state remains protected";
    emit changed();
  });
  return true;
}
bool DocumentSession::insertTable(int rows, int columns, quint64 expectedEpoch) {
  // Match the official dialog's initial controls and the existing private
  // profile workflow: no heading row and rows allowed to split across pages.
  return insertTableWithOptions(rows, columns, false, false, expectedEpoch);
}
bool DocumentSession::insertTableWithOptions(int rows, int columns,
                                             bool heading, bool dontSplit,
                                             quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_error = reason; emit changed(); emit tableInsertionRejected(reason); return false;
  };
  if (expectedEpoch != m_epoch || !tableInsertionAvailable())
    return reject(insertionUnavailableReason(expectedEpoch));
  if (rows < 1 || rows > 32 || columns < 1 || columns > 32 || rows * columns > 256 ||
      m_contextText.size() > 65536)
    return reject("Use 1–32 rows/columns and at most 256 cells within the text-context budget");
  const auto text = m_contextText; const int cursor = m_contextCursor;
  const auto epoch = m_epoch, intent = markEdited();
  if (epoch != m_epoch) return reject("The document changed before table insertion");
  m_error.clear();
  QMetaObject::invokeMethod(m_engine, [this, rows, columns, heading, dontSplit,
                                       text, cursor, epoch, intent] {
    m_engine->insertTable(rows, columns, text, cursor, epoch, intent,
                          heading, dontSplit);
  });
  return true;
}
bool DocumentSession::insertImage(const QUrl &url, quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_error = reason; emit changed(); emit imageInsertionRejected(reason); return false;
  };
  if (expectedEpoch != m_epoch || !imageInsertionAvailable())
    return reject(insertionUnavailableReason(expectedEpoch));
  const QFileInfo file(url.toLocalFile());
  if (url.isEmpty() || !url.isLocalFile() || !file.isFile() || !file.isReadable() ||
      file.size() < 1 || file.size() > embeddedImageFileLimit ||
      embeddedImageFormat(file.suffix()).isEmpty() ||
      m_contextText.size() > 65536)
    return reject(QCoreApplication::translate("ImageInsertion", invalidEmbeddedImage));
  const auto text = m_contextText; const int cursor = m_contextCursor;
  const auto epoch = m_epoch, intent = markEdited();
  if (epoch != m_epoch) return reject("The document changed before image insertion");
  m_error.clear();
  QMetaObject::invokeMethod(m_engine, [this, path=file.absoluteFilePath(), text, cursor, epoch, intent] {
    m_engine->insertImage(path, text, cursor, epoch, intent);
  });
  return true;
}
bool DocumentSession::replaceImage(
    const QUrl &url, quint64 expectedEpoch,
    quint64 expectedGraphicGeneration) {
  const auto reject = [&](const QString &reason) {
    m_imageReplacementError = m_error = reason;
    emit changed();
    emit imageReplacementFinished(m_epoch, expectedGraphicGeneration,
                                  m_writerGraphicId, false, reason);
    return false;
  };
  if (expectedEpoch != m_epoch ||
      expectedGraphicGeneration != m_graphicGeneration ||
      !imageReplacementAvailable())
    return reject(
        "Image replacement requires the current writable image selection; choose it again");
  const QFileInfo file(url.toLocalFile());
  const auto format = embeddedImageFormat(file.suffix());
  const auto invalidImage = [&] {
    return reject(QCoreApplication::translate("ImageInsertion", invalidEmbeddedImage));
  };
  if (url.isEmpty() || !url.isLocalFile() || !file.isAbsolute() ||
      !file.isFile() || !file.isReadable() || file.size() < 1 ||
      file.size() > embeddedImageFileLimit || format.isEmpty())
    return invalidImage();
  QFile source(file.absoluteFilePath());
  if (!source.open(QIODevice::ReadOnly))
    return invalidImage();
  const auto bytes = source.read(embeddedImageFileLimit + 1);
  if (bytes.size() != file.size() || bytes.size() > embeddedImageFileLimit)
    return invalidImage();
  const auto epoch = m_epoch;
  const auto generation = m_graphicGeneration;
  const auto id = m_writerGraphicId;
  const auto reservation = std::numeric_limits<quint64>::max();
  m_pendingImageReplacementIntent = reservation;
  m_pendingImageReplacementGraphicGeneration = generation;
  m_pendingImageReplacementGraphicId = id;
  const auto intent = markEdited();
  if (epoch != m_epoch || m_pendingImageReplacementIntent != reservation)
    return false;
  m_pendingImageReplacementIntent = intent;
  m_imageReplacementError.clear();
  m_error.clear();
  emit changed();
  if (epoch != m_epoch || generation != m_graphicGeneration ||
      id != m_writerGraphicId ||
      intent != m_pendingImageReplacementIntent || !m_ready || m_readOnly ||
      m_viewReadOnly) {
    if (epoch == m_epoch && intent == m_pendingImageReplacementIntent) {
      m_unconfirmedEdits.remove(intent);
      m_pendingImageReplacementIntent =
          m_pendingImageReplacementGraphicGeneration = 0;
      m_pendingImageReplacementGraphicId.clear();
      m_imageReplacementError = m_error =
          "The selected image changed before image replacement was sent";
      m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      emit changed();
    }
    return false;
  }
  m_imageReplacementDeadline->start(16000);
  QMetaObject::invokeMethod(
      m_engine,
      [this, bytes, format, id, generation, epoch, intent] {
        m_engine->replaceImage(bytes, format, id, generation, epoch, intent);
      });
  return true;
}
bool DocumentSession::insertDocument(const QUrl &url,
                                     quint64 expectedEpoch) {
  const auto reject = [&](const QString &reason) {
    m_documentInsertionError = m_error = reason;
    emit changed();
    return false;
  };
  if (expectedEpoch != m_epoch || !documentInsertionAvailable())
    return reject(tr("Text from File requires the current writable text cursor."));
  const QFileInfo file(url.toLocalFile());
  if (url.isEmpty() || !url.isLocalFile() || !file.isAbsolute() ||
      !file.isFile() || !file.isReadable() || file.size() < 1 ||
      file.size() > 32 * 1024 * 1024 ||
      file.suffix().compare("odt", Qt::CaseInsensitive) ||
      m_contextText.size() > 65536)
    return reject(
        tr("Choose a local OpenDocument Text file within 32 MiB."));
  QFile source(file.absoluteFilePath());
  if (!source.open(QIODevice::ReadOnly))
    return reject(tr("The selected document cannot be read."));
  const QByteArray bytes = source.readAll();
  if (bytes.size() != file.size())
    return reject(tr("The selected document changed while it was being read."));
  const QByteArray sha256 =
      QCryptographicHash::hash(bytes, QCryptographicHash::Sha256);
  const auto text = m_contextText;
  const int cursor = m_contextCursor;
  const auto epoch = m_epoch;
  const auto sourceName = file.fileName();
  const auto intent = markEdited();
  if (epoch != m_epoch)
    return reject(tr("The document changed before insertion."));
  m_pendingDocumentInsertionIntent = intent;
  m_pendingDocumentInsertionName = sourceName;
  m_documentInsertionError.clear();
  m_error.clear();
  emit changed();
  QMetaObject::invokeMethod(
      m_engine,
      [this, path = file.absoluteFilePath(), sourceName, sha256, text, cursor,
       epoch, intent] {
        m_engine->insertDocument(path, sourceName, sha256, text, cursor, epoch,
                                 intent);
      });
  return true;
}
bool DocumentSession::rejectSaveDuringEditPublication(const QUrl *copyTarget) {
  if (!m_publishingEdit)
    return false;
  // A direct failure observer may itself try to save. Keep the original
  // refusal single-shot, without another changed() or any request mutation.
  if (!m_reportingEarlySave) {
    QScopedValueRollback<bool> reporting(m_reportingEarlySave, true);
    if (copyTarget)
      emit savedCopy(false, *copyTarget);
    else
      emit saved(false);
  }
  return true;
}
void DocumentSession::saveCopy(const QUrl &url, quint64 expectedEpoch) {
  saveCopyWithFormat(url, QStringLiteral("odt"), expectedEpoch);
}
void DocumentSession::saveCopyWithFormat(const QUrl &url,
                                         const QString &format,
                                         quint64 expectedEpoch) {
  const auto reject = [this, target = url](const QString &error) {
    m_error = error;
    emit changed();
    emit savedCopy(false, target);
  };
  // Reentry must not replace the target or manufacture a failure receipt for
  // the request already in flight.
  if (copyPending() || savePending() || exportPending() ||
      literalReplacePending())
    return;
  if (rejectSaveDuringEditPublication(&url))
    return;
  if (exclusiveDocumentOperationPending()) {
    const auto problem = tableDistributeRowsPending()
        ? tr("Wait for Distribute Rows Evenly to finish before saving")
        : tr("Wait for the current document action to finish before saving a copy");
    if (tableDistributeRowsPending())
      m_tableDistributeRowsState->error = problem;
    reject(problem);
    return;
  }
  if (!m_ready || m_recoveryRequired || expectedEpoch != m_epoch) {
    reject(tr("The document changed or is unavailable; choose Save a Copy again"));
    return;
  }
  const auto path = url.toLocalFile();
  const QFileInfo targetInfo(path);
  if (url.isEmpty() || !url.isLocalFile() || path.isEmpty() ||
      !targetInfo.isAbsolute() || targetInfo.isDir() ||
      !saveCopyFormatMatches(format, targetInfo.suffix())) {
    reject(tr("Choose a local filename that matches the selected Save a Copy format."));
    return;
  }
  bool sameFile = false;
  std::error_code error;
  const QFileInfo sourceInfo(m_path);
  const bool sourceIdentityAvailable =
      m_path.isEmpty() || (sourceInfo.exists() && sourceInfo.isFile());
  const bool targetExists = targetInfo.exists() || targetInfo.isSymLink();
  const bool targetKindSafe =
      !targetExists || (targetInfo.isFile() && !targetInfo.isSymLink());
  if (!m_path.isEmpty()) {
#ifdef Q_OS_WIN
    sameFile = std::filesystem::equivalent(path.toStdWString(),
                                           m_path.toStdWString(), error);
#else
    sameFile = std::filesystem::equivalent(
        QFile::encodeName(path).constData(),
        QFile::encodeName(m_path).constData(), error);
#endif
  }
  const bool identityVerified =
      !error || (sourceIdentityAvailable && !targetExists &&
                 error == std::errc::no_such_file_or_directory);
  if ((!m_path.isEmpty() && QFileInfo(path).absoluteFilePath() ==
                                QFileInfo(m_path).absoluteFilePath()) ||
      sameFile || !sourceIdentityAvailable || !targetKindSafe ||
      !identityVerified) {
    reject(tr("Save a Copy cannot overwrite the editable document or an unverified file alias"));
    return;
  }
  m_copyRequest = ++m_nextCopyRequest;
  m_copyPath = targetInfo.absoluteFilePath();
  m_copyOutputStateUnknown = false;
  m_error.clear();
  const auto request = m_copyRequest;
  const auto epoch = m_epoch;
  emit changed();
  QMetaObject::invokeMethod(
      m_engine, [this, path = m_copyPath, epoch, request, format] {
        m_engine->saveCopy(path, epoch, request, format);
      });
  QTimer::singleShot(
      30000, this,
      [this, epoch, request,
       target = QUrl::fromLocalFile(m_copyPath)] {
        if (epoch != m_epoch || m_copyRequest != request)
          return;
        m_copyRequest = 0;
        m_copyOutputStateUnknown = true;
        m_ready = false;
        m_recoveryRequired = m_dirty;
        m_lifecycle = TimedOut;
        m_error = tr(
            "Save a Copy confirmation timed out; output file state is unknown");
        emit changed();
        emit savedCopy(false, target);
      });
}

void DocumentSession::exportPdf(const QUrl &url, quint64 expectedEpoch) {
  exportPortable(url, expectedEpoch, PortableExportKind::Pdf);
}
bool DocumentSession::pdfPageRangeValid(const QString &range,
                                       int observedPageCount) const {
  return observedPageCount == physicalPageCount() &&
         !canonicalPdfPageRange(range, observedPageCount).isEmpty();
}
void DocumentSession::exportPdfPages(const QUrl &url, const QString &range,
                                     int observedPageCount, quint64 expectedEpoch) {
  exportPortable(url, expectedEpoch, PortableExportKind::Pdf,
                 {PdfPageSelection{range, observedPageCount}, {}, {}, {}});
}
void DocumentSession::exportPdfWithOptions(
    const QUrl &url, const QString &range, int observedPageCount,
    bool losslessImages, quint64 expectedEpoch) {
  exportPdfWithOptions(url, range, observedPageCount, losslessImages, 0,
                       expectedEpoch);
}
void DocumentSession::exportPdfWithOptions(
    const QUrl &url, const QString &range, int observedPageCount,
    bool losslessImages, int jpegQuality, quint64 expectedEpoch,
    int imageResolutionDpi, bool viewAfterExport) {
  PdfExportOptions options{std::nullopt, losslessImages, {}, {}};
  if (imageResolutionDpi != -1)
    options.imageResolutionDpi = imageResolutionDpi;
  // No explicit quality is sent for lossless or for the legacy overload.
  if (jpegQuality)
    options.jpegQuality = jpegQuality;
  if (!range.isEmpty() || observedPageCount != 0)
    options.pages = PdfPageSelection{range, observedPageCount};
  exportPortable(url, expectedEpoch, PortableExportKind::Pdf, options, viewAfterExport);
}
void DocumentSession::exportEpub(const QUrl &url, quint64 expectedEpoch) {
  exportPortable(url, expectedEpoch, PortableExportKind::Epub);
}
void DocumentSession::exportHtml(const QUrl &url, quint64 expectedEpoch) {
  exportPortable(url, expectedEpoch, PortableExportKind::Html);
}
void DocumentSession::exportPortable(const QUrl &url, quint64 expectedEpoch,
                                     PortableExportKind kind,
                                     PdfExportOptions options,
                                     bool viewAfterExport) {
  const auto label = [kind] {
    if (kind == PortableExportKind::Epub)
      return QStringLiteral("EPUB");
    if (kind == PortableExportKind::Html)
      return QStringLiteral("HTML");
    return QStringLiteral("PDF");
  }();
  const auto suffix = [kind] {
    if (kind == PortableExportKind::Epub)
      return QStringLiteral("epub");
    if (kind == PortableExportKind::Html)
      return QStringLiteral("html");
    return QStringLiteral("pdf");
  }();
  const auto reject = [this, target = url, kind](const QString &error) {
    m_error = error;
    emit changed();
    if (kind == PortableExportKind::Epub)
      emit exportedEpub(false, target);
    else if (kind == PortableExportKind::Html)
      emit exportedHtml(false, target);
    else
      emit exportedPdf(false, target);
  };
  if (exportPending() || savePending() || copyPending() ||
      literalReplacePending())
    return;
  if (textToTablePending()) {
    reject(tr("Wait for Text to Table to finish before %1 export").arg(label));
    return;
  }
  if (sortPending()) {
    reject(tr("Wait for Sort to finish before %1 export").arg(label));
    return;
  }
  if (documentPropertiesPending()) {
    reject(tr("Wait for Document Properties to finish before %1 export")
               .arg(label));
    return;
  }
  if (paragraphIndentsPending()) {
    const auto problem = tr(
        "Wait for Paragraph indents to finish before %1 export").arg(label);
    m_paragraphIndentState->error = problem;
    reject(problem);
    return;
  }
  if (tableLayoutPending()) {
    const auto problem =
        tr("Wait for Table Properties to finish before %1 export").arg(label);
    m_tableLayoutState->error = problem;
    reject(problem);
    return;
  }
  if (splitTablePending()) {
    const auto problem =
        tr("Wait for Split Table to finish before %1 export").arg(label);
    m_tableSplitState->error = problem;
    reject(problem);
    return;
  }
  if (tableDistributeRowsPending()) {
    const auto problem = tr(
        "Wait for Distribute Rows Evenly to finish before %1 export").arg(label);
    m_tableDistributeRowsState->error = problem;
    reject(problem);
    return;
  }
  if (pageColumnsPending()) {
    const auto problem =
        tr("Wait for Page columns to finish before %1 export").arg(label);
    m_pageColumnsState->error = problem;
    reject(problem);
    return;
  }
  if (characterFormatPending()) {
    const auto problem = tr(
        "Wait for Character format to finish before %1 export").arg(label);
    m_characterFormatState->error = problem;
    reject(problem);
    return;
  }
  if (listStructurePending()) {
    const auto problem = tr(
        "Wait for list structure action to finish before %1 export").arg(label);
    m_listStructureState->error = problem;
    reject(problem);
    return;
  }
  if (bookmarkDeletionPending()) {
    reject(tr("Wait for bookmark deletion to finish before %1 export")
               .arg(label));
    return;
  }
  if (bookmarkNavigationPending()) {
    reject(tr("Wait for bookmark navigation to finish before %1 export")
               .arg(label));
    return;
  }
  if (tableOfContentsPending()) {
    reject(tr("Wait for table-of-contents insertion to finish before %1 export")
               .arg(label));
    return;
  }
  if (tableOfContentsUpdatePending()) {
    reject(tr("Wait for table-of-contents update to finish before %1 export")
               .arg(label));
    return;
  }
  if (fieldsUpdatePending()) {
    reject(tr("Wait for field update to finish before %1 export").arg(label));
    return;
  }
  if (tableOfContentsRemovalPending()) {
    reject(tr("Wait for table-of-contents removal to finish before %1 export")
               .arg(label));
    return;
  }
  if (tableOfContentsEditPending()) {
    reject(tr("Wait for table-of-contents edit to finish before %1 export")
               .arg(label));
    return;
  }
  if (sectionRenamePending()) {
    reject(tr("Wait for section rename to finish before %1 export").arg(label));
    return;
  }
  if (sectionRemovalPending()) {
    reject(tr("Wait for section removal to finish before %1 export").arg(label));
    return;
  }
  if (formulaObjectPending()) {
    reject(tr("Wait for Formula Object insertion to finish before %1 export")
               .arg(label));
    return;
  }
  if (reviewOperationPending()) {
    reject(tr("Wait for review actions to finish before %1 export").arg(label));
    return;
  }
  if (!m_ready || m_recoveryRequired || expectedEpoch != m_epoch) {
    reject(tr("The document changed or is unavailable; choose %1 export again")
               .arg(label));
    return;
  }
  if (!options.validImageCompression()) {
    reject(tr("JPEG quality must be from 1 to 100 and applies only to JPEG compression."));
    return;
  }
  if (!options.validImageResolution()) {
    reject(tr("PDF image resolution must be from 75 to 1200 DPI."));
    return;
  }
  if (auto &pages = options.pages; pages) {
    if (pages->observedPageCount != physicalPageCount()) {
      reject(tr("The page count changed; choose PDF pages again"));
      return;
    }
    pages->range = canonicalPdfPageRange(pages->range, pages->observedPageCount);
    if (pages->range.isEmpty()) {
      reject(tr("Choose a valid PDF page range"));
      return;
    }
  }
  const auto path = url.toLocalFile();
  if (url.isEmpty() || !url.isLocalFile() || path.isEmpty() ||
      QFileInfo(path).suffix().compare(suffix, Qt::CaseInsensitive)) {
    reject(tr("Choose a local %1 filename").arg(label));
    return;
  }
  std::error_code error;
#ifdef Q_OS_WIN
  const bool sameFile = std::filesystem::equivalent(path.toStdWString(), m_path.toStdWString(), error);
#else
  const bool sameFile = std::filesystem::equivalent(QFile::encodeName(path).constData(), QFile::encodeName(m_path).constData(), error);
#endif
  if (path == m_path || sameFile || (error && error != std::errc::no_such_file_or_directory)) {
    reject(tr("%1 export cannot overwrite the editable document or an unverified file alias")
               .arg(label));
    return;
  }
  m_exportRequest = ++m_nextExportRequest;
  m_exportPath = path;
  m_exportKind = kind;
  m_exportViewPdf = kind == PortableExportKind::Pdf && viewAfterExport;
  m_error.clear();
  const auto request = m_exportRequest, epoch = m_epoch;
  emit changed();
  QMetaObject::invokeMethod(m_engine, [this, path, epoch, request, kind, options] {
    if (kind == PortableExportKind::Epub)
      m_engine->exportEpub(path, epoch, request);
    else if (kind == PortableExportKind::Html)
      m_engine->exportHtml(path, epoch, request);
    else
      m_engine->exportPdf(path, epoch, request, options);
  });
  QTimer::singleShot(30000, this,
      [this, epoch, request, kind, target = QUrl::fromLocalFile(path)] {
    if (epoch != m_epoch || m_exportRequest != request ||
        m_exportKind != kind)
      return;
    m_exportRequest = 0;
    m_exportKind = PortableExportKind::None;
    m_exportViewPdf = false;
    m_ready = false;
    m_recoveryRequired = m_dirty;
    m_lifecycle = TimedOut;
    const QString timedOutLabel = kind == PortableExportKind::Epub
        ? QStringLiteral("EPUB")
        : kind == PortableExportKind::Html ? QStringLiteral("HTML")
                                           : QStringLiteral("PDF");
    m_error = tr("%1 export confirmation timed out; output file state is unknown")
                  .arg(timedOutLabel);
    emit changed();
    if (kind == PortableExportKind::Epub)
      emit exportedEpub(false, target);
    else if (kind == PortableExportKind::Html)
      emit exportedHtml(false, target);
    else
      emit exportedPdf(false, target);
  });
}
void DocumentSession::saveAs(const QUrl &url, const QString &format, quint64 expectedEpoch) {
  if (savePending() || copyPending() || exportPending() ||
      literalReplacePending())
    return; // Do not interrupt another request's confirmation.
  if (rejectSaveDuringEditPublication())
    return;
  if (imageResizePending()) {
    m_imageResizeError = m_error =
        tr("Wait for image resizing to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (textToTablePending()) {
    m_error = tr("Wait for Text to Table to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (sortPending()) {
    m_error = tr("Wait for Sort to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (documentPropertiesPending()) {
    m_error = tr("Wait for Document Properties to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (paragraphIndentsPending()) {
    m_paragraphIndentState->error = m_error = tr(
        "Wait for Paragraph indents to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableLayoutPending()) {
    m_tableLayoutState->error = m_error = tr(
        "Wait for Table Properties to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (splitTablePending()) {
    m_tableSplitState->error = m_error = tr(
        "Wait for Split Table to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableDistributeRowsPending()) {
    m_tableDistributeRowsState->error = m_error = tr(
        "Wait for Distribute Rows Evenly to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (pageColumnsPending()) {
    m_pageColumnsState->error = m_error = tr(
        "Wait for Page columns to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (characterFormatPending()) {
    m_characterFormatState->error = m_error = tr(
        "Wait for Character format to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (listStructurePending()) {
    m_listStructureState->error = m_error = tr(
        "Wait for list structure action to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (bookmarkDeletionPending()) {
    m_error = tr("Wait for bookmark deletion to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (bookmarkNavigationPending()) {
    m_error = tr("Wait for bookmark navigation to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsPending()) {
    m_error = "Wait for table-of-contents insertion to finish before saving";
    emit changed();
    emit saved(false);
    return;
  }
  if (tableCaptionPending() || imageCaptionPending()) {
    m_error = tr("Wait for caption insertion to finish before saving");
    if (tableCaptionPending())
      m_tableCaptionError = m_error;
    if (imageCaptionPending())
      m_imageCaptionError = m_error;
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsUpdatePending()) {
    m_error = tr("Wait for table-of-contents update to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (fieldsUpdatePending()) {
    m_error = tr("Wait for field update to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsRemovalPending()) {
    m_error = tr("Wait for table-of-contents removal to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsEditPending()) {
    m_error = tr("Wait for table-of-contents edit to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (sectionRenamePending()) {
    m_error = tr("Wait for section rename to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (sectionRemovalPending()) {
    m_error = tr("Wait for section removal to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (formulaObjectPending()) {
    m_error = "Wait for Formula Object insertion to finish before saving";
    emit changed();
    emit saved(false);
    return;
  }
  if (reviewOperationPending()) {
    m_error = "Wait for comment deletion to finish before saving";
    emit changed();
    emit saved(false);
    return;
  }
  if (expectedEpoch != m_epoch || !m_ready) {
    m_error = "The document changed; choose Save As again";
  } else if (url.isEmpty() || !url.isLocalFile() || url.toLocalFile().isEmpty()) {
    // An empty URL means in-place Save in the legacy API, never Save As.
    m_error = "Choose a local filename for Save As";
  } else if ((format != "odt" && format != "docx") ||
             QFileInfo(url.toLocalFile()).suffix().toLower() != format) {
    m_error = "The filename extension must match the selected ODT or DOCX format";
  } else {
    save(url);
    return;
  }
  emit changed();
  emit saved(false);
}
void DocumentSession::save(const QUrl &url) {
  if (savePending() || copyPending() || exportPending() ||
      literalReplacePending())
    return;
  if (rejectSaveDuringEditPublication())
    return;
  if (imageResizePending()) {
    m_imageResizeError = m_error =
        tr("Wait for image resizing to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (textToTablePending()) {
    m_error = tr("Wait for Text to Table to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (sortPending()) {
    m_error = tr("Wait for Sort to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (documentPropertiesPending()) {
    m_error = tr("Wait for Document Properties to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (paragraphIndentsPending()) {
    m_paragraphIndentState->error = m_error = tr(
        "Wait for Paragraph indents to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableLayoutPending()) {
    m_tableLayoutState->error = m_error = tr(
        "Wait for Table Properties to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (splitTablePending()) {
    m_tableSplitState->error = m_error = tr(
        "Wait for Split Table to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableDistributeRowsPending()) {
    m_tableDistributeRowsState->error = m_error = tr(
        "Wait for Distribute Rows Evenly to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (pageColumnsPending()) {
    m_pageColumnsState->error = m_error = tr(
        "Wait for Page columns to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (characterFormatPending()) {
    m_characterFormatState->error = m_error = tr(
        "Wait for Character format to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (listStructurePending()) {
    m_listStructureState->error = m_error = tr(
        "Wait for list structure action to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (bookmarkDeletionPending()) {
    m_error = tr("Wait for bookmark deletion to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (bookmarkNavigationPending()) {
    m_error = tr("Wait for bookmark navigation to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsPending()) {
    m_error = "Wait for table-of-contents insertion to finish before saving";
    emit changed();
    emit saved(false);
    return;
  }
  if (tableCaptionPending() || imageCaptionPending()) {
    m_error = tr("Wait for caption insertion to finish before saving");
    if (tableCaptionPending())
      m_tableCaptionError = m_error;
    if (imageCaptionPending())
      m_imageCaptionError = m_error;
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsUpdatePending()) {
    m_error = tr("Wait for table-of-contents update to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (fieldsUpdatePending()) {
    m_error = tr("Wait for field update to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsRemovalPending()) {
    m_error = tr("Wait for table-of-contents removal to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (tableOfContentsEditPending()) {
    m_error = tr("Wait for table-of-contents edit to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (sectionRenamePending()) {
    m_error = tr("Wait for section rename to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (sectionRemovalPending()) {
    m_error = tr("Wait for section removal to finish before saving");
    emit changed();
    emit saved(false);
    return;
  }
  if (formulaObjectPending()) {
    m_error = "Wait for Formula Object insertion to finish before saving";
    emit changed();
    emit saved(false);
    return;
  }
  if (reviewOperationPending()) {
    m_error = "Wait for comment deletion to finish before saving";
    emit changed();
    emit saved(false);
    return;
  }
  if (url.isEmpty() && m_path.isEmpty()) {
    if (m_ready && !m_readOnly && !m_recoveryRequired)
      emit saveAsRequired(m_epoch);
    else
      emit saved(false);
    return;
  }
  const auto path = url.isEmpty() ? m_path : url.toLocalFile();
  bool sameFile = path == m_path;
  if (m_readOnly && !sameFile) {
    // Save As must not bypass read-only protection through a symlink, hard
    // link or alternate spelling of the current document's file.
    std::error_code error;
#ifdef Q_OS_WIN
    sameFile = std::filesystem::equivalent(path.toStdWString(),
                                          m_path.toStdWString(), error);
#else
    sameFile = std::filesystem::equivalent(QFile::encodeName(path).constData(),
                                          QFile::encodeName(m_path).constData(), error);
#endif
    if (error && error != std::errc::no_such_file_or_directory) {
      m_error = "Cannot verify read-only save destination; choose a new file";
      emit changed();
      emit saved(false);
      return;
    }
  }
  if (m_readOnly && sameFile) {
    m_error = "Document is read-only; choose Save As to a new file";
    emit changed();
    emit saved(false);
    return;
  }
  const auto suffix = QFileInfo(path).suffix().toLower();
  if (suffix != "odt" && suffix != "docx") {
    m_error = "Save format is not implemented; choose ODT or DOCX";
    emit changed();
    emit saved(false);
    return;
  }
  if (!m_ready || path.isEmpty() || (!url.isEmpty() && !url.isLocalFile())) {
    emit saved(false);
    return;
  }
  m_saveRequest = ++m_nextSaveRequest;
  m_error.clear();
  m_saveGeneration = m_editGeneration;
  m_savePath = path;
  m_lifecycle = Saving;
  emit changed();
  const auto request = m_saveRequest, epoch = m_epoch;
  QMetaObject::invokeMethod(
      m_engine, [this, path, request] { m_engine->save(path, request); });
  QTimer::singleShot(30000, this, [this, request, epoch] {
    if (epoch == m_epoch && m_saveRequest == request) {
      m_error = "Save confirmation timed out; disk state is unknown";
      m_saveRequest = 0;
      m_dirty = true;
      m_lifecycle = TimedOut;
      emit changed();
      emit saved(false);
    }
  });
}
void DocumentSession::requestSelection() {
  QMetaObject::invokeMethod(m_engine, &LibreOfficeEngine::selection);
}
void DocumentSession::handleCallback(int type, const QByteArray &payload) {
  if (type == LOK_CALLBACK_GRAPHIC_SELECTION) {
    const auto selection = writerGraphicSelection(payload);
    const bool active = selection.valid;
    const bool asChar = active && selection.asChar;
    const bool changedContext = !m_graphicSelectionKnown ||
        m_graphicSelectionActive != active || m_graphicAnchorAsChar != asChar;
    m_graphicSelectionKnown = true;
    m_graphicSelectionActive = active;
    m_graphicAnchorAsChar = asChar;
    if (changedContext) {
      emit changed();
      // Text and graphic-selection callbacks are independently ordered.  A
      // text-context callback that arrived first deliberately failed closed
      // while the graphic context was unknown; retry the same guarded typed
      // query now that this boundary is authoritative.  Active graphic
      // selection takes the normal clear/disable path in the request helper.
      requestCharacterSelectionState();
    }
  }
  switch (type) {
  case LOK_CALLBACK_HYPERLINK_CLICKED: {
    QString problem;
    const auto target = externalHyperlinkTarget(payload, &problem);
    if (target.isEmpty()) {
      m_hyperlinkState->openError =
          tr("LibreOffice returned an unavailable hyperlink target");
      emit changed();
      break;
    }
    if (m_hyperlinkState->openRequestId) {
      const auto previousRequest = m_hyperlinkState->openRequestId;
      const auto previousUrl = m_hyperlinkState->openUrl;
      emit hyperlinkOpenFinished(
          m_epoch, previousRequest, previousUrl, false,
          tr("A newer hyperlink request replaced this request"));
    }
    const auto request = m_hyperlinkState->beginOpen(target);
    emit changed();
    emit hyperlinkOpenRequested(m_epoch, request, target);
    break;
  }
  case LOK_CALLBACK_INVALIDATE_TILES:
    m_visualEditPending = false;
    invalidate(payload);
    break;
  case LOK_CALLBACK_DOCUMENT_SIZE_CHANGED: {
    const auto p = payload.split(',');
    if (p.size() >= 2) {
      m_size = QSize(p[0].trimmed().toInt(), p[1].trimmed().toInt());
      invalidate();
      emit changed();
    }
    break;
  }
  case LOK_CALLBACK_RULER_UPDATE:
  case LOK_CALLBACK_VERTICAL_RULER_UPDATE: {
    auto &ruler = type == LOK_CALLBACK_VERTICAL_RULER_UPDATE
                      ? m_verticalRuler : m_horizontalRuler;
    HorizontalRulerState next;
    if (HorizontalRulerState::parse(payload, &next))
      ruler = std::move(next);
    else
      ruler.reset();
    emit changed();
    break;
  }
  case LOK_CALLBACK_A11Y_FOCUS_CHANGED:
  case LOK_CALLBACK_A11Y_CARET_CHANGED:
  case LOK_CALLBACK_A11Y_TEXT_SELECTION_CHANGED:
    if (m_visualEditPending) {
      invalidate();
      m_visualEditPending = false;
    }
    break;
  case LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR: {
    if (m_visualEditPending) {
      invalidate();
      m_visualEditPending = false;
    }
    auto bytes = payload;
    if (payload.startsWith('{')) {
      const auto object = QJsonDocument::fromJson(payload).object();
      bytes = object.value("rectangle").toString().toUtf8();
      const auto misspelled = object.value("mispelledWord").toString();
      const bool nextMisspelled = misspelled == "1";
      if (m_currentWordMisspelled != nextMisspelled) {
        m_currentWordMisspelled = nextMisspelled;
        emit changed();
      }
    }
    const auto p = bytes.split(',');
    if (p.size() >= 4) {
      const bool wasPageAvailable = pageNavigationAvailable();
      const bool hadCaret = m_caret.height() > 0;
      m_caret = QRectF(p[0].toDouble(), p[1].toDouble(), p[2].toDouble(),
                       p[3].toDouble());
      emit caretChanged();
      if (wasPageAvailable != pageNavigationAvailable() ||
          (hadCaret != (m_caret.height() > 0) && m_nativeTextSelectionActive))
        emit changed();
    }
    break;
  }
  case LOK_CALLBACK_STATE_CHANGED: {
    QByteArray statePayload = payload;
    if (payload.startsWith('{')) {
      QJsonParseError parseError;
      const auto object = QJsonDocument::fromJson(payload, &parseError).object();
      const auto commandName = object.value("commandName");
      const auto disabled = object.value("disabled");
      const auto state = object.value("state");
      const bool paragraphDirection =
          commandName == QStringLiteral(".uno:ParaLeftToRight") ||
          commandName == QStringLiteral(".uno:ParaRightToLeft");
      const bool validState = state == QStringLiteral("true") ||
                              state == QStringLiteral("false");
      if (parseError.error == QJsonParseError::NoError &&
          paragraphDirection && disabled.isBool() && validState) {
        statePayload = commandName.toString().toUtf8() + '=' +
            (disabled.toBool() ? QByteArrayLiteral("disabled")
                               : state.toString().toUtf8());
      }
    }
    const auto i = statePayload.indexOf('=');
    const auto uno = QString::fromUtf8(statePayload.left(i));
    if (i > 0 && uno == ".uno:FontHeight") {
      const auto value = QString::fromUtf8(statePayload.mid(i + 1));
      bool ok = false;
      const double points = value.toDouble(&ok);
      m_fontHeightKnown = ok && std::isfinite(points) && points >= 0.0 &&
          points <= 10000.0;
      m_fontHeightPoints = m_fontHeightKnown ? points : 0.0;
      m_fontHeightContextGeneration =
          m_fontHeightKnown ? m_textContextGeneration : 0;
      if (m_pendingFontSizeStepIntent &&
          m_pendingFontSizeStepContextGeneration == m_textContextGeneration &&
          m_fontHeightKnown &&
          std::abs(points - m_pendingFontSizeStepTarget) <= 0.051) {
        m_fontSizeStepTargetObserved = true;
        if (m_fontSizeStepResultConfirmed)
          finishFontSizeStep(true, {});
      }
      emit changed();
    }
    if (i > 0 && (uno == ".uno:StatePageNumber" ||
                  uno == ".uno:StateWordCount")) {
      const auto value = QString::fromUtf8(statePayload.mid(i + 1));
      const bool valid = !value.isEmpty() && value.size() <= 512 &&
          std::none_of(value.cbegin(), value.cend(), [](QChar character) {
            const auto code = character.unicode();
            return code < 0x20 || (code >= 0x7f && code <= 0x9f);
          });
      const auto next = valid ? value : QString();
      auto &status = uno == ".uno:StatePageNumber" ? m_pageStatus
                                                   : m_wordCountStatus;
      if (next != status) {
        status = next;
        emit changed();
      }
    }
    if (i > 0 && uno == ".uno:PageStyleName") {
      const auto value = QString::fromUtf8(statePayload.mid(i + 1));
      const bool valid = validUserFacingSingleLineText(value);
      const auto next = valid ? value : QString();
      const bool observed = valid;
      if (next != m_pageStyleName ||
          observed != m_pageStyleNameObserved) {
        m_pageStyleName = next;
        m_pageStyleNameObserved = observed;
        emit changed();
      }
    }
    if (i > 0 && uno == ".uno:StateTableCell") {
      // Writer supplies the display text for the Size status control,
      // including table coordinates and section names.
      const auto value = QString::fromUtf8(statePayload.mid(i + 1));
      const auto next = validUserFacingSingleLineText(value) &&
          value != "disabled" && value != "enabled" ? value : QString();
      if (m_objectStatusText != next) {
        m_objectStatusText = next;
        emit changed();
      }
    }
    if (i > 0 && uno == ".uno:LanguageStatus") {
      const auto value = QString::fromUtf8(statePayload.mid(i + 1));
      const auto next = isBoundedLanguageStatus(value) ? value : QString();
      if (next != m_languageStatus) {
        m_languageStatus = next;
        emit changed();
      }
    }
    if (i > 0 && uno == ".uno:SelectionMode") {
      bool ok = false;
      const int mode = statePayload.mid(i + 1).toInt(&ok);
      m_selectionModeState->observe(ok ? mode : -1);
      emit changed();
    }
    if (i > 0 && uno == ".uno:InsertPagebreak") { m_pageBreakEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertColumnBreak") { m_columnBreakEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertPageNumberField") { m_pageNumberFieldEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertPageCountField") { m_pageCountFieldEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertDateField") { m_fixedDateFieldEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertTitleField") { m_titleFieldEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertFootnote") { m_footnoteEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertEndnote") { m_endnoteEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertPlainTextContentControl") {
      m_plainTextContentControlEnabled =
          statePayload.mid(i + 1) == "enabled";
      emit changed();
    }
    if (i > 0 && uno == ".uno:InsertBookmark") { m_bookmarkState->enabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertSection") { m_sectionState->enabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:EditRegion") { m_sectionState->renameEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:HyperlinkDialog") { m_hyperlinkState->enabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertReferenceField") { m_referenceState->enabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertMultiIndex") { m_tableOfContentsEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertIndexesEntry") { m_indexEntryState->enabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertCaptionDialog") { m_tableCaptionEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:UpdateCurIndex") { m_tableOfContentsUpdateEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:InsertAnnotation") { m_commentEnabled = statePayload.mid(i + 1) == "enabled"; emit changed(); }
    if (i > 0 && uno == ".uno:ShowTrackedChanges" &&
        (statePayload.mid(i + 1) == "true" ||
         statePayload.mid(i + 1) == "false")) {
      m_trackedChangesVisibilityKnown = true;
      m_trackedChangesVisible = statePayload.mid(i + 1) == "true";
      emit changed();
    }
    if (i > 0 && uno == ".uno:ControlCodes" &&
        (statePayload.mid(i + 1) == "true" ||
         statePayload.mid(i + 1) == "false")) {
      m_formattingMarksKnown = true;
      m_formattingMarksVisible = statePayload.mid(i + 1) == "true";
      emit changed();
    }
    if (i > 0 && uno == ".uno:SpellOnline" &&
        (statePayload.mid(i + 1) == "true" ||
         statePayload.mid(i + 1) == "false")) {
      m_spellcheckKnown = true;
      m_spellcheckEnabled = statePayload.mid(i + 1) == "true";
      emit changed();
    }
    if (i > 0 && uno == ".uno:OnlineAutoFormat") {
      const auto value = statePayload.mid(i + 1);
      if (value == "true" || value == "false") {
        m_onlineAutoFormatState->observe(value == "true");
      } else {
        m_onlineAutoFormatState->clearKnown();
      }
      emit changed();
    }
    if (i > 0 && isImageWrapCommand(uno)) {
      if (statePayload.mid(i + 1) == "enabled") m_imageWrapEnabled.insert(uno);
      else m_imageWrapEnabled.remove(uno);
      emit changed();
    }
    if (i > 0 && isImageArrangeCommand(uno)) {
      m_imageArrangeState->observeState(
          uno, QString::fromUtf8(statePayload.mid(i + 1)));
      emit changed();
    }
    if (i > 0 && isImageAlignCommand(uno)) {
      m_imageAlignState->observeState(
          uno, QString::fromUtf8(statePayload.mid(i + 1)));
      emit changed();
    }
    if (i > 0 &&
        m_listStructureState->observeState(
            uno, QString::fromUtf8(statePayload.mid(i + 1)))) {
      emit changed();
    }
    if (i > 0 && isTableMutationStateCommand(uno)) {
      if (statePayload.mid(i + 1) == "enabled") m_tableCommandsEnabled.insert(uno);
      else m_tableCommandsEnabled.remove(uno);
      emit changed();
    }
    if (i > 0 && uno == ".uno:FormatPaintbrush") {
      const auto value = statePayload.mid(i + 1);
      const bool known = value == "true" || value == "false";
      const bool active = value == "true";
      if (m_formatPaintbrushKnown != known ||
          m_formatPaintbrushActive != active) {
        m_formatPaintbrushKnown = known;
        m_formatPaintbrushActive = known && active;
        emit changed();
      }
    }
    if (i > 0)
      emit commandState(QString::fromUtf8(statePayload.left(i)),
                        QString::fromUtf8(statePayload.mid(i + 1)));
    // .uno:ReadOnly reports IsLoadReadonly only. EditDoc's native bool also
    // covers a medium opened read-only after a stale lock / permission issue.
    // Its false/disabled serialization is conservatively non-editable.
    if (payload == ".uno:EditDoc=false" || payload == ".uno:EditDoc=true") {
      const bool wasKnown = m_nativeEditStateKnown;
      m_nativeEditStateKnown = true;
      m_viewReadOnly = payload.endsWith("false");
      const bool readOnly = m_loadReadOnly || m_viewReadOnly;
      if (readOnly != m_readOnly) {
        m_readOnly = readOnly;
        emit changed();
      } else if (!wasKnown) emit changed();
    }
    if (payload == ".uno:ModifiedStatus=true") {
      if (!m_dirty)
        ++m_editGeneration;
      m_dirty = m_confirmedDirty = true;
      invalidate();
      m_dirtyReason = "LibreOffice reports the document modified";
      if (!savePending())
        m_lifecycle = Editing;
      emit changed();
    }
    if (payload == ".uno:ModifiedStatus=false") {
      m_confirmedDirty = false;
      if (m_dirty && m_unconfirmedEdits.isEmpty() &&
          m_validatedHistoryBoundary) {
        m_dirty = false;
        m_dirtyReason.clear();
        if (!savePending())
          m_lifecycle = DocumentOpen;
      } else if (m_dirty && m_unconfirmedEdits.isEmpty()) {
        m_unconfirmedEdits.insert(0);
      }
      if (m_dirty)
        m_dirtyReason = "Core reports clean; unresolved intents still protect "
                        "unsaved state";
      emit changed();
    }
    break;
  }
  case LOK_CALLBACK_UNO_COMMAND_RESULT: {
    const auto result = QJsonDocument::fromJson(payload).object();
    if (m_pendingFontSizeStepIntent &&
        result.value("commandName").toString() ==
            m_pendingFontSizeStepCommand) {
      if (result.value("success") == QJsonValue(true)) {
        m_fontSizeStepResultConfirmed = true;
        if (m_fontSizeStepTargetObserved)
          finishFontSizeStep(true, {});
      } else {
        finishFontSizeStep(
            false,
            tr("LibreOffice did not confirm the font-size adjustment; unsaved state remains protected. Reopen before retrying"),
            true);
      }
    }
    if (m_pageBreakPending && result.value("commandName").toString() == ".uno:InsertPagebreak") {
      m_pageBreakPending = false; m_pendingPageBreakIntent = 0;
      m_error = result.value("success") == QJsonValue(true) ? QString()
          : "Page break completion was not confirmed; unsaved state remains protected";
      emit changed();
    }
    if (m_notePending && result.value("commandName").toString() == m_pendingNoteCommand) {
      const auto intent = m_pendingNoteIntent;
      const bool confirmed = result.value("success") == QJsonValue(true);
      const bool unchanged = result.value("unchanged") == QJsonValue(true);
      const bool plainTextContentControl =
          m_pendingNoteCommand == ".uno:InsertPlainTextContentControl";
      const auto generation = m_pendingNoteContextGeneration;
      const QString resultError = result.value("error").toString();
      m_notePending = false;
      m_pendingNoteIntent = m_pendingNoteContextGeneration = 0;
      m_pendingNoteCommand.clear();
      if (confirmed || unchanged) {
        // This typed path accepts only commands whose native contract proves a
        // single history mutation. A following Undo may therefore trust Core's
        // clean state instead of retaining an unresolved-intent sentinel.
        m_unconfirmedEdits.remove(intent);
        if (confirmed)
          m_validatedHistoryBoundary = true;
        m_dirty = m_confirmedDirty || !m_unconfirmedEdits.isEmpty();
      }
      m_error = confirmed ? QString()
          : resultError.isEmpty()
          ? QStringLiteral("Automatic content insertion completion was not confirmed; unsaved state remains protected")
          : resultError;
      emit changed();
      if (plainTextContentControl)
        emit plainTextContentControlFinished(
            m_epoch, generation, confirmed, m_error);
    }
    if (!m_pendingTableCommand.isEmpty() &&
        result.value("commandName").toString() == m_pendingTableCommand) {
      m_pendingTableCommand.clear(); m_pendingTableIntent = 0;
      // DeleteTable returns after destroying its shell, without completing
      // the SfxRequest. Neither success=false nor wasModified (the pre-dispatch
      // snapshot) proves unchanged. Keep dirty/save protection and ask for review.
      m_error = result.value("success") == QJsonValue(true) ? QString()
          : "Table action completion was not confirmed. Check the result before saving; unsaved changes remain protected.";
      emit changed();
    }
    const auto semantics =
        commandSemantics(result.value("commandName").toString());
    if (semantics == Mutating || semantics == Conditional) {
      invalidate();
      m_visualEditPending = false;
    }
    if (result.value("commandName").toString() == ".uno:InsertGraphic") {
      m_error = result.value("success") == QJsonValue(true) ? QString()
          : "Image insertion was not confirmed; unsaved state remains protected";
      emit changed();
    }
    emit commandResult(payload);
    break;
  }
  case LOK_CALLBACK_CONTEXT_MENU:
    emit contextMenuRequested();
    break;
  case LOK_CALLBACK_TEXT_SELECTION:
    emit selectionGeometry(payload);
    break;
  case LOK_CALLBACK_TEXT_SELECTION_START:
  case LOK_CALLBACK_TEXT_SELECTION_END:
    emit selectionHandleGeometry(type == LOK_CALLBACK_TEXT_SELECTION_START,
                                 payload);
    break;
  default:
    break;
  }
}
} // namespace lm
