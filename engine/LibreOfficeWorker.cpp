#include "LibreOfficeWorker.h"
#include "KitWordCount.h"
#include "KitDocumentProperties.h"
#include "KitCharacterState.h"
#include "KitCharacterTransaction.h"
#include "KitCurrentFieldUpdate.h"
#include "KitVisiblePageGeometry.h"
#include "writer/SaveCopyFormat.h"

#include "engine/writer/DocumentProperties.h"
#include "DocumentImportSafety.h"
#include "EngineProtocol.h"
#include "engine/writer/spelling/DictionaryProfileProvisioner.h"
#include "BookmarkActions.h"
#include "SectionActions.h"
#include "writer/bookmarks/BookmarkWorkerState.h"
#include "writer/view/ViewLayoutState.h"
#include "writer/view/SelectionModeState.h"
#include "writer/view/OnlineAutoFormatState.h"
#include "writer/sections/SectionWorkerState.h"
#include "writer/links/HyperlinkWorkerState.h"
#include "writer/references/ReferenceWorkerState.h"
#include "writer/formatting/ParagraphIndentState.h"
#include "writer/formatting/TableLayoutWorkerState.h"
#include "writer/formatting/TableSplitWorkerState.h"
#include "writer/formatting/TableDistributeRowsActions.h"
#include "writer/formatting/TableDistributeRowsWorkerState.h"
#include "writer/formatting/PageColumnsState.h"
#include "writer/formatting/CharacterFormatState.h"
#include "writer/history/UndoRedoHistory.h"
#include "writer/indexes/IndexEntryWorkerState.h"
#include "writer/proofreading/SpellingWorkerState.h"
#include "writer/proofreading/ThesaurusWorkerState.h"
#include "writer/statistics/WordCountState.h"
#include "HyperlinkActions.h"
#include "ReferenceActions.h"
#include "CommentActions.h"
#include "CommentCatalogue.h"
#include "RedlineActions.h"
#include "RedlineCatalogue.h"
#include "writer/review/RedlineDecisionWorkerState.h"
#include "PageNavigation.h"
#include "RuntimeManifest.h"
#include "KitModelAccess.h"
#include "FormattingCatalogue.h"
#include "TableActions.h"
#include "ImageActions.h"
#include "writer/images/ImageAlignState.h"
#include "writer/images/ImageArrangeState.h"
#include "LiteralSearch.h"
#include "ListActions.h"
#include "writer/formatting/ListStructureActions.h"
#include "writer/formatting/ListStructureWorkerState.h"
#include "LanguageSelection.h"
#include "LokAdapter.h"
#include <QThread>
#include <LibreOfficeKit/LibreOfficeKitInit.h>
#include <QAbstractEventDispatcher>
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QImageReader>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopedValueRollback>
#include <QScopeGuard>
#include <QTimer>
#include <QTemporaryFile>
#include <QUrl>
#include <QUuid>
#include <cstdlib>
#include <filesystem>
namespace lm {
namespace {
bool embeddedImageBytesValid(const QByteArray &bytes, const QByteArray &format) {
  if (format.isEmpty() || bytes.isEmpty() || bytes.size() > embeddedImageFileLimit)
    return false;
  QBuffer buffer;
  buffer.setData(bytes);
  buffer.open(QIODevice::ReadOnly);
  QImageReader reader(&buffer, format);
  reader.setAutoDetectImageFormat(false);
  if (!reader.canRead())
    return false;
  const auto size = reader.size();
  constexpr qint64 maximumPixels = (64 * 1024 * 1024) / 8;
  return !size.isEmpty() && qint64(size.width()) * size.height() <= maximumPixels &&
         !reader.read().isNull();
}

QByteArray readEmbeddedImage(const QString &path, const QByteArray &format) {
  QFile source(path);
  const QFileInfo file(source);
  if (format.isEmpty() || !file.isAbsolute() || !file.isFile() ||
      !file.isReadable() || file.size() < 1 ||
      file.size() > embeddedImageFileLimit || !source.open(QIODevice::ReadOnly)) {
    return {};
  }
  const auto bytes = source.read(embeddedImageFileLimit + 1);
  source.close();
  return bytes.size() == file.size() && embeddedImageBytesValid(bytes, format)
             ? bytes : QByteArray();
}

QByteArray nativeClipboardBytes(LibreOfficeKitDocument *document, const char *mime,
                                qsizetype maximumBytes) {
  const char *mimes[] = {mime, nullptr};
  size_t count = 0;
  size_t *sizes = nullptr;
  char **types = nullptr;
  char **streams = nullptr;
  const auto release = qScopeGuard([&] {
    for (size_t i = 0; i < count; ++i) {
      if (types)
        std::free(types[i]);
      if (streams)
        std::free(streams[i]);
    }
    std::free(types);
    std::free(sizes);
    std::free(streams);
  });
  if (!document->pClass->getClipboard(document, mimes, &count, &types, &sizes, &streams) ||
      count != 1 || !types || !sizes || !streams || !types[0] ||
      QByteArrayView(types[0]) != mime || !streams[0] || !sizes[0] ||
      sizes[0] > size_t(maximumBytes))
    return {};
  return QByteArray(streams[0], qsizetype(sizes[0]));
}

QByteArray copyNativeImagePng(LibreOfficeKitDocument *document) {
  // Leave room for a tile batch and control traffic on the same IPC channel.
  static_assert(imageClipboardPngLimit + TileBatchBytes <
                EngineChannel::MaximumQueuedBytes);
  const char *textMime = "text/plain;charset=utf-8";
  const auto marker = QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
  const char *markerBytes = marker.constData();
  const size_t markerSize = size_t(marker.size());
  // 25.8 installs the view clipboard contents before checking whether Paste
  // accepts the MIME at the selection. Text Paste rejects a selected picture.
  // Read back a fresh token to establish that no previous image can escape.
  document->pClass->setClipboard(document, 1, &textMime, &markerSize, &markerBytes);
  if (nativeClipboardBytes(document, textMime, marker.size()) != marker)
    return {};

  document->pClass->postUnoCommand(document, ".uno:Copy", nullptr, true);
  const auto png = nativeClipboardBytes(document, "image/png", imageClipboardPngLimit);
  return embeddedImageBytesValid(png, "png") ? png : QByteArray();
}

constexpr int MaximumTextToTableSelectionBytes = 64 * 1024;
constexpr qsizetype MaximumRulerStateBytes = 64 * 1024;

bool validCaption(const QString &caption) {
  if (caption.isEmpty() || caption.size() > 256)
    return false;
  for (qsizetype i = 0; i < caption.size(); ++i) {
    const auto character = caption.at(i);
    if (character.category() == QChar::Other_Control ||
        character == QChar::LineSeparator ||
        character == QChar::ParagraphSeparator ||
        (character.isHighSurrogate() &&
         (i + 1 >= caption.size() ||
          !caption.at(++i).isLowSurrogate())) ||
        character.isLowSurrogate())
      return false;
  }
  return true;
}

QString boundedTextSelectionIdentity(LibreOfficeKitDocument *document,
                                     QByteArray *sha256, int *utf8Bytes) {
  if (!document ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getTextSelection))
    return "Native text-selection content is unavailable";
  char *mime = nullptr;
  char *raw = document->pClass->getTextSelection(
      document, "text/plain;charset=utf-8", &mime);
  int length = 0;
  if (raw)
    while (length <= MaximumTextToTableSelectionBytes && raw[length])
      ++length;
  const bool valid = raw && length > 0 &&
      length <= MaximumTextToTableSelectionBytes;
  const QByteArray selected = valid ? QByteArray(raw, length) : QByteArray();
  free(raw);
  free(mime);
  if (!valid)
    return "Text to Table requires a nonempty native selection no larger than 64 KiB";
  if (sha256)
    *sha256 = QCryptographicHash::hash(selected, QCryptographicHash::Sha256);
  if (utf8Bytes)
    *utf8Bytes = selected.size();
  return {};
}

bool safePortableExportTarget(const QString &path,
                              const QString &documentPath,
                              const QString &suffix) {
  const QFileInfo target(path);
  const QFileInfo parent(target.absolutePath());
  const QFileInfo source(documentPath);
  const bool sourceIdentityAvailable =
      documentPath.isEmpty() || (source.exists() && source.isFile());
  const bool targetExists = target.exists() || target.isSymLink();
  const bool targetKindSafe =
      !targetExists || (target.isFile() && !target.isSymLink());
  std::error_code identityError;
  bool aliasesEditableDocument = false;
  if (!documentPath.isEmpty() && target.isAbsolute()) {
#ifdef Q_OS_WIN
    aliasesEditableDocument = std::filesystem::equivalent(
        target.absoluteFilePath().toStdWString(),
        source.absoluteFilePath().toStdWString(), identityError);
#else
    aliasesEditableDocument = std::filesystem::equivalent(
        QFile::encodeName(target.absoluteFilePath()).constData(),
        QFile::encodeName(source.absoluteFilePath()).constData(),
        identityError);
#endif
  }
  const bool identityVerified =
      !identityError ||
      (sourceIdentityAvailable && !targetExists &&
       identityError == std::errc::no_such_file_or_directory);
  const bool sameLexicalPath =
      !documentPath.isEmpty() &&
      target.absoluteFilePath() == source.absoluteFilePath();
  return target.isAbsolute() && parent.exists() && parent.isDir() &&
      targetKindSafe && sourceIdentityAvailable && identityVerified &&
      !sameLexicalPath && !aliasesEditableDocument &&
      target.suffix().compare(suffix, Qt::CaseInsensitive) == 0;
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

static bool findEnabledDialogControl(const QJsonValue &value,
                                     const QString &id,
                                     const QString &type) {
  if (value.isObject()) {
    const auto object = value.toObject();
    if (object.value("id").toString() == id &&
        object.value("type").toString() == type &&
        object.value("enabled").toBool())
      return true;
    for (auto it = object.begin(); it != object.end(); ++it)
      if (findEnabledDialogControl(it.value(), id, type))
        return true;
  } else if (value.isArray()) {
    for (const auto &child : value.toArray())
      if (findEnabledDialogControl(child, id, type))
        return true;
  }
  return false;
}
static QJsonObject findDialogControl(const QJsonValue &value,
                                     const QString &id,
                                     const QString &type) {
  if (value.isObject()) {
    const auto object = value.toObject();
    if (object.value("id").toString() == id &&
        object.value("type").toString() == type)
      return object;
    for (auto it = object.begin(); it != object.end(); ++it) {
      const auto control = findDialogControl(it.value(), id, type);
      if (!control.isEmpty())
        return control;
    }
  } else if (value.isArray()) {
    for (const auto &child : value.toArray()) {
      const auto control = findDialogControl(child, id, type);
      if (!control.isEmpty())
        return control;
    }
  }
  return {};
}
static QString nativeDialogLabel(const QJsonObject &control) {
  auto label = control.value("text").toString().trimmed();
  label.remove(QLatin1Char('~'));
  return label;
}
static QByteArray spellingIdentity(const QString &language,
                                   const QVariantList &suggestions,
                                   const QString &errorImage) {
  QByteArray identity;
  identity.append(language.toUtf8());
  identity.append('\0');
  for (const auto &suggestion : suggestions) {
    identity.append(suggestion.toString().toUtf8());
    identity.append('\0');
  }
  identity.append(errorImage.toUtf8());
  return QCryptographicHash::hash(identity, QCryptographicHash::Sha256);
}
static QVariantMap wordCountDialogData(const QJsonObject &dialog,
                                       QString *error) {
  const auto fail = [&](const QString &reason) {
    if (error)
      *error = reason;
    return QVariantMap();
  };
  if (dialog.value("dialogid") != QJsonValue("WordCountDialog") ||
      dialog.value("jsontype") != QJsonValue("dialog") ||
      dialog.value("type") != QJsonValue("modelessdialog") ||
      !dialog.value("id").isDouble() ||
      dialog.value("id").toVariant().toULongLong() == 0)
    return fail("LibreOffice returned an unsupported Word Count dialog identity");
  bool closeResponse = false;
  for (const auto &value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    closeResponse |= response.value("id") == QJsonValue("close") &&
        response.value("response").isDouble() &&
        response.value("response").toInt() == 7;
  }
  if (!closeResponse)
    return fail("LibreOffice returned an unsupported Word Count close contract");
  const QHash<QString, QString> labels = {
      {"selectionLabel", "label9"}, {"documentLabel", "label10"},
      {"wordsLabel", "label1"},
      {"charactersIncludingSpacesLabel", "label2"},
      {"charactersExcludingSpacesLabel", "label3"},
      {"cjkLabel", "cjkcharsft"},
      {"standardizedPagesLabel", "standardizedpages"},
      {"commentsLabel", "lbComments"}, {"closeLabel", "close"}};
  QVariantMap result{{"title", dialog.value("title").toString().trimmed()}};
  for (auto it = labels.cbegin(); it != labels.cend(); ++it) {
    const auto type = it.key() == QStringLiteral("closeLabel")
        ? QStringLiteral("pushbutton") : QStringLiteral("fixedtext");
    const auto control = findDialogControl(dialog, it.value(), type);
    const auto value = nativeDialogLabel(control);
    if (control.isEmpty() || value.isEmpty() || value.size() > 512)
      return fail(QStringLiteral("LibreOffice omitted Word Count control %1")
                      .arg(it.value()));
    result.insert(it.key(), value);
  }
  const QHash<QString, QString> counts = {
      {"selectionWords", "selectwords"}, {"documentWords", "docwords"},
      {"selectionCharacters", "selectchars"},
      {"documentCharacters", "docchars"},
      {"selectionCharactersNoSpaces", "selectcharsnospaces"},
      {"documentCharactersNoSpaces", "doccharsnospaces"},
      {"selectionCjk", "selectcjkchars"}, {"documentCjk", "doccjkchars"},
      {"comments", "docComments"},
      {"selectionStandardizedPages", "selectstandardizedpages"},
      {"documentStandardizedPages", "docstandardizedpages"}};
  for (auto it = counts.cbegin(); it != counts.cend(); ++it) {
    const auto control = findDialogControl(dialog, it.value(), "fixedtext");
    const auto value = control.value("text").toString().trimmed();
    if (control.isEmpty() || value.isEmpty() || value.size() > 128)
      return fail(QStringLiteral("LibreOffice omitted Word Count value %1")
                      .arg(it.value()));
    result.insert(it.key(), value);
  }
  const auto cjk = findDialogControl(dialog, "cjkcharsft", "fixedtext");
  const auto pages =
      findDialogControl(dialog, "standardizedpages", "fixedtext");
  result.insert("cjkVisible", !cjk.contains("visible") ||
                                    cjk.value("visible").toBool());
  result.insert("standardizedPagesVisible",
                !pages.contains("visible") || pages.value("visible").toBool());
  if (result.value("title").toString().isEmpty())
    return fail("LibreOffice returned an empty Word Count title");
  return result;
}
static QVariantMap documentPropertiesDialogData(const QJsonObject &dialog,
                                                QString *error) {
  const auto fail = [&](const QString &reason) {
    if (error)
      *error = reason;
    return QVariantMap();
  };
  if (dialog.value("dialogid") !=
          QJsonValue(QStringLiteral("DocumentPropertiesDialog")) ||
      dialog.value("jsontype") != QJsonValue(QStringLiteral("dialog")) ||
      dialog.value("type") != QJsonValue(QStringLiteral("dialog")) ||
      !dialog.value("id").isDouble() ||
      dialog.value("id").toVariant().toULongLong() == 0)
    return fail(
        "LibreOffice returned an unsupported Document Properties dialog identity");
  bool cancelResponse = false;
  for (const auto &value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    cancelResponse |=
        response.value("id") == QJsonValue(QStringLiteral("cancel")) &&
        response.value("response").isDouble() &&
        response.value("response").toInt() == 0;
  }
  if (!cancelResponse)
    return fail(
        "LibreOffice returned an unsupported Document Properties close contract");

  QVariantMap values;
  for (const auto *name : documentPropertyFields) {
    const auto key = QString::fromLatin1(name);
    const auto type = key == QStringLiteral("comments") ? "multilineedit" : "edit";
    const auto value = findDialogControl(dialog, key, type).value("text");
    if (!value.isString())
      return fail(QStringLiteral("LibreOffice omitted Document Properties control %1").arg(key));
    values.insert(key, value.toString());
  }
  if (!validDocumentProperties(values))
    return fail("LibreOffice returned unsupported Document Properties values");
  return values;
}

static QList<QByteArray> documentPropertiesEdits(const QJsonObject &dialog,
                                                 const QVariantMap &before,
                                                 const QVariantMap &after) {
  bool okResponse = false;
  for (const auto &value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    okResponse |= response.value("id") == "ok" && response.value("response") == 1;
  }
  const auto tabs = findDialogControl(dialog, "tabcontrol", "tabcontrol")
                        .value("tabs").toArray();
  if (!okResponse || tabs.size() <= 1)
    return {};
  const auto description = tabs.at(1).toObject();
  if (description.value("name") != "description" ||
      description.value("id") != 2)
    return {};
  QList<QByteArray> edits{
      R"({"id":"tabcontrol","type":"tabcontrol","cmd":"selecttab","data":"1"})"};
  for (const auto *name : documentPropertyFields) {
    const auto key = QString::fromLatin1(name);
    if (before.value(key) == after.value(key))
      continue;
    const auto type = key == QStringLiteral("comments") ? "multilineedit" : "edit";
    if (findDialogControl(dialog, key, type).value("enabled") != true)
      return {};
    // The JSDialog edit executor supports both entries and text views.
    edits.append(QJsonDocument(QJsonObject{
        {"id", key}, {"type", "edit"}, {"cmd", "change"},
        {"data", after.value(key).toString()}}).toJson(QJsonDocument::Compact));
  }
  return edits;
}
static bool sortDialogContractValid(const QJsonObject &dialog,
                                    const QString &mode) {
  if (dialog.value("dialogid") != QJsonValue(QStringLiteral("SortDialog")) ||
      dialog.value("jsontype") != QJsonValue(QStringLiteral("dialog")) ||
      !dialog.value("id").isDouble())
    return false;
  bool okResponse = false, cancelResponse = false;
  for (const auto value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    okResponse |= response.value("id") == QJsonValue(QStringLiteral("ok")) &&
        response.value("response").isDouble() &&
        response.value("response").toInt() == 1;
    cancelResponse |=
        response.value("id") == QJsonValue(QStringLiteral("cancel")) &&
        response.value("response").isDouble() &&
        response.value("response").toInt() == 0;
  }
  const auto key1 = findDialogControl(dialog, "key1", "checkbox");
  const auto key2 = findDialogControl(dialog, "key2", "checkbox");
  const auto key3 = findDialogControl(dialog, "key3", "checkbox");
  const auto field = findDialogControl(dialog, "colsb1", "formattedfield");
  const auto type = findDialogControl(dialog, "typelb1", "listbox");
  const auto ascending = findDialogControl(dialog, "up1", "radiobutton");
  const auto descending = findDialogControl(dialog, "down1", "radiobutton");
  const auto columns = findDialogControl(dialog, "columns", "radiobutton");
  const auto rows = findDialogControl(dialog, "rows", "radiobutton");
  const auto tabs = findDialogControl(dialog, "tabs", "radiobutton");
  const auto character =
      findDialogControl(dialog, "character", "radiobutton");
  const auto language = findDialogControl(dialog, "langlb", "combobox");
  const auto matchCase = findDialogControl(dialog, "matchcase", "checkbox");
  const bool table = mode == QStringLiteral("table");
  const auto languageEntries = language.value("entries").toArray();
  const auto languageSelected =
      language.value("selectedEntries").toArray();
  bool languageIndexOk = false;
  const int languageIndex = languageSelected.size() == 1 &&
          languageSelected.at(0).isString()
      ? languageSelected.at(0).toString().toInt(&languageIndexOk)
      : -1;
  const bool languageSelectionValid = languageIndexOk && languageIndex >= 0 &&
      languageIndex < languageEntries.size() &&
      languageEntries[languageIndex].isString() &&
      !languageEntries[languageIndex].toString().isEmpty();
  return okResponse && cancelResponse &&
      key1.value("enabled") == true && key1.value("checked") == true &&
      key2.value("enabled") == true && key2.value("checked") == false &&
      key3.value("enabled") == true && key3.value("checked") == false &&
      field.value("enabled") == true && field.value("value").toInt() == 1 &&
      type.value("enabled") == true &&
      type.value("selectedEntries").toArray() == QJsonArray{"0"} &&
      ascending.value("enabled") == true &&
      ascending.value("checked") == true &&
      descending.value("enabled") == true &&
      descending.value("checked") == false &&
      columns.value("enabled").toBool() == table &&
      columns.value("checked") == false &&
      rows.value("enabled") == true && rows.value("checked") == true &&
      tabs.value("enabled").toBool() == !table &&
      tabs.value("checked") == true &&
      character.value("enabled").toBool() == !table &&
      character.value("checked") == false &&
      language.value("enabled") == true &&
      language.value("selectedCount").toInt() == 1 &&
      languageSelectionValid &&
      matchCase.value("enabled") == true &&
      matchCase.value("checked") == false;
}
static int sectionTreeEntryCount(const QJsonArray &entries) {
  int count = 0;
  for (const auto &value : entries) {
    if (!value.isObject())
      return -1;
    ++count;
    const auto entry = value.toObject();
    for (const auto *key : {"children", "entries"}) {
      if (!entry.contains(QLatin1StringView(key)))
        continue;
      if (!entry.value(QLatin1StringView(key)).isArray())
        return -1;
      const int nested = sectionTreeEntryCount(
          entry.value(QLatin1StringView(key)).toArray());
      if (nested < 0)
        return -1;
      count += nested;
    }
  }
  return count;
}
static bool uncheckedDialogCheckbox(const QJsonObject &control) {
  return !control.isEmpty() && control.value("checked").isBool() &&
      !control.value("checked").toBool();
}
static QByteArray commandCatalogue(LibreOfficeKitDocument *document, const char *uno) {
  char *raw = document->pClass->getCommandValues(document, uno);
  int size = 0;
  if (raw)
    while (size <= MaximumFormattingCatalogueBytes && raw[size]) ++size;
  const auto result = raw && size <= MaximumFormattingCatalogueBytes
      ? QByteArray(raw, size) : QByteArray();
  free(raw);
  return result;
}

#ifdef LM_STOCK_LOK26
static std::optional<QVariantMap>
writerCharacterBasicData(LibreOfficeKitDocument *document, QString *error) {
  if (!document ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, applyWriterCharacterFormat) ||
      !document->pClass->applyWriterCharacterFormat ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getWriterCharacterState) ||
      !document->pClass->getWriterCharacterState ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getView)) {
    *error = QStringLiteral(
        "This Engine does not expose the Writer character state/transaction");
    return std::nullopt;
  }
  const int view = document->pClass->getView(document);
  if (view < 0) {
    *error = QStringLiteral("Writer character transaction has no active view");
    return std::nullopt;
  }
  char *raw = document->pClass->getWriterCharacterState(document);
  const QByteArray stateBytes(raw ? raw : "");
  free(raw);
  const auto snapshot = KitCharacterState::fromJson(stateBytes, view, error);
  if (!snapshot)
    return std::nullopt;
  QString catalogueError;
  auto fontNames = parseFontFamilies(
      commandCatalogue(document, ".uno:CharFontName"), &catalogueError);
  if (fontNames.isEmpty()) {
    *error = catalogueError;
    return std::nullopt;
  }
  const auto data = kitCharacterBasicData(*snapshot, std::move(fontNames), error);
  if (!characterFormatBasicDataValid(data)) {
    if (error->isEmpty())
      *error = QStringLiteral("Writer returned invalid character transaction data");
    return std::nullopt;
  }
  return data;
}

static std::optional<KitCurrentFieldState>
writerCurrentFieldState(LibreOfficeKitDocument *document, QString *error) {
  if (!document ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getWriterCurrentFieldState) ||
      !document->pClass->getWriterCurrentFieldState ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getView)) {
    *error = QStringLiteral(
        "This Engine does not expose Writer current-field state");
    return std::nullopt;
  }
  const int view = document->pClass->getView(document);
  if (view < 0) {
    *error = QStringLiteral("Writer current-field state has no active view");
    return std::nullopt;
  }
  char *raw = document->pClass->getWriterCurrentFieldState(document);
  const QByteArray bytes(raw ? raw : "");
  free(raw);
  return parseKitCurrentFieldState(bytes, view, error);
}

static std::optional<KitVisiblePageGeometry>
writerVisiblePageGeometry(LibreOfficeKitDocument *document,
                          const QRect &expectedVisible, QString *error) {
  if (!document ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getWriterVisiblePageGeometry) ||
      !document->pClass->getWriterVisiblePageGeometry ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getView)) {
    *error = QStringLiteral(
        "This Engine does not expose Writer visible-page geometry");
    return std::nullopt;
  }
  const int view = document->pClass->getView(document);
  long width = 0;
  long height = 0;
  document->pClass->getDocumentSize(document, &width, &height);
  if (view < 0 || width <= 0 || height <= 0 || width > 1000000000 ||
      height > 1000000000) {
    *error = QStringLiteral(
        "Writer visible-page geometry has no bounded active document view");
    return std::nullopt;
  }
  char *raw = document->pClass->getWriterVisiblePageGeometry(document);
  const QByteArray bytes(raw ? raw : "");
  free(raw);
  return parseKitVisiblePageGeometry(bytes, view, expectedVisible,
                                     QSize(width, height), error);
}
#endif
static QByteArray initialRulerStateJson(LibreOfficeKitDocument *document) {
  char *raw = document->pClass->getCommandValues(document, ".uno:RulerState");
  qsizetype size = 0;
  if (raw)
    while (size <= MaximumRulerStateBytes && raw[size])
      ++size;
  const auto payload = raw && size <= MaximumRulerStateBytes
      ? QByteArray(raw, size) : QByteArray();
  free(raw);

  QJsonParseError error;
  const auto json = QJsonDocument::fromJson(payload, &error);
  return error.error == QJsonParseError::NoError && json.isObject()
      ? payload : QByteArray();
}
static bool usableInitialRulerState(const QByteArray &payload) {
  const auto object = QJsonDocument::fromJson(payload).object();
  bool widthValid = false;
  const auto width = object.value("pageWidth").toVariant().toLongLong(
      &widthValid);
  const auto tabs = object.value("tabs");
  const bool supportedTabs = tabs.isArray() || tabs.isObject();
  return widthValid && width > 0 && supportedTabs;
}
static QByteArray commentCatalogueJson(LibreOfficeKitDocument *document) {
  char *raw = document->pClass->getCommandValues(document, ".uno:ViewAnnotations");
  qsizetype size = 0;
  if (raw)
    while (size <= MaximumCommentCatalogueBytes && raw[size]) ++size;
  const auto result = raw && size <= MaximumCommentCatalogueBytes
      ? QByteArray(raw, size) : QByteArray();
  free(raw);
  return result;
}
static QSize reportedDocumentSize(LibreOfficeKitDocument *document) {
  long width = 0, height = 0;
  document->pClass->getDocumentSize(document, &width, &height);
  return QSize(int(width), int(height));
}
static QByteArray redlineCatalogueJson(LibreOfficeKitDocument *document) {
  char *raw = document->pClass->getCommandValues(
      document, ".uno:AcceptTrackedChanges");
  qsizetype size = 0;
  if (raw)
    while (size <= MaximumRedlineCatalogueBytes && raw[size]) ++size;
  const auto result = raw && size <= MaximumRedlineCatalogueBytes
      ? QByteArray(raw, size) : QByteArray();
  free(raw);
  return result;
}
void LibreOfficeWorker::OfficeDelete::operator()(LibreOfficeKit *p) const {
  if (p)
    p->pClass->destroy(p);
}
void LibreOfficeWorker::DocumentDelete::operator()(
    LibreOfficeKitDocument *p) const {
  if (p) {
    p->pClass->registerCallback(p, nullptr, nullptr);
    p->pClass->destroy(p);
  }
}
LibreOfficeWorker::LibreOfficeWorker(
    RuntimeConfig c, std::shared_ptr<std::atomic<quint64>> latest)
    : m_config(std::move(c)), m_latest(std::move(latest)) {
  m_bookmarkState = new BookmarkWorkerState(this);
  m_viewLayoutState = new ViewLayoutWorkerState(this);
  m_selectionModeState = new SelectionModeWorkerState(this);
  m_onlineAutoFormatState = new OnlineAutoFormatWorkerState(this);
  m_imageArrangeState = new ImageArrangeWorkerState(this);
  m_imageAlignState = new ImageAlignWorkerState(this);
  m_sectionState = new SectionWorkerState(this);
  m_hyperlinkState = std::make_unique<HyperlinkWorkerState>();
  m_referenceState = std::make_unique<ReferenceWorkerState>();
  m_indexEntryState = std::make_unique<IndexEntryWorkerState>();
  m_indexEntryState->deadline = new QTimer(this);
  m_indexEntryState->deadline->setSingleShot(true);
  connect(m_indexEntryState->deadline, &QTimer::timeout, this, [this] {
    finishIndexEntry(
        "Index entry insertion timed out; unsaved state remains protected");
  });
  m_paragraphIndentState = new ParagraphIndentWorkerState(this);
  m_tableLayoutState = new TableLayoutWorkerState(this);
  connect(m_tableLayoutState->deadline, &QTimer::timeout, this, [this] {
    scheduleTableLayoutStep(true, tr("Table Properties timed out"));
  });
  m_pageColumnsState = new PageColumnsWorkerState(this);
  m_characterFormatState = new CharacterFormatWorkerState(this);
  m_spellingState = new SpellingWorkerState(this);
  m_thesaurusState = new ThesaurusWorkerState(this);
  connect(m_paragraphIndentState->deadline, &QTimer::timeout, this, [this] {
    cancelParagraphIndentDialog();
    finishParagraphIndents(
        "Paragraph indents timed out; reopen before retrying. Unsaved state remains protected");
  });
  connect(m_pageColumnsState->deadline, &QTimer::timeout, this, [this] {
    cancelPageColumnsDialog();
    finishPageColumns(
        "Page columns timed out; reopen before retrying. Unsaved state remains protected");
  });
  connect(m_characterFormatState->deadline, &QTimer::timeout, this, [this] {
    cancelCharacterFormatDialog();
    finishCharacterFormat(
        "Character format timed out; reopen before retrying. Unsaved state remains protected");
  });
  connect(m_thesaurusState->deadline, &QTimer::timeout, this, [this] {
    cancelThesaurusDialog();
    finishThesaurusDialog(
        "Thesaurus timed out; reopen before retrying. Unsaved state remains protected");
  });
  connect(m_viewLayoutState->deadline, &QTimer::timeout, this, [this] {
    finishViewLayout(
        "Page view layout update timed out; reopen before retrying");
  });
  connect(m_selectionModeState->deadline, &QTimer::timeout, this, [this] {
    finishSelectionMode(
        "Selection mode update timed out; reopen before retrying");
  });
  connect(m_onlineAutoFormatState->deadline, &QTimer::timeout, this, [this] {
    finishOnlineAutoFormat(
        "Automatic formatting while typing timed out; reopen before retrying");
  });
  m_pageDeadline = new QTimer(this);
  m_pageDeadline->setSingleShot(true);
  connect(m_pageDeadline, &QTimer::timeout, this, [this] {
    m_pageBlocked = true;
    finishPageNavigation("Page navigation timed out; reopen before retrying");
  });
  m_searchDeadline = new QTimer(this);
  m_searchDeadline->setSingleShot(true);
  connect(m_searchDeadline, &QTimer::timeout, this, [this] {
    finishLiteralSearch("Find timed out; reopen the document before retrying");
  });
  m_literalReplaceDeadline = new QTimer(this);
  m_literalReplaceDeadline->setSingleShot(true);
  connect(m_literalReplaceDeadline, &QTimer::timeout, this, [this] {
    m_literalReplaceBlocked = true;
    finishLiteralReplace(
        "Literal replacement timed out; unsaved state remains protected");
  });
  connect(m_bookmarkState->navigationDeadline, &QTimer::timeout, this, [this] {
    finishBookmarkNavigation(
        "Bookmark navigation timed out; reopen before retrying");
  });
  connect(m_bookmarkState->deletionDeadline, &QTimer::timeout, this, [this] {
    finishBookmarkDeletion(
        "Bookmark deletion timed out; unsaved state remains protected");
  });
  m_textCaseDeadline = new QTimer(this);
  m_textCaseDeadline->setSingleShot(true);
  connect(m_textCaseDeadline, &QTimer::timeout, this, [this] {
    finishTextCase(
        "Text-case conversion timed out; unsaved state remains protected");
  });
  m_listActionDeadline = new QTimer(this);
  m_listActionDeadline->setSingleShot(true);
  connect(m_listActionDeadline, &QTimer::timeout, this, [this] {
    finishListAction(
        "List action timed out; unsaved state remains protected");
  });
  m_listStructureState = new ListStructureWorkerState(this);
  connect(m_listStructureState->deadline, &QTimer::timeout, this, [this] {
    finishListStructure(
        "List structure action timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_paragraphStyleDeadline = new QTimer(this);
  m_paragraphStyleDeadline->setSingleShot(true);
  connect(m_paragraphStyleDeadline, &QTimer::timeout, this, [this] {
    finishParagraphStyleUpdate(
        "Paragraph-style update timed out; unsaved state remains protected");
  });
  m_paragraphStyleCreationDeadline = new QTimer(this);
  m_paragraphStyleCreationDeadline->setSingleShot(true);
  connect(m_paragraphStyleCreationDeadline, &QTimer::timeout, this, [this] {
    finishParagraphStyleCreation(
        "Paragraph-style creation timed out; unsaved state remains protected");
  });
  m_paragraphStyleDeletionDeadline = new QTimer(this);
  m_paragraphStyleDeletionDeadline->setSingleShot(true);
  connect(m_paragraphStyleDeletionDeadline, &QTimer::timeout, this, [this] {
    finishParagraphStyleDeletion(
        "Paragraph-style deletion timed out; unsaved state remains protected");
  });
  m_languageDeadline = new QTimer(this);
  m_languageDeadline->setSingleShot(true);
  connect(m_languageDeadline, &QTimer::timeout, this, [this] {
    finishLanguageSelection(
        "Language selection timed out; unsaved state remains protected");
  });
  m_specialCharacterDeadline = new QTimer(this);
  m_specialCharacterDeadline->setSingleShot(true);
  connect(m_specialCharacterDeadline, &QTimer::timeout, this, [this] {
    finishSpecialCharacter(
        "Special-character insertion timed out; unsaved state remains protected");
  });
  m_insertDocumentDeadline = new QTimer(this);
  m_insertDocumentDeadline->setSingleShot(true);
  connect(m_insertDocumentDeadline, &QTimer::timeout, this, [this] {
    finishDocumentInsertion("timeout");
  });
  m_tableOfContentsDeadline = new QTimer(this);
  m_tableOfContentsDeadline->setSingleShot(true);
  connect(m_tableOfContentsDeadline, &QTimer::timeout, this, [this] {
    cancelTableOfContentsDialog();
    finishTableOfContents(
        "Table-of-contents insertion timed out; unsaved state remains protected");
  });
  m_tableCaptionDeadline = new QTimer(this);
  m_tableCaptionDeadline->setSingleShot(true);
  connect(m_tableCaptionDeadline, &QTimer::timeout, this, [this] {
    cancelTableCaptionDialog();
    finishTableCaption(m_tableCaptionImageTarget
        ? "Image-caption insertion timed out; unsaved state remains protected"
        : "Table-caption insertion timed out; unsaved state remains protected");
  });
  m_tableOfContentsUpdateDeadline = new QTimer(this);
  m_tableOfContentsUpdateDeadline->setSingleShot(true);
  connect(m_tableOfContentsUpdateDeadline, &QTimer::timeout, this, [this] {
    finishTableOfContentsUpdate(
        "Table-of-contents update timed out; unsaved state remains protected");
  });
  m_fieldsUpdateDeadline = new QTimer(this);
  m_fieldsUpdateDeadline->setSingleShot(true);
  connect(m_fieldsUpdateDeadline, &QTimer::timeout, this, [this] {
    finishFieldsUpdate(
        "Field update timed out; unsaved state remains protected");
  });
  m_tableOfContentsRemovalDeadline = new QTimer(this);
  m_tableOfContentsRemovalDeadline->setSingleShot(true);
  connect(m_tableOfContentsRemovalDeadline, &QTimer::timeout, this, [this] {
    finishTableOfContentsRemoval(
        "Table-of-contents removal timed out; unsaved state remains protected");
  });
  m_tableOfContentsEditDeadline = new QTimer(this);
  m_tableOfContentsEditDeadline->setSingleShot(true);
  connect(m_tableOfContentsEditDeadline, &QTimer::timeout, this, [this] {
    cancelTableOfContentsEditDialog();
    finishTableOfContentsEdit(
        "Table-of-contents edit timed out; unsaved state remains protected");
  });
  connect(m_sectionState->renameDeadline, &QTimer::timeout, this, [this] {
    cancelSectionRenameDialog();
    finishSectionRename(
        "Section rename timed out; unsaved state remains protected");
  });
  connect(m_sectionState->removalDeadline, &QTimer::timeout, this, [this] {
    if (!m_sectionState->removalCancelSent)
      cancelSectionRemovalDialog();
    finishSectionRemoval(
        "Section removal timed out; unsaved state remains protected");
  });
  m_formulaObjectDeadline = new QTimer(this);
  m_formulaObjectDeadline->setSingleShot(true);
  connect(m_formulaObjectDeadline, &QTimer::timeout, this, [this] {
    finishFormulaObject(
        "Formula-object insertion timed out; unsaved state remains protected");
  });
  m_tableSelectionDeadline = new QTimer(this);
  m_tableSelectionDeadline->setSingleShot(true);
  connect(m_tableSelectionDeadline, &QTimer::timeout, this, [this] {
    finishTableSelection("Table selection timed out; reopen before retrying");
  });
  m_imageWrapDeadline = new QTimer(this);
  m_imageWrapDeadline->setSingleShot(true);
  connect(m_imageWrapDeadline, &QTimer::timeout, this, [this] {
    finishImageWrap(
        "Image wrapping timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_imageAnchorDeadline = new QTimer(this);
  m_imageAnchorDeadline->setSingleShot(true);
  connect(m_imageAnchorDeadline, &QTimer::timeout, this, [this] {
    finishImageAnchor(
        "Image anchoring timed out; reopen before retrying. Unsaved state remains protected");
  });
  connect(m_imageArrangeState->deadline, &QTimer::timeout, this, [this] {
    finishImageArrange(
        "Image arrangement timed out; reopen before retrying. Unsaved state remains protected");
  });
  connect(m_imageAlignState->deadline, &QTimer::timeout, this, [this] {
    finishImageAlign(
        "Image alignment timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_imageReplacementDeadline = new QTimer(this);
  m_imageReplacementDeadline->setSingleShot(true);
  connect(m_imageReplacementDeadline, &QTimer::timeout, this, [this] {
    finishImageReplacement(
        "Image replacement timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_imageResizeDeadline = new QTimer(this);
  m_imageResizeDeadline->setSingleShot(true);
  connect(m_imageResizeDeadline, &QTimer::timeout, this, [this] {
    finishImageResize(
        "Image resizing timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_splitCellDeadline = new QTimer(this);
  m_splitCellDeadline->setSingleShot(true);
  connect(m_splitCellDeadline, &QTimer::timeout, this, [this] {
    finishSplitTableCell(
        "Split Cells timed out; unsaved state remains protected");
  });
  m_tableSplitState = new TableSplitWorkerState(this);
  connect(m_tableSplitState->deadline, &QTimer::timeout, this, [this] {
    finishSplitTable(
        "Split Table timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_tableDistributeRowsState = new TableDistributeRowsWorkerState(this);
  connect(m_tableDistributeRowsState->deadline, &QTimer::timeout, this, [this] {
    finishTableDistributeRows(
        "Distribute Rows Evenly timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_tableBorderDeadline = new QTimer(this);
  m_tableBorderDeadline->setSingleShot(true);
  connect(m_tableBorderDeadline, &QTimer::timeout, this, [this] {
    finishTableBorder(
        "Table Borders timed out; unsaved state remains protected");
  });
  m_tableCellBackgroundDeadline = new QTimer(this);
  m_tableCellBackgroundDeadline->setSingleShot(true);
  connect(m_tableCellBackgroundDeadline, &QTimer::timeout, this, [this] {
    finishTableCellBackground(
        "Cell Background timed out; unsaved state remains protected");
  });
  m_tableCellVerticalAlignmentDeadline = new QTimer(this);
  m_tableCellVerticalAlignmentDeadline->setSingleShot(true);
  connect(m_tableCellVerticalAlignmentDeadline, &QTimer::timeout, this,
          [this] {
            finishTableCellVerticalAlignment(
                "Cell vertical alignment timed out; reopen before retrying. Unsaved state remains protected");
          });
  m_tableToTextDeadline = new QTimer(this);
  m_tableToTextDeadline->setSingleShot(true);
  connect(m_tableToTextDeadline, &QTimer::timeout, this, [this] {
    finishTableToText(
        "Table to Text timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_textToTableDeadline = new QTimer(this);
  m_textToTableDeadline->setSingleShot(true);
  connect(m_textToTableDeadline, &QTimer::timeout, this, [this] {
    finishTextToTable(
        "Text to Table timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_sortDeadline = new QTimer(this);
  m_sortDeadline->setSingleShot(true);
  connect(m_sortDeadline, &QTimer::timeout, this, [this] {
    cancelSortDialog();
    finishSortSelection(
        "Sort timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_wordCount = new WordCountWorkerState(this);
  connect(m_wordCount->deadline, &QTimer::timeout, this, [this] {
    cancelWordCountDialog();
    if (m_wordCount->phase == WordCountWorkerState::Phase::Closing)
      finishLiveWordCount("Word Count close was not confirmed; reopen before retrying");
    else
      finishWordCount("Word Count timed out; reopen before retrying");
  });
  connect(m_spellingState->deadline, &QTimer::timeout, this, [this] {
    cancelSpellingDialog();
    finishSpellingDialog(
        "Spelling timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_documentPropertiesDeadline = new QTimer(this);
  m_documentPropertiesDeadline->setSingleShot(true);
  connect(m_documentPropertiesDeadline, &QTimer::timeout, this, [this] {
    cancelDocumentPropertiesDialog();
    finishDocumentProperties(
        "Document Properties timed out; reopen before retrying. Unsaved state remains protected");
  });
  m_commentDeadline = new QTimer(this);
  m_commentDeadline->setSingleShot(true);
  connect(m_commentDeadline, &QTimer::timeout, this, [this] {
    finishCommentInsertion(false,
        "Comment insertion timed out; reopen before retrying");
  });
  m_commentNavigationDeadline = new QTimer(this);
  m_commentNavigationDeadline->setSingleShot(true);
  connect(m_commentNavigationDeadline, &QTimer::timeout, this, [this] {
    finishCommentNavigation(
        "Comment navigation timed out; reopen before retrying");
  });
  m_commentDeletionDeadline = new QTimer(this);
  m_commentDeletionDeadline->setSingleShot(true);
  connect(m_commentDeletionDeadline, &QTimer::timeout, this, [this] {
    finishCommentDeletion(
        "Comment deletion timed out; unsaved state remains protected");
  });
  m_redlineNavigationDeadline = new QTimer(this);
  m_redlineNavigationDeadline->setSingleShot(true);
  connect(m_redlineNavigationDeadline, &QTimer::timeout, this, [this] {
    finishRedlineNavigation(
        "Tracked-change navigation timed out; reopen before retrying");
  });
  m_redlineDecisionState = new RedlineDecisionWorkerState(this);
  connect(m_redlineDecisionState->deadline, &QTimer::timeout, this, [this] {
    finishRedlineDecision(
        m_redlineDecisionState->action == RedlineDecisionAction::Reinstate
            ? QStringLiteral(
                  "Reject but Track timed out; reopen before retrying. Unsaved state remains protected")
            : QStringLiteral(
                  "Tracked-change decision timed out; unsaved state remains protected"));
  });
  m_trackedChangesVisibilityDeadline = new QTimer(this);
  m_trackedChangesVisibilityDeadline->setSingleShot(true);
  connect(m_trackedChangesVisibilityDeadline, &QTimer::timeout, this, [this] {
    finishTrackedChangesVisibility(
        "Tracked-change visibility timed out; reopen before retrying");
  });
  m_formattingMarksDeadline = new QTimer(this);
  m_formattingMarksDeadline->setSingleShot(true);
  connect(m_formattingMarksDeadline, &QTimer::timeout, this, [this] {
    finishFormattingMarks(
        "Formatting-marks update timed out; reopen before retrying");
  });
  m_spellOnlineDeadline = new QTimer(this);
  m_spellOnlineDeadline->setSingleShot(true);
  connect(m_spellOnlineDeadline, &QTimer::timeout, this, [this] {
    finishSpellOnline(
        "Automatic spellcheck update timed out; reopen before retrying");
  });
  m_formatPaintbrushStateDeadline = new QTimer(this);
  m_formatPaintbrushStateDeadline->setSingleShot(true);
  connect(m_formatPaintbrushStateDeadline, &QTimer::timeout, this, [this] {
    finishFormatPaintbrushState(
        "Clone Formatting state update timed out; reopen before retrying");
  });
  m_formatPaintbrushApplyDeadline = new QTimer(this);
  m_formatPaintbrushApplyDeadline->setSingleShot(true);
  connect(m_formatPaintbrushApplyDeadline, &QTimer::timeout, this, [this] {
    finishFormatPaintbrushApply(
        "Clone Formatting application timed out; unsaved state remains protected",
        true);
  });
}
LibreOfficeWorker::~LibreOfficeWorker() { shutdown(); }
void LibreOfficeWorker::shutdown() {
  if (m_formulaObjectEditorActive && m_document && m_loopRunning) {
    // The embedded Math editor owns VCL state beneath the Writer document.
    // Return to the native loop once after Escape before destroying either
    // object; immediate destruction corrupts the helper allocator.
    m_operations.clear();
    m_formulaObjectEditorActive = false;
    m_document->pClass->postKeyEvent(m_document.get(), LOK_KEYEVENT_KEYINPUT,
                                     0, 1281);
    m_operations.push_front([this] { shutdown(); });
    // The first return delivers Escape; the second flushes the resulting
    // focus/callback transition before the shutdown continuation destroys
    // the embedded object and its Writer owner.
    m_operations.push_front([] {});
    return;
  }
  m_operations.clear();
  close();
  m_stopping = true;
  if (m_loopRunning)
    return; // poll() ends the LOK loop before destroying its owning office.
  m_office.reset();
  m_contexts.clear();
  emit stopped();
}
void LibreOfficeWorker::enqueue(std::function<void()> operation) {
  if (m_stopping)
    return;
  if (m_operations.size() >= 128) {
    emit failed(m_epoch, "Native operation queue exceeds limit");
    shutdown();
    return;
  }
  if (m_loopRunning)
    m_operations.push_back(std::move(operation));
  else
    operation();
}
void LibreOfficeWorker::runLoop() {
  if (!m_office || m_stopping || m_loopRunning)
    return;
  m_loopRunning = true;
  m_office->pClass->runLoop(m_office.get(), poll, wake, this);
  m_loopRunning = false;
  if (!m_stopping)
    emit failed(m_epoch, "LOK unipoll loop returned unexpectedly; use a "
                         "matching validated runtime");
  shutdown();
}
int LibreOfficeWorker::poll(void *context, int timeoutUs) {
  auto *self = static_cast<LibreOfficeWorker *>(context);
  if (self->m_stopping)
    return -1;
  auto *dispatcher = QAbstractEventDispatcher::instance(self->thread());
  bool handled = dispatcher->processEvents(QEventLoop::AllEvents);
  if (self->m_operations.empty() && !handled && timeoutUs != 0 &&
      !self->m_stopping) {
    // LOK supplies its next timer deadline. Qt queued calls and LOK wakeups
    // interrupt the dispatcher, so this introduces no guessed polling delay.
    QTimer deadline;
    deadline.setSingleShot(true);
    if (timeoutUs > 0)
      deadline.start(qMax(1, (timeoutUs + 999) / 1000));
    handled = dispatcher->processEvents(QEventLoop::AllEvents |
                                        QEventLoop::WaitForMoreEvents);
  }
  if (!self->m_operations.empty() && !self->m_stopping &&
      !self->m_executingOperation) {
    QScopedValueRollback<bool> executing(self->m_executingOperation, true);
    auto operation = std::move(self->m_operations.front());
    self->m_operations.pop_front();
    operation();
    handled = true;
  }
  // Return to VCL between operations. Its derived accelerator dispatches and
  // callback flushes must run before the next input/IME operation. Draining a
  // whole Qt MetaCall burst here otherwise reorders those derived effects.
  return self->m_stopping ? -1 : int(handled);
}
void LibreOfficeWorker::wake(void *context) {
  auto *self = static_cast<LibreOfficeWorker *>(context);
  if (auto *dispatcher = QAbstractEventDispatcher::instance(self->thread()))
    dispatcher->wakeUp();
}
void LibreOfficeWorker::onCallback(int type, const char *payload, void *data) {
  auto *c = static_cast<CallbackContext *>(data);
#ifdef LM_STOCK_LOK26
  // LOK can call us with SolarMutex held. Never block waiting for Qt or
  // carry a borrowed payload/context past this call. Recheck on the owner.
  if (QThread::currentThread() != c->engine->thread()) {
    QMetaObject::invokeMethod(c->engine,
        [context = *c, type, bytes = QByteArray(payload)]() mutable {
          onCallback(type, bytes.isNull() ? nullptr : bytes.constData(), &context);
        }, Qt::QueuedConnection);
    return;
  }
  if (c->engine->m_stopping || !c->engine->m_document)
    return;
#endif
  if (c->epoch != c->engine->m_epoch)
    return;
  bool suppressPlainTextContentControlReceipt = false;
  if (qEnvironmentVariableIntValue("LM_TRACE_CALLBACKS"))
    qInfo() << "LOK callback" << type
            << QByteArray(payload ? payload : "").left(400);
  auto *search = c->engine;
  if (type == LOK_CALLBACK_CONTEXT_MENU && c->engine->m_pointerMenu) {
    auto &request = *c->engine->m_pointerMenu;
    ++request.callbackCount;
    const QByteArray menuData(payload ? payload : "");
    if (request.callbackCount == 1 && menuData.size() <= 64 * 1024) {
      const auto entries = QJsonDocument::fromJson(menuData).object()
                               .value("menu").toArray();
      bool replace = false;
      bool properties = false;
      for (const auto &entry : entries) {
        const auto command = entry.toObject().value("command").toString();
        replace |= command == ".uno:ChangePicture";
        properties |= command == ".uno:GraphicDialog";
      }
      request.graphic = replace && properties;
    }
  }
  if (type == LOK_CALLBACK_STATE_CHANGED) {
    const QByteArray state(payload ? payload : "");
    static const QByteArray prefix(".uno:LanguageStatus=");
    if (state.startsWith(prefix)) {
      const auto value = QString::fromUtf8(state.mid(prefix.size()));
      search->m_languageStatusObserved = true;
      search->m_nativeLanguageStatus = isBoundedLanguageStatus(value)
          ? value : QString();
    }
    if (state.startsWith(QByteArrayLiteral(".uno:Undo=")) ||
        state.startsWith(QByteArrayLiteral(".uno:Redo=")))
      search->scheduleUndoRedoHistoryRefresh();
    static const QByteArray selectionPrefix(".uno:SelectionMode=");
    if (state.startsWith(selectionPrefix)) {
      bool ok = false;
      const int mode = state.mid(selectionPrefix.size()).toInt(&ok);
      if (!ok || !validSelectionMode(mode)) {
        search->m_selectionModeState->observe(-1);
        if (search->m_selectionModeState->ticket)
          search->finishSelectionMode(
              "LibreOffice returned a malformed selection mode state");
      } else {
        search->m_selectionModeState->observe(mode);
        if (search->m_selectionModeState->ticket &&
            search->m_selectionModeState->targetObserved &&
            search->m_selectionModeState->receiptObserved) {
          QMetaObject::invokeMethod(
              search,
              [worker = search, epoch = c->epoch,
               ticket = search->m_selectionModeState->ticket] {
                worker->enqueue([worker, epoch, ticket] {
                  if (worker->m_epoch == epoch &&
                      worker->m_selectionModeState->ticket == ticket)
                    worker->finishSelectionMode();
                });
              });
        }
      }
    }
  }
  // Undo/Redo availability often remains enabled while later commands add
  // more entries. Refresh on the native completion boundary as well, or the
  // visible history menu would retain only the first edit until availability
  // changes again. The scheduler coalesces callback bursts and returns to VCL
  // before querying command values.
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT)
    search->scheduleUndoRedoHistoryRefresh();
  if (search->m_searchTicket) {
    const QByteArray bytes(payload ? payload : "");
    if (type == LOK_CALLBACK_SEARCH_NOT_FOUND) {
      if (QString::fromUtf8(bytes) != search->m_searchText) search->finishLiteralSearch("Unexpected Find result identity");
      else search->m_searchNotFound = true;
    } else if (type == LOK_CALLBACK_SEARCH_RESULT_SELECTION) {
      const bool geometryValid = search->m_searchAll
          ? literalFindAllSelection(bytes, search->m_searchText).valid
          : !literalSearchRectangle(bytes, search->m_searchText).isEmpty();
      if (!geometryValid) {
        search->finishLiteralSearch(search->m_searchAll
            ? "Unsupported Find All result geometry"
            : "Unsupported Find result geometry");
      } else {
        search->m_searchPayload = bytes;
        if (!search->m_searchAll) {
          char *mime = nullptr;
          char *selected = search->m_document->pClass->getTextSelection(search->m_document.get(), "text/plain;charset=utf-8", &mime);
          int length = 0;
          if (selected) while (length <= 8192 && selected[length]) ++length;
          search->m_searchSelected = selected && length <= 8192 ? QString::fromUtf8(selected, length) : QString();
          free(selected); free(mime);
        }
      }
    } else if (type == LOK_CALLBACK_UNO_COMMAND_RESULT) {
      const auto result = QJsonDocument::fromJson(bytes).object();
      if (result.value("commandName") == ".uno:ExecuteSearch") {
        if (!result.value("success").isBool()) search->finishLiteralSearch("Malformed Find receipt");
        else search->m_searchReceipt = true;
      }
    }
    const bool canFinish = search->m_searchTicket && search->m_searchReceipt &&
        (search->m_searchNotFound || !search->m_searchPayload.isEmpty());
    if (canFinish && (search->m_searchAll || search->m_searchNotFound)) {
      search->finishLiteralSearch();
    } else if (canFinish) {
      // Return to Core before reading the selection. A later match can have
      // the same text as the old selection at a different document position.
      search->m_searchReceipt = false;
      QMetaObject::invokeMethod(
          search, [search, epoch = c->epoch, ticket = search->m_searchTicket] {
            search->enqueue([search, epoch, ticket] {
              if (search->m_epoch == epoch && search->m_searchTicket == ticket)
                search->finishLiteralSearch();
            });
          });
    }
  }
  if (search->m_literalReplaceIntent) {
    const QByteArray bytes(payload ? payload : "");
    if (!search->m_literalReplaceAll &&
        type == LOK_CALLBACK_SEARCH_NOT_FOUND) {
      if (QString::fromUtf8(bytes) != search->m_literalReplaceText)
        search->finishLiteralReplace(
            "Unexpected replacement continuation identity");
      else
        search->m_literalReplaceNotFound = true;
    } else if (!search->m_literalReplaceAll &&
               type == LOK_CALLBACK_SEARCH_RESULT_SELECTION) {
      const auto rectangle =
          literalSearchRectangle(bytes, search->m_literalReplaceText);
      if (rectangle.isEmpty()) {
        search->finishLiteralReplace(
            "Unsupported replacement continuation geometry");
      } else {
        search->m_literalReplaceRectangle = rectangle;
        char *mime = nullptr;
        char *selected = search->m_document->pClass->getTextSelection(
            search->m_document.get(), "text/plain;charset=utf-8", &mime);
        int length = 0;
        if (selected)
          while (length <= 8192 && selected[length]) ++length;
        search->m_literalReplaceSelected =
            selected && length <= 8192 ? QString::fromUtf8(selected, length)
                                       : QString();
        free(selected);
        free(mime);
      }
    } else if (!search->m_literalReplaceAll &&
               type == LOK_CALLBACK_TEXT_SELECTION) {
      // Writer Command=2 (replace current and find next) reports the next
      // match through its ordinary text-selection callback, not through
      // SEARCH_RESULT_SELECTION. Bind the page geometry to the bounded native
      // selection while this is the only outstanding replacement operation.
      const auto rectangle = literalTextSelectionBounds(bytes);
      if (!rectangle.isEmpty()) {
        char *mime = nullptr;
        char *selected = search->m_document->pClass->getTextSelection(
            search->m_document.get(), "text/plain;charset=utf-8", &mime);
        int length = 0;
        if (selected)
          while (length <= 8192 && selected[length]) ++length;
        const QString value = selected && length <= 8192
            ? QString::fromUtf8(selected, length)
            : QString();
        free(selected);
        free(mime);
        const bool matches = search->m_literalReplaceRegularExpression
            ? (!value.isEmpty() && value.size() <= 8192)
            : literalSelectionMatches(
                value, search->m_literalReplaceText,
                search->m_literalReplaceMatchCase,
                search->m_literalReplaceMatchDiacritics);
        if (!matches)
          search->finishLiteralReplace(
              "Unexpected replacement continuation selection");
        else {
          search->m_literalReplaceSelected = value;
          search->m_literalReplaceRectangle = rectangle;
        }
      }
    } else if (type == LOK_CALLBACK_UNO_COMMAND_RESULT) {
      const auto result = QJsonDocument::fromJson(bytes).object();
      if (result.value("commandName") == ".uno:ExecuteSearch") {
        if (!result.value("success").isBool())
          search->finishLiteralReplace(
              "Malformed literal replacement receipt");
        else {
          search->m_literalReplaceReceipt = true;
          search->m_literalReplaceReceiptSuccess =
              result.value("success").toBool();
          if (search->m_literalReplaceAll &&
              !search->m_literalReplaceFinishQueued) {
            search->m_literalReplaceFinishQueued = true;
            const auto epoch = search->m_epoch;
            const auto intent = search->m_literalReplaceIntent;
            QMetaObject::invokeMethod(search, [search, epoch, intent] {
              search->enqueue([search, epoch, intent] {
                if (search->m_epoch == epoch &&
                    search->m_literalReplaceIntent == intent)
                  search->finishLiteralReplace();
              });
            });
          }
        }
      }
    }
    if (!search->m_literalReplaceAll && search->m_literalReplaceIntent &&
        search->m_literalReplaceReceipt &&
        (search->m_literalReplaceNotFound ||
         !search->m_literalReplaceRectangle.isEmpty()))
      search->finishLiteralReplace();
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT && c->engine->m_tableSelectionTicket) {
    const auto result = QJsonDocument::fromJson(QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == c->engine->m_tableSelectionCommand) {
      const bool cell = c->engine->m_tableSelectionCommand == ".uno:EntireCell";
      if (!result.value("success").isBool() || (!cell && !result.value("success").toBool()))
        c->engine->finishTableSelection("LibreOffice did not confirm table selection");
      else {
        c->engine->m_tableSelectionReceipt = true;
        c->engine->finishTableSelection();
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT && c->engine->m_noteIntent) {
    const auto result = QJsonDocument::fromJson(QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() == c->engine->m_pendingNoteCommand) {
      if (c->engine->m_pendingNoteCommand ==
          ".uno:InsertPlainTextContentControl") {
        suppressPlainTextContentControlReceipt = true;
        const bool valid = result.value("success").isBool();
        c->engine->m_noteReceipt = valid && result.value("success").toBool();
        const auto epoch = c->engine->m_epoch;
        const auto intent = c->engine->m_noteIntent;
        const QString error = c->engine->m_noteReceipt
            ? QString()
            : valid
            ? QStringLiteral("LibreOffice rejected Plain Text Content Control")
            : QStringLiteral("LibreOffice returned a malformed Plain Text Content Control receipt");
        QMetaObject::invokeMethod(c->engine,
            [worker = c->engine, epoch, intent, error] {
              worker->enqueue([worker, epoch, intent, error] {
                if (worker->m_epoch == epoch &&
                    worker->m_noteIntent == intent)
                  worker->finishPlainTextContentControl(error);
              });
            });
      } else {
      const auto intent = c->engine->m_noteIntent;
      const auto command = c->engine->m_pendingNoteCommand;
      const bool explicitFailure = result.value("success") == QJsonValue(false);
      const bool unchanged = explicitFailure && c->engine->m_noteUndoBefore >= 0 &&
          c->engine->historyCount(false) == c->engine->m_noteUndoBefore &&
          c->engine->paragraphSnapshot() == c->engine->m_noteParagraphBefore &&
          c->engine->m_document &&
          c->engine->m_document->pClass->getA11yCaretPosition(c->engine->m_document.get()) ==
              c->engine->m_noteCursorBefore &&
          LIBREOFFICEKIT_DOCUMENT_HAS(c->engine->m_document.get(), getSelectionType) &&
          c->engine->m_document->pClass->getSelectionType(c->engine->m_document.get()) ==
              c->engine->m_noteSelectionBefore;
      c->engine->m_noteIntent = 0;
      c->engine->m_pendingNoteCommand.clear();
      c->engine->m_noteUndoBefore = c->engine->m_noteCursorBefore = -1;
      c->engine->m_noteSelectionBefore = -1;
      c->engine->m_noteParagraphBefore.clear();
      if (unchanged)
        emit c->engine->editUnchanged(c->epoch, intent,
                                     QString("LibreOffice rejected %1 in this context without changing the document")
                                         .arg(command));
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT && c->engine->m_bookmarkState->intent &&
      !c->engine->m_bookmarkState->receiptPending) {
    const auto result = QJsonDocument::fromJson(QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:InsertBookmark") {
      c->engine->m_bookmarkState->receiptPending = true;
      QMetaObject::invokeMethod(c->engine, [worker = c->engine, epoch = c->epoch,
                                           intent = c->engine->m_bookmarkState->intent] {
        worker->enqueue([worker, epoch, intent] {
          if (worker->m_epoch == epoch && worker->m_bookmarkState->intent == intent)
            worker->finishBookmarkInsertion();
        });
      });
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_bookmarkState->navigationTicket &&
      !c->engine->m_bookmarkState->navigationReceiptObserved) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:GotoMark") {
      // Writer 25.8.3.2 reports success=false even when exact bookmark
      // navigation succeeds. The receipt is only a sequencing boundary; the
      // postcondition below is established from native identity/geometry.
      c->engine->m_bookmarkState->navigationReceiptObserved = true;
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           ticket = c->engine->m_bookmarkState->navigationTicket] {
            worker->enqueue([worker, epoch, ticket] {
              if (worker->m_epoch == epoch &&
                  worker->m_bookmarkState->navigationTicket == ticket)
                worker->finishBookmarkNavigation();
            });
          });
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_bookmarkState->deletionIntent &&
      !c->engine->m_bookmarkState->deletionReceiptObserved) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:DeleteBookmark") {
      // Writer 25.8.3.2 reports success=false/wasModified=false for both an
      // exact deletion and every verified no-op boundary. The receipt only
      // orders the postcondition query; catalogue and history prove outcome.
      c->engine->m_bookmarkState->deletionReceiptObserved = true;
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_bookmarkState->deletionIntent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_bookmarkState->deletionIntent == intent)
                worker->finishBookmarkDeletion();
            });
          });
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableToTextIntent &&
      !c->engine->m_tableToTextReceiptObserved) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:ConvertTableToText") {
      if (!result.value("success").isBool() ||
          !result.value("wasModified").isBool()) {
        // Do not query or refresh LOK while its callback is still active.
        // Serialize malformed completion through the same worker queue as a
        // well-formed receipt, while retaining the accepted edit intent.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableToTextIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableToTextIntent == intent)
                  worker->finishTableToText(
                      "LibreOffice returned a malformed Table to Text receipt; unsaved state remains protected");
              });
            });
      } else {
        // Writer reports success=false/wasModified=false for the verified
        // mutation. This receipt is only a sequencing boundary; exact native
        // history below is the mutation authority.
        c->engine->m_tableToTextReceiptObserved = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableToTextIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableToTextIntent == intent)
                  worker->finishTableToText();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_textToTableIntent &&
      !c->engine->m_textToTableReceiptObserved) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:ConvertTextToTable") {
      if (!result.value("success").isBool() ||
          !result.value("wasModified").isBool()) {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_textToTableIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_textToTableIntent == intent)
                  worker->finishTextToTable(
                      "LibreOffice returned a malformed Text to Table receipt; unsaved state remains protected");
              });
            });
      } else {
        // Writer 25.8.3.2 reports false/false even when conversion succeeds.
        // The callback orders the native-history postcondition query only.
        c->engine->m_textToTableReceiptObserved = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_textToTableIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_textToTableIntent == intent)
                  worker->finishTextToTable();
              });
            });
      }
    }
  }
  if (lokIsJsDialog(type) &&
      (c->engine->m_documentPropertiesTicket ||
       c->engine->m_documentPropertiesIntent)) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    auto *worker = c->engine;
    const auto epoch = c->epoch;
    const auto ticket = worker->m_documentPropertiesTicket;
    const auto intent = worker->m_documentPropertiesIntent;
    const auto queueFailure = [worker, epoch, ticket, intent](
                                  const QString &error) {
      if (worker->m_documentPropertiesFinishQueued)
        return;
      worker->m_documentPropertiesFinishQueued = true;
      QMetaObject::invokeMethod(worker,
                                [worker, epoch, ticket, intent, error] {
        worker->enqueue([worker, epoch, ticket, intent, error] {
          if (worker->m_epoch != epoch ||
              worker->m_documentPropertiesTicket != ticket ||
              worker->m_documentPropertiesIntent != intent)
            return;
          worker->cancelDocumentPropertiesDialog();
          worker->finishDocumentProperties(error);
        });
      });
    };
    if (object.value("jsontype") == "dialog" &&
        object.value("dialogid") == "DocumentPropertiesDialog" &&
        object.value("action").toString().isEmpty() &&
        !worker->m_documentPropertiesWindowId) {
      worker->m_documentPropertiesWindowId =
          object.value("id").toVariant().toULongLong();
      QString contractError;
      const auto data = documentPropertiesDialogData(object, &contractError);
      if (!contractError.isEmpty()) {
        queueFailure(contractError);
        return;
      }
      QList<QByteArray> edits;
      if (intent && !worker->m_documentPropertiesReadingBack) {
        if (data != worker->m_documentPropertiesExpected) {
          queueFailure("Document Properties values changed before editing");
          return;
        }
        edits = documentPropertiesEdits(
            object, data, worker->m_documentPropertiesValues);
        if (edits.isEmpty()) {
          queueFailure("LibreOffice did not expose editable Document Properties controls");
          return;
        }
      }
      worker->m_documentPropertiesData = data;
      const auto windowId = worker->m_documentPropertiesWindowId;
      // Let the initial tab controls finish construction before a response.
      QTimer::singleShot(300, worker,
                         [worker, epoch, ticket, intent, windowId, edits] {
        if (worker->m_epoch != epoch ||
            worker->m_documentPropertiesTicket != ticket ||
            worker->m_documentPropertiesIntent != intent ||
            worker->m_documentPropertiesWindowId != windowId ||
            worker->m_documentPropertiesFinishQueued)
          return;
        worker->sendDocumentPropertiesResponse(edits);
      });
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   worker->m_documentPropertiesWindowId) {
      worker->m_documentPropertiesDialogClosed = true;
      if (!worker->m_documentPropertiesResponseSent ||
          worker->m_documentPropertiesData.isEmpty()) {
        queueFailure(
            "LibreOffice closed Document Properties before returning its values");
      } else if (!worker->m_documentPropertiesFinishQueued) {
        worker->m_documentPropertiesFinishQueued = true;
        QTimer::singleShot(200, worker,
                           [worker, epoch, ticket, intent] {
          worker->enqueue([worker, epoch, ticket, intent] {
            if (worker->m_epoch != epoch ||
                worker->m_documentPropertiesTicket != ticket ||
                worker->m_documentPropertiesIntent != intent)
              return;
            if (worker->m_documentPropertiesMutationStarted &&
                !worker->m_documentPropertiesReadingBack) {
              worker->m_documentPropertiesReadingBack = true;
              worker->beginDocumentPropertiesReadback();
            } else {
              worker->finishDocumentProperties();
            }
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               !worker->m_documentPropertiesWindowId) {
      queueFailure(
          "LibreOffice opened an unexpected dialog for Document Properties");
    }
  }
  if (lokIsJsDialog(type) &&
      (c->engine->m_paragraphIndentState->ticket ||
       c->engine->m_paragraphIndentState->intent)) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    auto *worker = c->engine;
    auto *state = worker->m_paragraphIndentState;
    const auto epoch = c->epoch;
    const auto ticket = state->ticket;
    const auto intent = state->intent;
    const auto queueFailure = [worker, state, epoch, ticket, intent](
                                  const QString &error) {
      if (state->finishQueued)
        return;
      state->finishQueued = true;
      QMetaObject::invokeMethod(worker, [worker, state, epoch, ticket, intent,
                                         error] {
        worker->enqueue([worker, state, epoch, ticket, intent, error] {
          if (worker->m_epoch != epoch || state->ticket != ticket ||
              state->intent != intent)
            return;
          worker->cancelParagraphIndentDialog();
          worker->finishParagraphIndents(error);
        });
      });
    };
    if (object.value("jsontype") == "dialog" &&
        object.value("dialogid") == "ParagraphPropertiesDialog" &&
        !state->windowId) {
      state->windowId = object.value("id").toVariant().toULongLong();
      QString contractError;
      const auto data = paragraphIndentDialogData(object, &contractError);
      if (!contractError.isEmpty() || !worker->m_document ||
          !lokSupportsJsDialog(worker->m_document.get())) {
        queueFailure(contractError.isEmpty()
                         ? QStringLiteral("Paragraph native dialog control is unavailable")
                         : contractError);
      } else if (state->phase == ParagraphIndentWorkerState::Phase::Mutate &&
                 (!paragraphIndentCataloguesEqual(data, state->expected) ||
                  !paragraphIndentValuesEqual(data, state->expected,
                                              state->tabStopUpdate()))) {
        queueFailure(
            "The native Paragraph values changed before the dialog opened");
      } else {
        state->data = data;
        if (state->phase == ParagraphIndentWorkerState::Phase::Mutate) {
          state->actions = paragraphIndentDialogActions(state->expected,
                                                        state->target);
          if (state->actions.isEmpty()) {
            queueFailure("Paragraph format has no valid native dialog actions");
          } else {
            const auto windowId = state->windowId;
            QTimer::singleShot(
                300, worker, [worker, state, epoch, ticket, intent, windowId] {
              if (worker->m_epoch == epoch && state->ticket == ticket &&
                  state->intent == intent && state->windowId == windowId)
                worker->sendNextParagraphIndentAction();
            });
          }
        } else {
          state->responseSent = true;
          const auto windowId = state->windowId;
          QTimer::singleShot(300, worker,
                             [worker, state, epoch, ticket, intent, windowId] {
            if (worker->m_epoch != epoch || state->ticket != ticket ||
                state->intent != intent || state->windowId != windowId ||
                !worker->m_document)
              return;
            const QByteArray cancel =
                R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
            lokSendDialogEvent(
                worker->m_document.get(), windowId, cancel.constData());
          });
        }
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action") == "update" &&
               object.value("id").toVariant().toULongLong() == state->windowId &&
               epoch == worker->m_epoch && intent && !state->responseSent &&
               state->phase == ParagraphIndentWorkerState::Phase::Mutate &&
               state->actionIndex == state->actions.size() &&
               state->removesTabStop() && !state->tabDeletionConfirmed &&
               paragraphTabDeletionControlMatches(
                   object.value("control").toObject(),
                   state->target.value("tabStops").toMap())) {
      state->tabDeletionConfirmed = true;
      const auto windowId = state->windowId;
      QTimer::singleShot(250, worker, [worker, state, epoch, intent, windowId] {
        if (worker->m_epoch == epoch && state->intent == intent &&
            state->windowId == windowId)
          worker->sendNextParagraphIndentAction();
      });
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   state->windowId) {
      state->dialogClosed = true;
      if (!state->responseSent || state->data.isEmpty()) {
        queueFailure("LibreOffice closed Paragraph before returning indent values");
      } else if (!state->finishQueued) {
        state->finishQueued = true;
        const auto phase = state->phase;
        QTimer::singleShot(250, worker,
                           [worker, state, epoch, ticket, intent, phase] {
          worker->enqueue([worker, state, epoch, ticket, intent, phase] {
            if (worker->m_epoch != epoch || state->ticket != ticket ||
                state->intent != intent)
              return;
            if (phase == ParagraphIndentWorkerState::Phase::Mutate) {
              state->phase = ParagraphIndentWorkerState::Phase::Readback;
              worker->beginParagraphIndentDialog();
            } else {
              worker->finishParagraphIndents();
            }
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               !state->windowId) {
      queueFailure("LibreOffice opened an unexpected dialog for Paragraph indents");
    }
  }
  if (lokIsJsDialog(type) && c->engine->m_tableLayoutState->pending()) {
    const auto event = QJsonDocument::fromJson(QByteArray(payload ? payload : "")).object();
    c->engine->handleTableLayoutDialog(event, c->epoch);
  }
  if (lokIsJsDialog(type) &&
      (c->engine->m_pageColumnsState->ticket ||
       c->engine->m_pageColumnsState->intent)) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    auto *worker = c->engine;
    auto *state = worker->m_pageColumnsState;
    const auto epoch = c->epoch;
    const auto ticket = state->ticket;
    const auto intent = state->intent;
    const auto queueFailure = [worker, state, epoch, ticket, intent](
                                  const QString &error) {
      if (state->finishQueued)
        return;
      state->finishQueued = true;
      QMetaObject::invokeMethod(worker, [worker, state, epoch, ticket, intent,
                                         error] {
        worker->enqueue([worker, state, epoch, ticket, intent, error] {
          if (worker->m_epoch != epoch || state->ticket != ticket ||
              state->intent != intent)
            return;
          worker->cancelPageColumnsDialog();
          worker->finishPageColumns(error);
        });
      });
    };
    if (object.value("jsontype") == "dialog" &&
        object.value("dialogid") == "ColumnDialog" && !state->windowId) {
      state->windowId = object.value("id").toVariant().toULongLong();
      QString contractError;
      const auto data = pageColumnsDialogData(object, &contractError);
      if (!contractError.isEmpty() || !worker->m_document ||
          !lokSupportsJsDialog(worker->m_document.get())) {
        queueFailure(contractError.isEmpty()
                         ? QStringLiteral(
                               "Page columns native dialog control is unavailable")
                         : contractError);
      } else if (state->phase == PageColumnsWorkerState::Phase::Mutate &&
                 !pageColumnsValuesEqual(data, state->expected)) {
        queueFailure(
            "The native Page column values changed before the dialog opened");
      } else {
        state->data = data;
        const auto windowId = state->windowId;
        if (state->phase == PageColumnsWorkerState::Phase::Mutate) {
          const auto action = pageColumnsDialogAction(
              state->target.value("count").toInt());
          if (action.isEmpty()) {
            queueFailure("Page columns have no valid native dialog action");
          } else {
            QTimer::singleShot(
                400, worker,
                [worker, state, epoch, ticket, intent, windowId, action] {
              if (worker->m_epoch != epoch || state->ticket != ticket ||
                  state->intent != intent || state->windowId != windowId ||
                  !worker->m_document)
                return;
              lokSendDialogEvent(
                  worker->m_document.get(), windowId, action.constData());
              QTimer::singleShot(
                  350, worker,
                  [worker, state, epoch, ticket, intent, windowId] {
                if (worker->m_epoch != epoch || state->ticket != ticket ||
                    state->intent != intent || state->windowId != windowId ||
                    !worker->m_document)
                  return;
                state->mutationStarted = true;
                state->responseSent = true;
                const QByteArray accept =
                    R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
                lokSendDialogEvent(
                    worker->m_document.get(), windowId, accept.constData());
              });
            });
          }
        } else {
          state->responseSent = true;
          QTimer::singleShot(
              300, worker,
              [worker, state, epoch, ticket, intent, windowId] {
            if (worker->m_epoch != epoch || state->ticket != ticket ||
                state->intent != intent || state->windowId != windowId ||
                !worker->m_document)
              return;
            const QByteArray cancel =
                R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
            lokSendDialogEvent(
                worker->m_document.get(), windowId, cancel.constData());
          });
        }
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   state->windowId) {
      state->dialogClosed = true;
      if (!state->responseSent || state->data.isEmpty()) {
        queueFailure("LibreOffice closed Page columns before returning values");
      } else if (!state->finishQueued) {
        state->finishQueued = true;
        const auto phase = state->phase;
        QTimer::singleShot(
            250, worker, [worker, state, epoch, ticket, intent, phase] {
          worker->enqueue([worker, state, epoch, ticket, intent, phase] {
            if (worker->m_epoch != epoch || state->ticket != ticket ||
                state->intent != intent)
              return;
            if (phase == PageColumnsWorkerState::Phase::Mutate) {
              state->phase = PageColumnsWorkerState::Phase::Readback;
              worker->beginPageColumnsDialog();
            } else {
              worker->finishPageColumns();
            }
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               !state->windowId) {
      queueFailure("LibreOffice opened an unexpected dialog for Page columns");
    }
  }
  if (lokIsJsDialog(type) &&
      (c->engine->m_characterFormatState->ticket ||
       c->engine->m_characterFormatState->intent)) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    auto *worker = c->engine;
    auto *state = worker->m_characterFormatState;
    const auto epoch = c->epoch;
    const auto ticket = state->ticket;
    const auto intent = state->intent;
    const auto queueFailure = [worker, state, epoch, ticket, intent](
                                  const QString &error) {
      if (state->finishQueued)
        return;
      state->finishQueued = true;
      QMetaObject::invokeMethod(worker, [worker, state, epoch, ticket, intent,
                                         error] {
        worker->enqueue([worker, state, epoch, ticket, intent, error] {
          if (worker->m_epoch != epoch || state->ticket != ticket ||
              state->intent != intent)
            return;
          worker->cancelCharacterFormatDialog();
          worker->finishCharacterFormat(error);
        });
      });
    };
    if (object.value("jsontype") == "dialog" &&
        object.value("dialogid") == "CharacterPropertiesDialog" &&
        !state->windowId) {
      state->windowId = object.value("id").toVariant().toULongLong();
      QString contractError;
      const auto data = characterFormatDialogData(object, &contractError);
      if (!contractError.isEmpty() || !worker->m_document ||
          !lokSupportsJsDialog(worker->m_document.get())) {
        queueFailure(contractError.isEmpty()
                         ? QStringLiteral(
                               "Character native dialog control is unavailable")
                         : contractError);
      } else if (state->phase == CharacterFormatWorkerState::Phase::Mutate &&
                 (!characterFormatCataloguesEqual(data, state->expected) ||
                  !characterFormatValuesEqual(data, state->expected))) {
        queueFailure(
            "The native Character values changed before the dialog opened");
      } else {
        state->data = data;
        if (state->phase == CharacterFormatWorkerState::Phase::Mutate) {
          state->actions = characterFormatDialogActions(state->expected,
                                                        state->target);
          if (state->actions.isEmpty()) {
            queueFailure(
                "Character format has no valid native dialog actions");
          } else {
            const auto windowId = state->windowId;
            QTimer::singleShot(
                300, worker, [worker, state, epoch, ticket, intent, windowId] {
              if (worker->m_epoch == epoch && state->ticket == ticket &&
                  state->intent == intent && state->windowId == windowId)
                worker->sendNextCharacterFormatAction();
            });
          }
        } else {
          state->responseSent = true;
          const auto windowId = state->windowId;
          QTimer::singleShot(
              300, worker, [worker, state, epoch, ticket, intent, windowId] {
            if (worker->m_epoch != epoch || state->ticket != ticket ||
                state->intent != intent || state->windowId != windowId ||
                !worker->m_document)
              return;
            const QByteArray cancel =
                R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
            lokSendDialogEvent(
                worker->m_document.get(), windowId, cancel.constData());
          });
        }
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   state->windowId) {
      state->dialogClosed = true;
      if (!state->responseSent || state->data.isEmpty()) {
        queueFailure(
            "LibreOffice closed Character before completing its native dialog transaction");
      } else if (!state->finishQueued) {
        state->finishQueued = true;
        const auto phase = state->phase;
        QTimer::singleShot(250, worker,
                           [worker, state, epoch, ticket, intent, phase] {
          worker->enqueue([worker, state, epoch, ticket, intent, phase] {
            if (worker->m_epoch != epoch || state->ticket != ticket ||
                state->intent != intent)
              return;
            if (phase == CharacterFormatWorkerState::Phase::Mutate) {
              state->phase = CharacterFormatWorkerState::Phase::Readback;
              worker->beginCharacterFormatDialog();
            } else {
              worker->finishCharacterFormat();
            }
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               !state->windowId) {
      queueFailure(
          "LibreOffice opened an unexpected dialog for Character format");
    }
  }
  if (lokIsJsDialog(type) &&
      (c->engine->m_spellingState->ticket || c->engine->m_spellingState->intent)) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    auto *worker = c->engine;
    const auto epoch = c->epoch;
    const auto ticket = worker->m_spellingState->ticket;
    const auto intent = worker->m_spellingState->intent;
    const auto queueFailure = [worker, epoch, ticket, intent](
                                  const QString &error) {
      if (worker->m_spellingState->finishQueued)
        return;
      worker->m_spellingState->finishQueued = true;
      QMetaObject::invokeMethod(worker, [worker, epoch, ticket, intent, error] {
        worker->enqueue([worker, epoch, ticket, intent, error] {
          if (worker->m_epoch != epoch ||
              worker->m_spellingState->ticket != ticket ||
              worker->m_spellingState->intent != intent)
            return;
          worker->cancelSpellingDialog();
          worker->finishSpellingDialog(error);
        });
      });
    };
    const auto queueClose = [worker, epoch, ticket, intent] {
      QTimer::singleShot(350, worker, [worker, epoch, ticket, intent] {
        worker->enqueue([worker, epoch, ticket, intent] {
          if (worker->m_epoch == epoch &&
              worker->m_spellingState->ticket == ticket &&
              worker->m_spellingState->intent == intent)
            worker->cancelSpellingDialog();
        });
      });
    };
    if (object.value("jsontype") == "dialog" &&
        object.value("dialogid") == "SpellingDialog" &&
        !worker->m_spellingState->windowId) {
      if (object.value("type") != "modelessdialog" ||
          !object.value("id").isDouble()) {
        queueFailure("LibreOffice returned an unsupported Spelling dialog identity");
      } else {
        bool closeResponse = false;
        for (const auto &value : object.value("responses").toArray()) {
          const auto response = value.toObject();
          closeResponse |= response.value("id") == "close" &&
              response.value("response").toInt() == 7;
        }
        const auto change = findDialogControl(object, "change", "pushbutton");
        const auto close = findDialogControl(object, "close", "pushbutton");
        if (!closeResponse || change.isEmpty() || close.isEmpty()) {
          queueFailure("LibreOffice returned an unsupported Spelling action contract");
        } else {
          worker->m_spellingState->windowId =
              object.value("id").toVariant().toULongLong();
          worker->m_spellingState->title = object.value("title").toString().trimmed();
          worker->m_spellingState->changeLabel = nativeDialogLabel(change);
          worker->m_spellingState->closeLabel = nativeDialogLabel(close);
        }
      }
    }
    if (worker->m_spellingState->windowId && object.value("action") == "update") {
      const auto control = object.value("control").toObject();
      const auto id = control.value("id").toString();
      if (id == "languagelb") {
        const auto entries = control.value("entries").toArray();
        if (!entries.isEmpty())
          worker->m_spellingState->language = entries.first().toString().trimmed();
      } else if (id == "suggestionslb") {
        QVariantList suggestions;
        for (const auto &entryValue : control.value("entries").toArray()) {
          const auto entry = entryValue.toObject();
          auto text = entry.value("text").toString().trimmed();
          if (text.isEmpty()) {
            const auto columns = entry.value("columns").toArray();
            if (!columns.isEmpty())
              text = columns.first().toObject().value("text").toString().trimmed();
          }
          if (!text.isEmpty() && text.size() <= 512 &&
              suggestions.size() < 256)
            suggestions.append(text);
        }
        if (!suggestions.isEmpty())
          worker->m_spellingState->suggestions = suggestions;
      } else if (id == "errorsentence") {
        const auto image = control.value("image").toString();
        if (image.startsWith("data:image/png;base64,") &&
            image.size() <= 4 * 1024 * 1024)
          worker->m_spellingState->errorImage = image;
      }
    }
    if (worker->spellingDialogReady() && !worker->m_spellingState->responseSent) {
      const auto identity = spellingIdentity(
          worker->m_spellingState->language, worker->m_spellingState->suggestions,
          worker->m_spellingState->errorImage);
      worker->m_spellingState->data = {
          {"title", worker->m_spellingState->title},
          {"language", worker->m_spellingState->language},
          {"suggestions", worker->m_spellingState->suggestions},
          {"errorImage", worker->m_spellingState->errorImage},
          {"identity", identity},
          {"changeLabel", worker->m_spellingState->changeLabel},
          {"closeLabel", worker->m_spellingState->closeLabel}};
      worker->m_spellingState->responseSent = true;
      if (ticket) {
        queueClose();
      } else if (identity != worker->m_spellingState->expectedIdentity ||
                 worker->m_spellingState->expectedSuggestionIndex < 0 ||
                 worker->m_spellingState->expectedSuggestionIndex >=
                     worker->m_spellingState->suggestions.size() ||
                 worker->m_spellingState->suggestions
                         .value(worker->m_spellingState->expectedSuggestionIndex)
                         .toString() !=
                     worker->m_spellingState->expectedSuggestion) {
        worker->m_spellingState->responseSent = false;
        queueFailure(
            "The native spelling suggestion changed before correction");
      } else {
        const auto windowId = worker->m_spellingState->windowId;
        QMetaObject::invokeMethod(worker,
            [worker, epoch, intent, windowId] {
          worker->enqueue([worker, epoch, intent, windowId] {
            if (worker->m_epoch != epoch ||
                worker->m_spellingState->intent != intent ||
                worker->m_spellingState->windowId != windowId || !worker->m_document)
              return;
            if (worker->m_spellingState->expectedSuggestionIndex > 0) {
              // LibreOffice 25.8.3.2 vcl/jsdialog/executor.cxx defines
              // treeview "select" data as the absolute row index.
              const auto select = QJsonDocument(QJsonObject{
                  {"id", QStringLiteral("suggestionslb")},
                  {"type", QStringLiteral("treeview")},
                  {"cmd", QStringLiteral("select")},
                  {"data", QString::number(
                               worker->m_spellingState->expectedSuggestionIndex)}})
                                      .toJson(QJsonDocument::Compact);
              lokSendDialogEvent(
                  worker->m_document.get(), windowId, select.constData());
            }
            const QByteArray change =
                R"({"id":"change","type":"pushbutton","cmd":"click","data":""})";
            worker->m_spellingState->mutationStarted = true;
            lokSendDialogEvent(
                worker->m_document.get(), windowId, change.constData());
          });
        });
      }
    } else if (intent && worker->m_spellingState->mutationStarted &&
               object.value("type") == "messagebox" &&
               object.value("id").isDouble()) {
      int response = 0;
      QString responseId;
      for (const auto &value : object.value("responses").toArray()) {
        const auto item = value.toObject();
        if (item.value("id") == "ok" && item.value("response").isDouble()) {
          responseId = QStringLiteral("ok");
          response = item.value("response").toInt();
        }
      }
      if (responseId.isEmpty()) {
        queueFailure("LibreOffice returned an unsupported Spelling completion dialog");
      } else {
        const auto messageWindow =
            object.value("id").toVariant().toULongLong();
        const auto answer = QJsonDocument(QJsonObject{
            {"id", responseId}, {"type", "responsebutton"},
            {"cmd", "click"}, {"data", QString::number(response)}})
                                .toJson(QJsonDocument::Compact);
        lokSendDialogEvent(
            worker->m_document.get(), messageWindow, answer.constData());
        queueClose();
      }
    } else if (intent && worker->m_spellingState->mutationStarted &&
               worker->m_spellingState->responseSent &&
               object.value("action") == "update" &&
               worker->spellingDialogReady() &&
               spellingIdentity(worker->m_spellingState->language,
                                worker->m_spellingState->suggestions,
                                worker->m_spellingState->errorImage) !=
                   worker->m_spellingState->expectedIdentity) {
      // One bounded correction is complete. Leave any subsequent error for a
      // fresh snapshot so stale UI cannot act on a changed native sentence.
      queueClose();
    }
    if (object.value("jsontype") == "dialog" &&
        object.value("action") == "close" &&
        object.value("id").toVariant().toULongLong() ==
            worker->m_spellingState->windowId) {
      worker->m_spellingState->dialogClosed = true;
      if (!worker->m_spellingState->finishQueued) {
        worker->m_spellingState->finishQueued = true;
        QTimer::singleShot(500, worker, [worker, epoch, ticket, intent] {
          worker->enqueue([worker, epoch, ticket, intent] {
            if (worker->m_epoch == epoch &&
                worker->m_spellingState->ticket == ticket &&
                worker->m_spellingState->intent == intent)
              worker->finishSpellingDialog();
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               !worker->m_spellingState->windowId &&
               object.value("type") != "messagebox") {
      queueFailure("LibreOffice opened an unexpected dialog for Spelling");
    }
  }
  if (lokIsJsDialog(type) &&
      (c->engine->m_thesaurusState->ticket ||
       c->engine->m_thesaurusState->intent)) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    auto *worker = c->engine;
    auto *state = worker->m_thesaurusState;
    const auto epoch = c->epoch;
    const auto ticket = state->ticket;
    const auto intent = state->intent;
    const auto queueFailure = [worker, state, epoch, ticket, intent](
                                  const QString &error) {
      if (state->finishQueued)
        return;
      state->finishQueued = true;
      QMetaObject::invokeMethod(worker, [worker, state, epoch, ticket, intent,
                                         error] {
        worker->enqueue([worker, state, epoch, ticket, intent, error] {
          if (worker->m_epoch != epoch || state->ticket != ticket ||
              state->intent != intent)
            return;
          worker->cancelThesaurusDialog();
          worker->finishThesaurusDialog(error);
        });
      });
    };
    if (object.value("jsontype") == "dialog" &&
        object.value("dialogid") == "ThesaurusDialog" &&
        !state->windowId) {
      state->windowId = object.value("id").toVariant().toULongLong();
      QString contractError;
      const auto data = thesaurusDialogData(object, &contractError);
      if (!contractError.isEmpty() || !worker->m_document ||
          !lokSupportsJsDialog(worker->m_document.get())) {
        queueFailure(contractError.isEmpty()
                         ? QStringLiteral("Thesaurus native dialog control is unavailable")
                         : contractError);
      } else {
        state->data = data;
        state->responseSent = true;
        const auto windowId = state->windowId;
        if (ticket) {
          QTimer::singleShot(300, worker,
                             [worker, state, epoch, ticket, intent, windowId] {
            worker->enqueue([worker, state, epoch, ticket, intent, windowId] {
              if (worker->m_epoch == epoch && state->ticket == ticket &&
                  state->intent == intent && state->windowId == windowId)
                worker->cancelThesaurusDialog();
            });
          });
        } else {
          bool expectedCandidate = false;
          for (const auto &value : data.value("candidates").toList()) {
            const auto candidate = value.toMap();
            expectedCandidate |=
                candidate.value("nativeRow").toInt() ==
                    state->expectedNativeRow &&
                candidate.value("text").toString() ==
                    state->expectedAlternative;
          }
          if (data.value("identity").toByteArray() !=
                  state->expectedIdentity ||
              !expectedCandidate) {
            state->responseSent = false;
            queueFailure(
                "The native Thesaurus alternative changed before replacement");
          } else {
            QMetaObject::invokeMethod(worker,
                [worker, state, epoch, intent, windowId] {
              worker->enqueue([worker, state, epoch, intent, windowId] {
                if (worker->m_epoch != epoch || state->intent != intent ||
                    state->windowId != windowId || !worker->m_document)
                  return;
                const auto select = QJsonDocument(QJsonObject{
                    {"id", QStringLiteral("alternatives")},
                    {"type", QStringLiteral("treeview")},
                    {"cmd", QStringLiteral("select")},
                    {"data", QString::number(state->expectedNativeRow)}})
                                        .toJson(QJsonDocument::Compact);
                lokSendDialogEvent(
                    worker->m_document.get(), windowId, select.constData());
                const QByteArray replace =
                    R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
                state->mutationStarted = true;
                lokSendDialogEvent(
                    worker->m_document.get(), windowId, replace.constData());
              });
            });
          }
        }
      }
    }
    if (object.value("jsontype") == "dialog" &&
        object.value("action") == "close" &&
        object.value("id").toVariant().toULongLong() == state->windowId) {
      state->dialogClosed = true;
      if (!state->finishQueued) {
        state->finishQueued = true;
        QTimer::singleShot(400, worker, [worker, state, epoch, ticket, intent] {
          worker->enqueue([worker, state, epoch, ticket, intent] {
            if (worker->m_epoch == epoch && state->ticket == ticket &&
                state->intent == intent)
              worker->finishThesaurusDialog();
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               !state->windowId) {
      queueFailure("LibreOffice opened an unexpected dialog for Thesaurus");
    }
  }
  // Invalidate only. Read the current view outside the callback and
  // coalesce changes while the modeless consumer is actually open.
  if (type == LOK_CALLBACK_TEXT_SELECTION || type == LOK_CALLBACK_A11Y_FOCUS_CHANGED ||
      type == LOK_CALLBACK_COMMENT || type == LOK_CALLBACK_UNO_COMMAND_RESULT)
    c->engine->scheduleCountSnapshot();
  if (lokIsJsDialog(type) && c->engine->m_wordCount->ticket)
    c->engine->receiveWordCountDialog(QByteArray(payload ? payload : ""));
  if (lokIsJsDialog(type) && c->engine->m_sortIntent) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    auto *worker = c->engine;
    const auto epoch = c->epoch;
    const auto intent = worker->m_sortIntent;
    const auto queueFailure = [worker, epoch, intent](const QString &error) {
      if (worker->m_sortFinishQueued)
        return;
      worker->m_sortFinishQueued = true;
      QMetaObject::invokeMethod(worker, [worker, epoch, intent, error] {
        worker->enqueue([worker, epoch, intent, error] {
          if (worker->m_epoch != epoch || worker->m_sortIntent != intent)
            return;
          worker->cancelSortDialog();
          worker->finishSortSelection(error);
        });
      });
    };
    if (object.value("jsontype") == "dialog" &&
        object.value("dialogid") == "SortDialog" &&
        !worker->m_sortWindowId) {
      if (!sortDialogContractValid(object, worker->m_sortMode) ||
          !worker->m_document ||
          !lokSupportsJsDialog(worker->m_document.get())) {
        worker->m_sortWindowId =
            object.value("id").toVariant().toULongLong();
        queueFailure(
            "LibreOffice returned an unsupported Sort dialog contract");
      } else {
        worker->m_sortWindowId =
            object.value("id").toVariant().toULongLong();
        if (!worker->m_sortDescending) {
          worker->m_sortDirectionObserved = true;
          worker->m_sortResponseSent = true;
          const auto windowId = worker->m_sortWindowId;
          QMetaObject::invokeMethod(worker,
              [worker, epoch, intent, windowId] {
            worker->enqueue([worker, epoch, intent, windowId] {
              if (worker->m_epoch != epoch ||
                  worker->m_sortIntent != intent ||
                  worker->m_sortWindowId != windowId || !worker->m_document)
                return;
              const QByteArray ok =
                  R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
              lokSendDialogEvent(
                  worker->m_document.get(), windowId, ok.constData());
            });
          });
        } else {
          worker->m_sortConfigurationSent = true;
          const auto windowId = worker->m_sortWindowId;
          QMetaObject::invokeMethod(worker,
              [worker, epoch, intent, windowId] {
            worker->enqueue([worker, epoch, intent, windowId] {
              if (worker->m_epoch != epoch ||
                  worker->m_sortIntent != intent ||
                  worker->m_sortWindowId != windowId || !worker->m_document)
                return;
              const QByteArray change =
                  R"({"id":"down1","type":"radiobutton","cmd":"change","data":"true"})";
              lokSendDialogEvent(
                  worker->m_document.get(), windowId, change.constData());
            });
          });
        }
      }
    } else if (worker->m_sortDescending &&
               worker->m_sortConfigurationSent &&
               !worker->m_sortResponseSent &&
               object.value("action") == "update") {
      const auto control = object.value("control").toObject();
      if (control.value("id") == "down1" &&
          control.value("type") == "radiobutton" &&
          control.value("checked") == true) {
        worker->m_sortDirectionObserved = true;
        worker->m_sortResponseSent = true;
        const auto windowId = worker->m_sortWindowId;
        QMetaObject::invokeMethod(worker,
            [worker, epoch, intent, windowId] {
          worker->enqueue([worker, epoch, intent, windowId] {
            if (worker->m_epoch != epoch || worker->m_sortIntent != intent ||
                worker->m_sortWindowId != windowId || !worker->m_document)
              return;
            const QByteArray ok =
                R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
            lokSendDialogEvent(
                worker->m_document.get(), windowId, ok.constData());
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   worker->m_sortWindowId) {
      worker->m_sortDialogClosed = true;
      if (!worker->m_sortResponseSent ||
          !worker->m_sortDirectionObserved) {
        queueFailure(
            "LibreOffice closed Sort before confirming the requested direction");
      } else if (!worker->m_sortFinishQueued) {
        worker->m_sortFinishQueued = true;
        QTimer::singleShot(500, worker, [worker, epoch, intent] {
          worker->enqueue([worker, epoch, intent] {
            if (worker->m_epoch == epoch && worker->m_sortIntent == intent)
              worker->finishSortSelection();
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               !worker->m_sortWindowId) {
      queueFailure("LibreOffice opened an unexpected dialog for Sort");
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT && c->engine->m_sectionState->intent &&
      !c->engine->m_sectionState->receiptPending) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:InsertSection") {
      c->engine->m_sectionState->receiptPending = true;
      c->engine->m_sectionState->receiptSuccess = result.value("success") == true;
      const auto nativeResult = result.value("result").toObject();
      c->engine->m_sectionState->actualName =
          nativeResult.value("type") == "string"
              ? nativeResult.value("value").toString()
              : QString();
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_sectionState->intent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_sectionState->intent == intent)
                worker->finishSectionInsertion();
            });
          });
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT && c->engine->m_hyperlinkState->intent &&
      !c->engine->m_hyperlinkState->receiptPending) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:SetHyperlink") {
      if (!result.value("success").isBool()) {
        const auto epoch = c->epoch;
        const auto intent = c->engine->m_hyperlinkState->intent;
        const auto generation = c->engine->m_hyperlinkState->contextGeneration;
        const auto text = c->engine->m_hyperlinkState->text;
        const auto url = c->engine->m_hyperlinkState->url;
        c->engine->m_hyperlinkState->reset();
        emit c->engine->hyperlinkInsertionResult(
            epoch, intent, generation, text, url, false,
            "LibreOffice returned a malformed hyperlink receipt; unsaved state remains protected");
      } else {
        c->engine->m_hyperlinkState->receiptPending = true;
        QMetaObject::invokeMethod(c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_hyperlinkState->intent] {
          worker->enqueue([worker, epoch, intent] {
            if (worker->m_epoch == epoch &&
                worker->m_hyperlinkState->matches(intent))
              worker->finishHyperlinkInsertion();
          });
        });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_listActionIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        c->engine->m_listActionCommand) {
      if (!result.value("success").isBool()) {
        c->engine->finishListAction(
            "LibreOffice returned a malformed list-action receipt; unsaved state remains protected");
      } else {
        // These Writer Sfx requests report success=false even when history and
        // ODF prove a real mutation. Judge the bounded result after callbacks
        // and history state have settled on the worker queue.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_listActionIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_listActionIntent == intent)
                  worker->finishListAction();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_listStructureState->pending() &&
      !c->engine->m_listStructureState->receiptObserved) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        c->engine->m_listStructureState->uno) {
      if (!result.value("success").isBool() ||
          !result.value("wasModified").isBool()) {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_listStructureState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_listStructureState->intent == intent)
                  worker->finishListStructure(
                      "LibreOffice returned a malformed list-structure receipt; unsaved state remains protected");
              });
            });
      } else {
        c->engine->m_listStructureState->receiptObserved = true;
        c->engine->m_listStructureState->receiptWasModified =
            result.value("wasModified").toBool();
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_listStructureState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_listStructureState->intent == intent)
                  worker->finishListStructure();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_paragraphStyleIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:StyleUpdateByExample") {
      if (!result.value("success").isBool()) {
        c->engine->finishParagraphStyleUpdate(
            "LibreOffice returned a malformed paragraph-style receipt; unsaved state remains protected");
      } else {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_paragraphStyleIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_paragraphStyleIntent == intent)
                  worker->finishParagraphStyleUpdate();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_paragraphStyleCreationIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:StyleNewByExample") {
      if (!result.value("success").isBool()) {
        c->engine->finishParagraphStyleCreation(
            "LibreOffice returned a malformed paragraph-style creation receipt; unsaved state remains protected");
      } else {
        // Writer 25.8.3.2 reports success=false even when native history and
        // the live catalogue prove that the style was created.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_paragraphStyleCreationIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_paragraphStyleCreationIntent == intent)
                  worker->finishParagraphStyleCreation();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_paragraphStyleDeletionIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:DeleteStyle") {
      if (!result.value("success").isBool()) {
        c->engine->finishParagraphStyleDeletion(
            "LibreOffice returned a malformed paragraph-style deletion receipt; unsaved state remains protected");
      } else {
        // Writer can report success=false for Sfx style mutations. The live
        // catalogue and exact history boundary are authoritative here.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_paragraphStyleDeletionIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_paragraphStyleDeletionIntent == intent)
                  worker->finishParagraphStyleDeletion();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_languageIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:LanguageStatus") {
      if (!result.value("success").isBool()) {
        c->engine->finishLanguageSelection(
            "LibreOffice returned a malformed language-selection receipt; unsaved state remains protected");
      } else {
        // Writer 25.8.3.2 reports success=false for a real LanguageStatus
        // mutation. Let native state/history settle before judging it.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_languageIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_languageIntent == intent)
                  worker->finishLanguageSelection();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_splitCellIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:SplitCell") {
      if (!result.value("success").isBool()) {
        c->engine->finishSplitTableCell(
            "LibreOffice returned a malformed Split Cells receipt; unsaved state remains protected");
      } else {
        // Writer 25.8 reports success=false for a verified split. Let native
        // history and callbacks settle before judging the typed mutation.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_splitCellIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_splitCellIntent == intent)
                  worker->finishSplitTableCell();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableSplitState->intent &&
      !c->engine->m_tableSplitState->receiptObserved) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:SplitTable") {
      if (!result.value("success").isBool() ||
          !result.value("wasModified").isBool()) {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableSplitState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableSplitState->intent == intent)
                  worker->finishSplitTable(
                      "LibreOffice returned a malformed Split Table receipt; unsaved state remains protected");
              });
            });
      } else {
        // Writer 25.8 reports success=false/wasModified=true for a verified
        // split. Use this receipt as the sequencing boundary and judge the
        // mutation by native history and table context generation.
        c->engine->m_tableSplitState->receiptObserved = true;
        c->engine->m_tableSplitState->receiptWasModified =
            result.value("wasModified").toBool();
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableSplitState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableSplitState->intent == intent)
                  worker->finishSplitTable();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableDistributeRowsState->intent &&
      !c->engine->m_tableDistributeRowsState->receiptObserved) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:DistributeRows") {
      if (!result.value("success").isBool() ||
          !result.value("wasModified").isBool()) {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableDistributeRowsState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableDistributeRowsState->intent == intent)
                  worker->finishTableDistributeRows(
                      "LibreOffice returned a malformed Distribute Rows Evenly receipt; unsaved state remains protected");
              });
            });
      } else {
        // Writer 25.8.3.2 .uno:DistributeRows has FastCall=TRUE and emits
        // pre-command wasModified. Use this receipt as the sequencing boundary
        // and resolve by native history and table invariants.
        c->engine->m_tableDistributeRowsState->receiptObserved = true;
        c->engine->m_tableDistributeRowsState->receiptSuccess =
            result.value("success").toBool();
        c->engine->m_tableDistributeRowsState->receiptWasModified =
            result.value("wasModified").toBool();
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableDistributeRowsState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableDistributeRowsState->intent == intent)
                  worker->finishTableDistributeRows();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableBorderIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:SetBorderStyle") {
      if (!result.value("success").isBool()) {
        c->engine->finishTableBorder(
            "LibreOffice returned a malformed Table Borders receipt; unsaved state remains protected");
      } else {
        // Writer 25.8 reports success=false for verified border mutations.
        // Native history is the authoritative bounded completion signal.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableBorderIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableBorderIntent == intent)
                  worker->finishTableBorder();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableCellBackgroundIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:TableCellBackgroundColor") {
      if (!result.value("success").isBool()) {
        c->engine->finishTableCellBackground(
            "LibreOffice returned a malformed Cell Background receipt; unsaved state remains protected");
      } else {
        // Writer 25.8 reports success=false for this verified mutation too.
        // Native history remains the bounded completion signal.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableCellBackgroundIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableCellBackgroundIntent == intent)
                  worker->finishTableCellBackground();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableCellVerticalAlignmentIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        tableCellVerticalAlignmentUno(
            c->engine->m_tableCellVerticalAlignment)) {
      if (!result.value("success").isBool()) {
        c->engine->finishTableCellVerticalAlignment(
            "LibreOffice returned a malformed cell vertical-alignment receipt; unsaved state remains protected");
      } else {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableCellVerticalAlignmentIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableCellVerticalAlignmentIntent == intent)
                  worker->finishTableCellVerticalAlignment();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_imageWrapIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        c->engine->m_imageWrapCommand) {
      if (!result.value("success").isBool()) {
        c->engine->finishImageWrap(
            "LibreOffice returned a malformed image-wrap receipt; unsaved state remains protected");
      } else {
        // Writer's SfxVoidItem wrap slots report success=false for verified
        // mutations. Native history, not that boolean, is the bounded result.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->engine->m_imageWrapEpoch,
             intent = c->engine->m_imageWrapIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_imageWrapEpoch == epoch &&
                    worker->m_imageWrapIntent == intent)
                  worker->finishImageWrap();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_imageAnchorIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        c->engine->m_imageAnchorCommand) {
      if (!result.value("success").isBool()) {
        c->engine->finishImageAnchor(
            "LibreOffice returned a malformed image-anchor receipt; unsaved state remains protected");
      } else {
        // These Writer SfxVoidItem slots report success=false for verified
        // mutations. Native history is the bounded completion signal.
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->engine->m_imageAnchorEpoch,
             intent = c->engine->m_imageAnchorIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_imageAnchorEpoch == epoch &&
                    worker->m_imageAnchorIntent == intent)
                  worker->finishImageAnchor();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_imageArrangeState->pending()) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        c->engine->m_imageArrangeState->uno) {
      if (!result.value("success").isBool() || !result.contains("result")) {
        c->engine->finishImageArrange(
            "LibreOffice returned a malformed image-arrange receipt; unsaved state remains protected");
      } else {
        // Writer 25.8.3.2 SfxVoidItem Arrange slots always emit
        // success=false, result={"type":"void"}; historyCount + graphicId
        // determine applied vs unchanged.
        c->engine->m_imageArrangeState->receiptObserved = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->engine->m_imageArrangeState->epoch,
             intent = c->engine->m_imageArrangeState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_imageArrangeState->epoch == epoch &&
                    worker->m_imageArrangeState->intent == intent)
                  worker->finishImageArrange();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_imageAlignState->pending()) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        c->engine->m_imageAlignState->uno) {
      if (!result.value("success").isBool() || !result.contains("result")) {
        c->engine->finishImageAlign(
            "LibreOffice returned a malformed image-align receipt; unsaved state remains protected");
      } else {
        // Writer 25.8.3.2 SfxVoidItem Align slots always emit
        // success=false, result={"type":"void"}; historyCount + graphicId
        // determine applied vs unchanged.
        c->engine->m_imageAlignState->receiptObserved = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->engine->m_imageAlignState->epoch,
             intent = c->engine->m_imageAlignState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_imageAlignState->epoch == epoch &&
                    worker->m_imageAlignState->intent == intent)
                  worker->finishImageAlign();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      (c->engine->m_insertGraphicSnapshot || c->engine->m_imageReplacementIntent)) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:InsertGraphic") {
      c->engine->m_insertGraphicSnapshot.reset();
      if (c->engine->m_imageReplacementIntent && !result.value("success").isBool()) {
        c->engine->finishImageReplacement(
            "LibreOffice returned a malformed image-replacement receipt; unsaved state remains protected");
      } else if (c->engine->m_imageReplacementIntent) {
        c->engine->m_imageReplacementReceipt = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine,
             epoch = c->engine->m_imageReplacementEpoch,
             intent = c->engine->m_imageReplacementIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_imageReplacementEpoch == epoch &&
                    worker->m_imageReplacementIntent == intent)
                  worker->finishImageReplacement();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_textCaseIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName").toString() ==
        c->engine->m_textCaseCommand) {
      if (!result.value("success").isBool())
        c->engine->finishTextCase(
            "LibreOffice returned a malformed text-case receipt; unsaved state remains protected");
      else if (!result.value("success").toBool())
        c->engine->finishTextCase(
            "LibreOffice rejected text-case conversion");
      else
        c->engine->finishTextCase();
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_specialCharacterIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:InsertSymbol") {
      if (!result.value("success").isBool()) {
        c->engine->finishSpecialCharacter(
            "LibreOffice returned a malformed special-character receipt; unsaved state remains protected");
      } else if (!c->engine->m_specialCharacterFinishQueued) {
        // Writer 25.8.3.2 can report success=false/wasModified=false after a
        // real InsertSymbol mutation. Judge the bounded result from native
        // paragraph and history evidence after the callback unwinds.
        c->engine->m_specialCharacterFinishQueued = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_specialCharacterIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_specialCharacterIntent == intent)
                  worker->finishSpecialCharacter();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_insertDocumentIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:InsertDoc") {
      if (!result.value("success").isBool()) {
        c->engine->finishDocumentInsertion("malformed-receipt");
      } else if (!result.value("success").toBool()) {
        c->engine->finishDocumentInsertion("native-rejected");
      } else if (!c->engine->m_insertDocumentFinishQueued) {
        c->engine->m_insertDocumentFinishQueued = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_insertDocumentIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_insertDocumentIntent == intent)
                  worker->finishDocumentInsertion();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_formulaObjectIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:InsertObjectStarMath") {
      if (!result.value("success").isBool()) {
        c->engine->finishFormulaObject(
            "LibreOffice returned a malformed Formula Object receipt; unsaved state remains protected");
      } else if (!c->engine->m_formulaObjectFinishQueued) {
        // Writer 25.8.3.2 reports success=false/wasModified=false even when
        // it creates the embedded Math object. Confirm only from the Writer
        // undo history after the callback has unwound.
        c->engine->m_formulaObjectFinishQueued = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_formulaObjectIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_formulaObjectIntent == intent)
                  worker->finishFormulaObject();
              });
            });
      }
    }
  }
  if (lokIsJsDialog(type) &&
      c->engine->m_tableOfContentsIntent) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (object.value("dialogid") == "TocDialog" &&
        object.value("jsontype") == "dialog" &&
        !c->engine->m_tableOfContentsResponseSent) {
      const auto windowId = object.value("id").toVariant().toULongLong();
      bool okResponse = false, cancelResponse = false;
      for (const auto value : object.value("responses").toArray()) {
        const auto response = value.toObject();
        if (response.value("id") == "ok" &&
            response.value("response").toInt() == 1)
          okResponse = true;
        if (response.value("id") == "cancel" &&
            response.value("response").toInt() == 0)
          cancelResponse = true;
      }
      if (!windowId || !okResponse || !cancelResponse ||
          !c->engine->m_document ||
          !lokSupportsJsDialog(c->engine->m_document.get())) {
        if (!c->engine->m_tableOfContentsFinishQueued) {
          c->engine->m_tableOfContentsWindowId = windowId;
          c->engine->m_tableOfContentsFinishQueued = true;
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               intent = c->engine->m_tableOfContentsIntent] {
                worker->enqueue([worker, epoch, intent] {
                  if (worker->m_epoch != epoch ||
                      worker->m_tableOfContentsIntent != intent)
                    return;
                  worker->cancelTableOfContentsDialog();
                  worker->finishTableOfContents(
                      "LibreOffice returned an unsupported table-of-contents dialog contract");
                });
              });
        }
      } else {
        c->engine->m_tableOfContentsWindowId = windowId;
        // Mark before queueing: the pinned dialog emits more than one complete
        // payload while initializing. Exactly one response may be sent.
        c->engine->m_tableOfContentsResponseSent = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableOfContentsIntent, windowId] {
              worker->enqueue([worker, epoch, intent, windowId] {
                if (worker->m_epoch != epoch ||
                    worker->m_tableOfContentsIntent != intent ||
                    worker->m_tableOfContentsWindowId != windowId ||
                    !worker->m_document)
                  return;
                const QByteArray arguments =
                    R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    arguments.constData());
              });
            });
      }
    } else if (!c->engine->m_tableOfContentsFinishQueued &&
               object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   c->engine->m_tableOfContentsWindowId &&
               c->engine->m_tableOfContentsResponseSent) {
      c->engine->m_tableOfContentsDialogClosed = true;
      c->engine->m_tableOfContentsFinishQueued = true;
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_tableOfContentsIntent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_tableOfContentsIntent == intent)
                worker->finishTableOfContents();
            });
          });
    }
  }
  if (lokIsJsDialog(type) &&
      c->engine->m_indexEntryState->intent) {
    auto *worker = c->engine;
    auto *state = worker->m_indexEntryState.get();
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    const auto epoch = c->epoch;
    const auto intent = state->intent;
    const auto fail = [worker, epoch, intent](const QString &message) {
      QMetaObject::invokeMethod(worker, [worker, epoch, intent, message] {
        worker->enqueue([worker, epoch, intent, message] {
          if (worker->m_epoch == epoch &&
              worker->m_indexEntryState->intent == intent)
            worker->finishIndexEntry(message);
        });
      });
    };
    if (object.value("dialogid") == "IndexEntryDialog-insert" &&
        object.value("jsontype") == "dialog" &&
        object.value("action").toString().isEmpty() && !state->insertSent) {
      const auto windowId = object.value("id").toVariant().toULongLong();
      const auto entry = findDialogControl(object, "entryed", "edit");
      const auto type = findDialogControl(object, "typecb", "listbox");
      const auto insert = findDialogControl(object, "insert", "pushbutton");
      const auto close = findDialogControl(object, "close", "pushbutton");
      const bool contract = windowId && worker->m_document &&
          lokSupportsJsDialog(worker->m_document.get()) &&
          entry.value("enabled") == true &&
          entry.value("text").toString() == state->selectedText &&
          type.value("enabled") == true &&
          type.value("selectedEntries").toArray() == QJsonArray{"1"} &&
          insert.value("enabled") == true && close.value("enabled") == true;
      if (!contract) {
        state->windowId = windowId;
        fail("LibreOffice returned an unsupported Index Entry dialog contract");
      } else {
        state->windowId = windowId;
        state->insertSent = true;
        QMetaObject::invokeMethod(worker, [worker, epoch, intent, windowId] {
          worker->enqueue([worker, epoch, intent, windowId] {
            auto *state = worker->m_indexEntryState.get();
            if (worker->m_epoch != epoch || state->intent != intent ||
                state->windowId != windowId || !worker->m_document)
              return;
            const QByteArray click =
                R"({"id":"insert","type":"pushbutton","cmd":"click","data":""})";
            lokSendDialogEvent(
                worker->m_document.get(), windowId, click.constData());
            QTimer::singleShot(500, worker, [worker, epoch, intent] {
              worker->enqueue([worker, epoch, intent] {
                auto *state = worker->m_indexEntryState.get();
                if (worker->m_epoch != epoch || state->intent != intent ||
                    !worker->m_document)
                  return;
                if (worker->historyCount(false) != state->undoBefore + 1 ||
                    worker->historyCount(true) != 0) {
                  worker->finishIndexEntry(
                      "LibreOffice did not confirm Index Entry insertion; unsaved state remains protected");
                  return;
                }
                state->closeSent = true;
                worker->m_document->pClass->postUnoCommand(
                    worker->m_document.get(), ".uno:InsertIndexesEntry",
                    nullptr, true);
              });
            });
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   state->windowId) {
      state->dialogClosed = true;
      if (!state->finishQueued) {
        state->finishQueued = true;
        QTimer::singleShot(250, worker, [worker, epoch, intent] {
          worker->enqueue([worker, epoch, intent] {
            if (worker->m_epoch == epoch &&
                worker->m_indexEntryState->intent == intent)
              worker->finishIndexEntry();
          });
        });
      }
    } else if (object.value("jsontype") == "dialog" &&
               object.value("action").toString().isEmpty() &&
               object.value("dialogid") != "IndexEntryDialog-insert" &&
               !state->finishQueued) {
      fail("LibreOffice opened an unexpected dialog for Index Entry insertion");
    }
  }
  if (lokIsJsDialog(type) && c->engine->m_tableCaptionIntent) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (object.value("dialogid") == "InsertCaptionDialog" &&
        object.value("jsontype") == "dialog" &&
        !c->engine->m_tableCaptionResponseSent) {
      const auto windowId = object.value("id").toVariant().toULongLong();
      bool okResponse = false, cancelResponse = false;
      for (const auto value : object.value("responses").toArray()) {
        const auto response = value.toObject();
        okResponse |= response.value("id") == "ok" &&
            response.value("response").toInt() == 1;
        cancelResponse |= response.value("id") == "cancel" &&
            response.value("response").toInt() == 0;
      }
      const auto caption = findDialogControl(object, "caption_edit", "edit");
      const auto category = findDialogControl(object, "category", "combobox");
      const auto numbering = findDialogControl(object, "numbering", "listbox");
      const auto position = findDialogControl(object, "position", "listbox");
      const bool imageTarget = c->engine->m_tableCaptionImageTarget;
      const bool contract = windowId && okResponse && cancelResponse &&
          caption.value("enabled") == true &&
          category.value("enabled") == true &&
          category.value("text") == (imageTarget ? "Figure" : "Table") &&
          category.value("selectedEntries").toArray() ==
              QJsonArray{imageTarget ? "5" : "2"} &&
          numbering.value("enabled") == true &&
          numbering.value("selectedEntries").toArray() == QJsonArray{"6"} &&
          position.value("enabled") == true &&
          position.value("selectedEntries").toArray() ==
              QJsonArray{imageTarget ? "1" : "0"} &&
          c->engine->m_document &&
          lokSupportsJsDialog(c->engine->m_document.get());
      if (!contract) {
        if (!c->engine->m_tableCaptionFinishQueued) {
          c->engine->m_tableCaptionWindowId = windowId;
          c->engine->m_tableCaptionFinishQueued = true;
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               intent = c->engine->m_tableCaptionIntent] {
                worker->enqueue([worker, epoch, intent] {
                  if (worker->m_epoch != epoch ||
                      worker->m_tableCaptionIntent != intent)
                    return;
                  worker->cancelTableCaptionDialog();
                  worker->finishTableCaption(worker->m_tableCaptionImageTarget
                      ? "LibreOffice returned an unsupported image-caption dialog contract"
                      : "LibreOffice returned an unsupported table-caption dialog contract");
                });
              });
        }
      } else {
        c->engine->m_tableCaptionWindowId = windowId;
        c->engine->m_tableCaptionResponseSent = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableCaptionIntent, windowId] {
              worker->enqueue([worker, epoch, intent, windowId] {
                if (worker->m_epoch != epoch ||
                    worker->m_tableCaptionIntent != intent ||
                    worker->m_tableCaptionWindowId != windowId ||
                    !worker->m_document)
                  return;
                const QByteArray captionArguments =
                    QJsonDocument(QJsonObject{
                        {"id", "caption_edit"}, {"type", "edit"},
                        {"cmd", "change"},
                        {"data", worker->m_tableCaptionText}})
                        .toJson(QJsonDocument::Compact);
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    captionArguments.constData());
                const QByteArray okArguments =
                    R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    okArguments.constData());
              });
            });
      }
    } else if (!c->engine->m_tableCaptionFinishQueued &&
               object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   c->engine->m_tableCaptionWindowId &&
               c->engine->m_tableCaptionResponseSent) {
      c->engine->m_tableCaptionDialogClosed = true;
      c->engine->m_tableCaptionFinishQueued = true;
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_tableCaptionIntent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_tableCaptionIntent == intent)
                worker->finishTableCaption();
            });
          });
    }
  }
  if (lokIsJsDialog(type) &&
      c->engine->m_tableOfContentsEditIntent) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (object.value("dialogid") == "TocDialog" &&
        object.value("jsontype") == "dialog" &&
        !c->engine->m_tableOfContentsEditResponseSent) {
      const auto windowId = object.value("id").toVariant().toULongLong();
      bool okResponse = false, cancelResponse = false;
      for (const auto value : object.value("responses").toArray()) {
        const auto response = value.toObject();
        if (response.value("id") == "ok" &&
            response.value("response").toInt() == 1)
          okResponse = true;
        if (response.value("id") == "cancel" &&
            response.value("response").toInt() == 0)
          cancelResponse = true;
      }
      const bool titleControl =
          findEnabledDialogControl(object, "title", "edit");
      if (!windowId || !okResponse || !cancelResponse || !titleControl ||
          !c->engine->m_document ||
          !lokSupportsJsDialog(c->engine->m_document.get())) {
        if (!c->engine->m_tableOfContentsEditFinishQueued) {
          c->engine->m_tableOfContentsEditWindowId = windowId;
          c->engine->m_tableOfContentsEditFinishQueued = true;
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               intent = c->engine->m_tableOfContentsEditIntent] {
                worker->enqueue([worker, epoch, intent] {
                  if (worker->m_epoch != epoch ||
                      worker->m_tableOfContentsEditIntent != intent)
                    return;
                  worker->cancelTableOfContentsEditDialog();
                  worker->finishTableOfContentsEdit(
                      "LibreOffice returned an unsupported table-of-contents edit dialog contract");
                });
              });
        }
      } else {
        c->engine->m_tableOfContentsEditWindowId = windowId;
        c->engine->m_tableOfContentsEditResponseSent = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableOfContentsEditIntent, windowId] {
              worker->enqueue([worker, epoch, intent, windowId] {
                if (worker->m_epoch != epoch ||
                    worker->m_tableOfContentsEditIntent != intent ||
                    worker->m_tableOfContentsEditWindowId != windowId ||
                    !worker->m_document)
                  return;
                const QByteArray titleArguments =
                    QJsonDocument(QJsonObject{
                        {"id", "title"}, {"type", "edit"},
                        {"cmd", "change"},
                        {"data", worker->m_tableOfContentsEditTitle}})
                        .toJson(QJsonDocument::Compact);
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    titleArguments.constData());
                const QByteArray okArguments =
                    R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    okArguments.constData());
              });
            });
      }
    } else if (!c->engine->m_tableOfContentsEditFinishQueued &&
               object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").toVariant().toULongLong() ==
                   c->engine->m_tableOfContentsEditWindowId &&
               c->engine->m_tableOfContentsEditResponseSent) {
      c->engine->m_tableOfContentsEditDialogClosed = true;
      c->engine->m_tableOfContentsEditFinishQueued = true;
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_tableOfContentsEditIntent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_tableOfContentsEditIntent == intent)
                worker->finishTableOfContentsEdit();
            });
          });
    }
  }
  if (lokIsJsDialog(type) && c->engine->m_sectionState->renameIntent) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (object.value("dialogid") == "EditSectionDialog" &&
        object.value("jsontype") == "dialog" &&
        !c->engine->m_sectionState->renameResponseSent) {
      const auto windowId = object.value("id").isDouble()
          ? object.value("id").toVariant().toULongLong()
          : 0;
      bool okResponse = false, cancelResponse = false;
      for (const auto value : object.value("responses").toArray()) {
        const auto response = value.toObject();
        if (response.value("id") == "ok" &&
            response.value("response").isDouble() &&
            response.value("response").toInt() == 1)
          okResponse = true;
        if (response.value("id") == "cancel" &&
            response.value("response").isDouble() &&
            response.value("response").toInt() == 0)
          cancelResponse = true;
      }
      const auto tree = findDialogControl(object, "tree", "treelistbox");
      const auto currentName = findDialogControl(object, "curname", "edit");
      const auto link = findDialogControl(object, "link", "checkbox");
      const auto protect = findDialogControl(object, "protect", "checkbox");
      const auto withPassword =
          findDialogControl(object, "withpassword", "checkbox");
      const auto hide = findDialogControl(object, "hide", "checkbox");
      const auto condition = findDialogControl(object, "condition", "edit");
      const auto editableInReadOnly =
          findDialogControl(object, "editinro", "checkbox");
      const auto entries = tree.value("entries").toArray();
      const auto entry = entries.size() == 1 ? entries.first().toObject()
                                             : QJsonObject();
      const QString previousName = entry.value("text").toString();
      const bool ordinarySection =
          sectionTreeEntryCount(entries) == 1 &&
          uncheckedDialogCheckbox(link) &&
          uncheckedDialogCheckbox(protect) &&
          uncheckedDialogCheckbox(withPassword) &&
          uncheckedDialogCheckbox(hide) &&
          condition.value("text").isString() &&
          condition.value("text").toString().isEmpty() &&
          uncheckedDialogCheckbox(editableInReadOnly);
      const bool exactSingleSection =
          tree.value("enabled").toBool() && entries.size() == 1 &&
          entry.value("selected").toBool() &&
          sectionNameError(previousName).isEmpty() &&
          currentName.value("enabled").toBool() &&
          currentName.value("text").toString() == previousName &&
          ordinarySection;
      QString failure;
      if (!windowId || !okResponse || !cancelResponse ||
          !findEnabledDialogControl(object, "curname", "edit") ||
          !c->engine->m_document ||
          !lokSupportsJsDialog(c->engine->m_document.get())) {
        failure =
            "LibreOffice returned an unsupported section-management dialog contract";
      } else if (!exactSingleSection) {
        failure =
            "This bounded workflow can rename only a document with one ordinary section";
      } else if (previousName == c->engine->m_sectionState->renameRequestedName) {
        failure = "Enter a different section name";
      }
      c->engine->m_sectionState->renameWindowId = windowId;
      c->engine->m_sectionState->renamePreviousName = previousName;
      if (!failure.isEmpty()) {
        if (!c->engine->m_sectionState->renameFinishQueued) {
          c->engine->m_sectionState->renameFinishQueued = true;
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               intent = c->engine->m_sectionState->renameIntent,
               failure] {
                worker->enqueue([worker, epoch, intent, failure] {
                  if (worker->m_epoch != epoch ||
                      worker->m_sectionState->renameIntent != intent)
                    return;
                  worker->cancelSectionRenameDialog();
                  worker->finishSectionRename(failure);
                });
              });
        }
      } else {
        c->engine->m_sectionState->renameResponseSent = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_sectionState->renameIntent, windowId] {
              worker->enqueue([worker, epoch, intent, windowId] {
                if (worker->m_epoch != epoch ||
                    worker->m_sectionState->renameIntent != intent ||
                    worker->m_sectionState->renameWindowId != windowId ||
                    !worker->m_document)
                  return;
                const QByteArray nameArguments =
                    QJsonDocument(QJsonObject{
                        {"id", "curname"}, {"type", "edit"},
                        {"cmd", "change"},
                        {"data", worker->m_sectionState->renameRequestedName}})
                        .toJson(QJsonDocument::Compact);
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    nameArguments.constData());
                const QByteArray okArguments =
                    R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    okArguments.constData());
              });
            });
      }
    } else if (!c->engine->m_sectionState->renameFinishQueued &&
               object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").isDouble() &&
               object.value("id").toVariant().toULongLong() ==
                   c->engine->m_sectionState->renameWindowId &&
               c->engine->m_sectionState->renameResponseSent) {
      c->engine->m_sectionState->renameDialogClosed = true;
      c->engine->m_sectionState->renameFinishQueued = true;
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_sectionState->renameIntent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_sectionState->renameIntent == intent)
                worker->finishSectionRename();
            });
          });
    }
  }
  if (lokIsJsDialog(type) && c->engine->m_sectionState->removalIntent) {
    const auto object = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (object.value("dialogid") == "EditSectionDialog" &&
        object.value("jsontype") == "dialog" &&
        !c->engine->m_sectionState->removalRemoveSent &&
        !c->engine->m_sectionState->removalCancelSent) {
      const auto windowId = object.value("id").isDouble()
          ? object.value("id").toVariant().toULongLong()
          : 0;
      int okIds = 0, cancelIds = 0, removeIds = 0;
      int okResponses = 0, cancelResponses = 0, removeResponses = 0;
      for (const auto value : object.value("responses").toArray()) {
        const auto response = value.toObject();
        if (response.value("id") == "ok") {
          ++okIds;
          if (response.value("response").isDouble() &&
              response.value("response").toInt() == 1)
            ++okResponses;
        }
        if (response.value("id") == "cancel") {
          ++cancelIds;
          if (response.value("response").isDouble() &&
              response.value("response").toInt() == 0)
            ++cancelResponses;
        }
        if (response.value("id") == "remove") {
          ++removeIds;
          if (response.value("response").isDouble() &&
              response.value("response").toInt() == 102)
            ++removeResponses;
        }
      }
      const auto tree = findDialogControl(object, "tree", "treelistbox");
      const auto currentName = findDialogControl(object, "curname", "edit");
      const auto link = findDialogControl(object, "link", "checkbox");
      const auto protect = findDialogControl(object, "protect", "checkbox");
      const auto withPassword =
          findDialogControl(object, "withpassword", "checkbox");
      const auto hide = findDialogControl(object, "hide", "checkbox");
      const auto condition = findDialogControl(object, "condition", "edit");
      const auto editableInReadOnly =
          findDialogControl(object, "editinro", "checkbox");
      const auto entries = tree.value("entries").toArray();
      const auto entry = entries.size() == 1 ? entries.first().toObject()
                                             : QJsonObject();
      const QString previousName = entry.value("text").toString();
      const bool ordinarySection =
          sectionTreeEntryCount(entries) == 1 &&
          uncheckedDialogCheckbox(link) &&
          uncheckedDialogCheckbox(protect) &&
          uncheckedDialogCheckbox(withPassword) &&
          uncheckedDialogCheckbox(hide) &&
          condition.value("text").isString() &&
          condition.value("text").toString().isEmpty() &&
          uncheckedDialogCheckbox(editableInReadOnly);
      const bool exactSingleSection =
          tree.value("enabled").toBool() && entries.size() == 1 &&
          entry.value("selected").toBool() &&
          sectionNameError(previousName).isEmpty() &&
          currentName.value("enabled").toBool() &&
          currentName.value("text").toString() == previousName &&
          ordinarySection;
      QString failure;
      if (!windowId || okIds != 1 || cancelIds != 1 || removeIds != 1 ||
          okResponses != 1 || cancelResponses != 1 || removeResponses != 1 ||
          !findEnabledDialogControl(object, "remove", "pushbutton") ||
          !c->engine->m_document ||
          !lokSupportsJsDialog(c->engine->m_document.get())) {
        failure =
            "LibreOffice returned an unsupported section-removal dialog contract";
      } else if (!exactSingleSection) {
        failure =
            "This bounded workflow can remove only a document with one ordinary section";
      }
      c->engine->m_sectionState->removalWindowId = windowId;
      c->engine->m_sectionState->removalPreviousName = previousName;
      if (!failure.isEmpty()) {
        const bool canConfirmCancel = windowId && cancelIds == 1 &&
            cancelResponses == 1 && c->engine->m_document &&
            lokSupportsJsDialog(c->engine->m_document.get());
        if (canConfirmCancel) {
          c->engine->m_sectionState->removalCancelSent = true;
          c->engine->m_sectionState->removalRejection = failure;
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               intent = c->engine->m_sectionState->removalIntent] {
                worker->enqueue([worker, epoch, intent] {
                  if (worker->m_epoch != epoch ||
                      worker->m_sectionState->removalIntent != intent)
                    return;
                  worker->cancelSectionRemovalDialog();
                });
              });
        } else if (!c->engine->m_sectionState->removalFinishQueued) {
          // A posted modal command without a usable Cancel/close contract can
          // complete late. It is not a safe unchanged rejection even before
          // the destructive Remove response has been sent.
          c->engine->m_sectionState->removalPhaseAmbiguous = true;
          c->engine->m_sectionState->removalFinishQueued = true;
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               intent = c->engine->m_sectionState->removalIntent, failure] {
                worker->enqueue([worker, epoch, intent, failure] {
                  if (worker->m_epoch != epoch ||
                      worker->m_sectionState->removalIntent != intent)
                    return;
                  worker->finishSectionRemoval(failure);
                });
              });
        }
      } else {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_sectionState->removalIntent, windowId] {
              worker->enqueue([worker, epoch, intent, windowId] {
                if (worker->m_epoch != epoch ||
                    worker->m_sectionState->removalIntent != intent ||
                    worker->m_sectionState->removalWindowId != windowId ||
                    worker->m_sectionState->removalRemoveSent ||
                    !worker->m_document)
                  return;
                worker->m_sectionState->removalRemoveSent = true;
                const QByteArray removeArguments =
                    R"({"id":"remove","type":"responsebutton","cmd":"click","data":"102"})";
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    removeArguments.constData());
              });
            });
      }
    } else if (c->engine->m_sectionState->removalRemoveSent &&
               !c->engine->m_sectionState->removalOkSent &&
               object.value("jsontype") == "dialog" &&
               object.value("action") == "update" &&
               object.value("id").isDouble() &&
               object.value("id").toVariant().toULongLong() ==
                   c->engine->m_sectionState->removalWindowId) {
      const auto control = object.value("control").toObject();
      if (control.value("id") == "tree" &&
          control.value("type") == "treelistbox" &&
          control.value("enabled").toBool() &&
          control.value("entries").isArray() &&
          control.value("entries").toArray().isEmpty()) {
        c->engine->m_sectionState->removalEmptyTreeObserved = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_sectionState->removalIntent,
             windowId = c->engine->m_sectionState->removalWindowId] {
              worker->enqueue([worker, epoch, intent, windowId] {
                if (worker->m_epoch != epoch ||
                    worker->m_sectionState->removalIntent != intent ||
                    worker->m_sectionState->removalWindowId != windowId ||
                    !worker->m_sectionState->removalRemoveSent ||
                    !worker->m_sectionState->removalEmptyTreeObserved ||
                    worker->m_sectionState->removalOkSent || !worker->m_document)
                  return;
                worker->m_sectionState->removalOkSent = true;
                const QByteArray okArguments =
                    R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
                lokSendDialogEvent(
                    worker->m_document.get(), windowId,
                    okArguments.constData());
              });
            });
      }
    } else if (!c->engine->m_sectionState->removalFinishQueued &&
               object.value("jsontype") == "dialog" &&
               object.value("action") == "close" &&
               object.value("id").isDouble() &&
               object.value("id").toVariant().toULongLong() ==
                   c->engine->m_sectionState->removalWindowId) {
      c->engine->m_sectionState->removalDialogClosed = true;
      const bool cancelled = c->engine->m_sectionState->removalCancelSent &&
          !c->engine->m_sectionState->removalRemoveSent;
      const bool committed = c->engine->m_sectionState->removalRemoveSent &&
          c->engine->m_sectionState->removalEmptyTreeObserved &&
          c->engine->m_sectionState->removalOkSent;
      // Do not expose completion until Core has published the authoritative
      // disabled transition. Otherwise an immediate Save/Undo can overtake
      // native state settlement and leave Edit Sections stale.
      if (cancelled || !committed ||
          c->engine->m_sectionState->removalNativeDisabledObserved) {
        c->engine->m_sectionState->removalFinishQueued = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_sectionState->removalIntent,
             rejection = c->engine->m_sectionState->removalRejection] {
              worker->enqueue([worker, epoch, intent, rejection] {
                if (worker->m_epoch == epoch &&
                    worker->m_sectionState->removalIntent == intent) {
                  if (worker->m_sectionState->removalCancelSent &&
                      !worker->m_sectionState->removalRemoveSent)
                    worker->finishSectionRemoval(rejection);
                  else if (worker->m_sectionState->removalRemoveSent &&
                           worker->m_sectionState->removalEmptyTreeObserved &&
                           worker->m_sectionState->removalOkSent &&
                           worker->m_sectionState->removalNativeDisabledObserved)
                    worker->finishSectionRemoval();
                  else
                    worker->finishSectionRemoval(
                        "LibreOffice did not confirm section removal; unsaved state remains protected");
                }
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableOfContentsUpdateIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:UpdateCurIndex") {
      if (!result.value("success").isBool()) {
        c->engine->finishTableOfContentsUpdate(
            "LibreOffice returned a malformed table-of-contents update receipt; unsaved state remains protected");
      } else if (!c->engine->m_tableOfContentsUpdateFinishQueued) {
        // Writer creates one undo entry even when the generated contents are
        // already current. The receipt alone is not the mutation authority.
        c->engine->m_tableOfContentsUpdateFinishQueued = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableOfContentsUpdateIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableOfContentsUpdateIntent == intent)
                  worker->finishTableOfContentsUpdate();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_fieldsUpdateIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:UpdateFields") {
      if (!result.value("success").isBool()) {
        c->engine->finishFieldsUpdate(
            "LibreOffice returned a malformed field-update receipt; unsaved state remains protected");
      } else if (!c->engine->m_fieldsUpdateFinishQueued) {
        // Writer 25.8 reports success=false even when fields are refreshed.
        // Exact unchanged Undo/Redo history is the stable command invariant;
        // controlled document tests own the visible field-value oracle.
        c->engine->m_fieldsUpdateFinishQueued = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_fieldsUpdateIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_fieldsUpdateIntent == intent)
                  worker->finishFieldsUpdate();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_tableOfContentsRemovalIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:RemoveTableOf") {
      if (!result.value("success").isBool()) {
        c->engine->finishTableOfContentsRemoval(
            "LibreOffice returned a malformed table-of-contents removal receipt; unsaved state remains protected");
      } else if (!c->engine->m_tableOfContentsRemovalFinishQueued) {
        // Core reports success=false for this real mutation. Exact native Undo
        // history, rather than the receipt, is the mutation authority.
        c->engine->m_tableOfContentsRemovalFinishQueued = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_tableOfContentsRemovalIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_tableOfContentsRemovalIntent == intent)
                  worker->finishTableOfContentsRemoval();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT && c->engine->m_referenceState->intent &&
      !c->engine->m_referenceState->receiptPending) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:InsertField") {
      if (!result.value("success").isBool()) {
        const auto epoch = c->epoch;
        const auto intent = c->engine->m_referenceState->intent;
        const auto generation = c->engine->m_referenceState->contextGeneration;
        const auto target = c->engine->m_referenceState->target;
        c->engine->m_referenceState->reset();
        emit c->engine->referenceInsertionResult(
            epoch, intent, generation, target, false,
            "LibreOffice returned a malformed cross-reference receipt; unsaved state remains protected");
      } else {
        c->engine->m_referenceState->receiptPending = true;
        QMetaObject::invokeMethod(c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_referenceState->intent] {
          worker->enqueue([worker, epoch, intent] {
            if (worker->m_epoch == epoch &&
                worker->m_referenceState->matches(intent))
              worker->finishReferenceInsertion();
          });
        });
      }
    }
  }
  if (type == LOK_CALLBACK_COMMENT && c->engine->m_commentIntent) {
    const auto root = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    const auto comment = root.value("comment").toObject();
    if (comment.value("action").toString() == "Add" &&
        comment.value("author").toString() ==
            c->engine->m_pendingCommentAuthor &&
        !comment.value("html").toString().isEmpty()) {
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_commentIntent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_commentIntent == intent)
                worker->finishCommentInsertion(true);
            });
          });
    }
  }
  if (type == LOK_CALLBACK_COMMENT && c->engine->m_commentDeletionIntent) {
    const auto root = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    const auto comment = root.value("comment").toObject();
    c->engine->m_commentDeletionCallbackAction =
        comment.value("action").toString();
    c->engine->m_commentDeletionCallbackId =
        comment.value("id").toVariant().toString();
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT &&
      c->engine->m_commentDeletionIntent) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    if (result.value("commandName") == ".uno:DeleteComment") {
      if (!result.value("success").isBool()) {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_commentDeletionIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_commentDeletionIntent == intent)
                  worker->finishCommentDeletion(
                      "LibreOffice returned a malformed comment deletion receipt; unsaved state remains protected");
              });
            });
      } else {
        c->engine->m_commentDeletionReceiptObserved = true;
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_commentDeletionIntent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_commentDeletionIntent == intent)
                  worker->finishCommentDeletion();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_COMMENT)
    c->engine->scheduleCommentCatalogueRefresh();
  if (type == LOK_CALLBACK_REDLINE_TABLE_SIZE_CHANGED) {
    if (c->engine->m_redlineDecisionState->pending()) {
      const auto root = QJsonDocument::fromJson(
          QByteArray(payload ? payload : "")).object();
      const auto redline = root.value("redline").toObject();
      c->engine->m_redlineDecisionState->sizeCallbackAction =
          redline.value("action").toString();
      c->engine->m_redlineDecisionState->sizeCallbackId =
          redline.value("index").toVariant().toString();
    }
    c->engine->scheduleRedlineCatalogueRefresh();
  }
  if (type == LOK_CALLBACK_REDLINE_TABLE_ENTRY_MODIFIED) {
    if (c->engine->m_redlineDecisionState->pending()) {
      const auto root = QJsonDocument::fromJson(
          QByteArray(payload ? payload : "")).object();
      const auto redline = root.value("redline").toObject();
      c->engine->m_redlineDecisionState->modifiedCallbackAction =
          redline.value("action").toString();
      c->engine->m_redlineDecisionState->modifiedCallbackId =
          redline.value("index").toVariant().toString();
    }
    c->engine->scheduleRedlineCatalogueRefresh();
  }
  if (type == LOK_CALLBACK_UNO_COMMAND_RESULT) {
    const auto result = QJsonDocument::fromJson(
        QByteArray(payload ? payload : "")).object();
    const auto command = result.value("commandName").toString();
    if (c->engine->m_viewLayoutState->ticket &&
        command == QStringLiteral(".uno:ViewLayout")) {
      const auto success = result.value("success");
      const auto modified = result.value("wasModified");
      if (!success.isBool() || !modified.isBool()) {
        c->engine->finishViewLayout(
            "LibreOffice returned a malformed page view layout receipt");
      } else {
        // Core 25.8 reports success=false for this view-only dispatch even
        // when geometry changes. Receipt shape, wasModified=false, native
        // geometry and unchanged history form the bounded confirmation.
        c->engine->m_viewLayoutState->receiptObserved = true;
        c->engine->m_viewLayoutState->receiptModified = modified.toBool();
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             ticket = c->engine->m_viewLayoutState->ticket] {
              worker->enqueue([worker, epoch, ticket] {
                if (worker->m_epoch == epoch &&
                    worker->m_viewLayoutState->ticket == ticket)
                  worker->finishViewLayout();
              });
            });
      }
    }
    if (c->engine->m_selectionModeState->ticket &&
        command == QStringLiteral(".uno:SelectionMode")) {
      const auto success = result.value("success");
      const auto modified = result.value("wasModified");
      if (!success.isBool() || !modified.isBool()) {
        c->engine->finishSelectionMode(
            "LibreOffice returned a malformed selection mode receipt");
      } else {
        // Core 25.8 reports success=false for this view-only action. The
        // exact native SelectionMode state transition is authoritative;
        // receipt shape and wasModified=false fence the command boundary.
        c->engine->m_selectionModeState->receiptObserved = true;
        c->engine->m_selectionModeState->receiptModified = modified.toBool();
        if (c->engine->m_selectionModeState->targetObserved) {
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               ticket = c->engine->m_selectionModeState->ticket] {
                worker->enqueue([worker, epoch, ticket] {
                  if (worker->m_epoch == epoch &&
                      worker->m_selectionModeState->ticket == ticket)
                    worker->finishSelectionMode();
                });
              });
        }
      }
    }
    if (c->engine->m_onlineAutoFormatState->ticket &&
        command == QStringLiteral(".uno:OnlineAutoFormat")) {
      const auto success = result.value("success");
      const auto modified = result.value("wasModified");
      if (!success.isBool() || !modified.isBool()) {
        c->engine->finishOnlineAutoFormat(
            "LibreOffice returned a malformed automatic formatting receipt");
      } else {
        // Core 25.8 reports success=false for this option-toggle dispatch
        // even when SvxAutoCorrCfg::IsAutoFormatByInput() updates. Receipt
        // shape, wasModified=false, native STATE_CHANGED and unchanged history
        // form the bounded confirmation.
        c->engine->m_onlineAutoFormatState->receiptObserved = true;
        c->engine->m_onlineAutoFormatState->receiptModified = modified.toBool();
        if (c->engine->m_onlineAutoFormatState->targetObserved) {
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               ticket = c->engine->m_onlineAutoFormatState->ticket] {
                worker->enqueue([worker, epoch, ticket] {
                  if (worker->m_epoch == epoch &&
                      worker->m_onlineAutoFormatState->ticket == ticket)
                    worker->finishOnlineAutoFormat();
                });
              });
        }
      }
    }
    // Core can publish the COMMENT notification before an Undo/Redo has made
    // its final getPostIts() snapshot observable. The command receipt is the
    // authoritative trailing boundary; retain a second refresh when an early
    // callback refresh is already queued instead of coalescing it away.
    if (command == ".uno:Undo" || command == ".uno:Redo") {
      c->engine->scheduleBookmarkCatalogueRefresh();
      c->engine->scheduleCommentCatalogueRefresh();
      c->engine->scheduleRedlineCatalogueRefresh();
      QMetaObject::invokeMethod(
          c->engine, [worker = c->engine, epoch = c->epoch] {
            worker->enqueue([worker, epoch] {
              if (worker->m_epoch == epoch)
                worker->refreshParagraphStyleCatalogue();
            });
          });
    }
    if (c->engine->m_redlineDecisionState->pending() &&
        command == c->engine->m_redlineDecisionState->unoCommand()) {
      if (!result.value("success").isBool()) {
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_redlineDecisionState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_redlineDecisionState->intent == intent)
                  worker->finishRedlineDecision(
                      "LibreOffice returned a malformed tracked-change receipt; unsaved state remains protected");
              });
            });
      } else {
        c->engine->m_redlineDecisionState->receiptObserved = true;
        c->engine->m_redlineDecisionState->receiptSucceeded =
            result.value("success").toBool();
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_redlineDecisionState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_redlineDecisionState->intent == intent)
                  worker->finishRedlineDecision();
              });
            });
      }
    }
  }
  if (type == LOK_CALLBACK_STATE_CHANGED) {
    const auto bytes = QByteArray(payload ? payload : "");
    const auto split = bytes.indexOf('=');
    const auto uno = QString::fromUtf8(bytes.left(split));
    if (split > 0)
      c->engine->m_listStructureState->observeState(
          uno, QString::fromUtf8(bytes.mid(split + 1)));
    if (split > 0 && uno == ".uno:EditDoc") {
      const auto value = bytes.mid(split + 1);
      c->engine->m_imageViewWritable = value == "true";
      c->engine->m_imageViewWritableKnown =
          value == "true" || value == "false" || value == "disabled";
    }
    if (split > 0 && uno == ".uno:InsertPagebreak")
      c->engine->m_pageBreakEnabled = bytes.mid(split + 1) == "enabled";
    if (split > 0 && (uno == ".uno:DefaultBullet" ||
                      uno == ".uno:DefaultNumbering")) {
      const auto value = bytes.mid(split + 1);
      const bool observed = value == "true" || value == "false";
      if (uno == ".uno:DefaultBullet") {
        c->engine->m_listBulletObserved = observed;
        c->engine->m_listBullet = observed && value == "true";
      } else {
        c->engine->m_listNumberingObserved = observed;
        c->engine->m_listNumbering = observed && value == "true";
      }
    }
    if (split > 0 && uno == ".uno:StyleApply") {
      const auto value = QString::fromUtf8(bytes.mid(split + 1));
      c->engine->m_nativeParagraphStyleObserved =
          !value.isEmpty() && value != "enabled" && value != "disabled" &&
          value.size() <= 256;
      c->engine->m_nativeParagraphStyle =
          c->engine->m_nativeParagraphStyleObserved ? value : QString();
    }
    if (split > 0 && (uno == ".uno:InsertLinebreak" ||
                      uno == ".uno:InsertColumnBreak" ||
                      uno == ".uno:InsertPageNumberField" ||
                      uno == ".uno:InsertPageCountField" ||
                      uno == ".uno:InsertDateField" ||
                      uno == ".uno:InsertTitleField" ||
                      uno == ".uno:InsertFootnote" ||
                      uno == ".uno:InsertEndnote" ||
                      uno == ".uno:InsertPlainTextContentControl")) {
      if (bytes.mid(split + 1) == "enabled") c->engine->m_noteCommandsEnabled.insert(uno);
      else c->engine->m_noteCommandsEnabled.remove(uno);
    }
    if (split > 0 && uno == ".uno:InsertBookmark")
      c->engine->m_bookmarkState->enabled = bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:InsertSection")
      c->engine->m_sectionState->enabled = bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:EditRegion") {
      c->engine->m_sectionState->renameEnabled = bytes.mid(split + 1) == "enabled";
      if (c->engine->m_sectionState->removalIntent &&
          c->engine->m_sectionState->removalRemoveSent &&
          c->engine->m_sectionState->removalEmptyTreeObserved &&
          c->engine->m_sectionState->removalOkSent &&
          bytes.mid(split + 1) == "disabled") {
        c->engine->m_sectionState->removalNativeDisabledObserved = true;
        if (c->engine->m_sectionState->removalDialogClosed &&
            !c->engine->m_sectionState->removalFinishQueued) {
          c->engine->m_sectionState->removalFinishQueued = true;
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               intent = c->engine->m_sectionState->removalIntent] {
                worker->enqueue([worker, epoch, intent] {
                  if (worker->m_epoch == epoch &&
                      worker->m_sectionState->removalIntent == intent)
                    worker->finishSectionRemoval();
                });
              });
        }
      }
    }
    if (split > 0 && uno == ".uno:HyperlinkDialog")
      c->engine->m_hyperlinkState->enabled = bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:InsertReferenceField")
      c->engine->m_referenceState->enabled = bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:InsertMultiIndex")
      c->engine->m_tableOfContentsEnabled =
          bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:InsertIndexesEntry")
      c->engine->m_indexEntryState->enabled =
          bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:InsertCaptionDialog")
      c->engine->m_tableCaptionEnabled =
          bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:UpdateCurIndex")
      c->engine->m_tableOfContentsUpdateEnabled =
          bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:InsertAnnotation")
      c->engine->m_commentEnabled = bytes.mid(split + 1) == "enabled";
    if (split > 0 && uno == ".uno:ShowTrackedChanges" &&
        (bytes.mid(split + 1) == "true" ||
         bytes.mid(split + 1) == "false")) {
      c->engine->m_trackedChangesVisibilityKnown = true;
      c->engine->m_trackedChangesVisible = bytes.mid(split + 1) == "true";
      if (c->engine->m_trackedChangesVisibilityTicket &&
          c->engine->m_trackedChangesVisible ==
              c->engine->m_trackedChangesVisibilityTarget)
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             ticket = c->engine->m_trackedChangesVisibilityTicket] {
              worker->enqueue([worker, epoch, ticket] {
                if (worker->m_epoch == epoch &&
                    worker->m_trackedChangesVisibilityTicket == ticket)
                  worker->finishTrackedChangesVisibility();
              });
            });
    }
    if (split > 0 && uno == ".uno:ControlCodes" &&
        (bytes.mid(split + 1) == "true" ||
         bytes.mid(split + 1) == "false")) {
      c->engine->m_formattingMarksKnown = true;
      c->engine->m_formattingMarksVisible = bytes.mid(split + 1) == "true";
      if (c->engine->m_formattingMarksTicket &&
          c->engine->m_formattingMarksVisible ==
              c->engine->m_formattingMarksTarget)
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             ticket = c->engine->m_formattingMarksTicket] {
              worker->enqueue([worker, epoch, ticket] {
                if (worker->m_epoch == epoch &&
                    worker->m_formattingMarksTicket == ticket)
                  worker->finishFormattingMarks();
              });
            });
    }
    if (split > 0 && uno == ".uno:SpellOnline" &&
        (bytes.mid(split + 1) == "true" ||
         bytes.mid(split + 1) == "false")) {
      c->engine->m_spellOnlineKnown = true;
      c->engine->m_spellOnlineEnabled = bytes.mid(split + 1) == "true";
      if (c->engine->m_spellOnlineTicket &&
          c->engine->m_spellOnlineEnabled == c->engine->m_spellOnlineTarget)
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             ticket = c->engine->m_spellOnlineTicket] {
              worker->enqueue([worker, epoch, ticket] {
                if (worker->m_epoch == epoch &&
                    worker->m_spellOnlineTicket == ticket)
                  worker->finishSpellOnline();
              });
            });
    }
    if (split > 0 && uno == ".uno:OnlineAutoFormat") {
      const auto value = bytes.mid(split + 1);
      if (value == "true" || value == "false") {
        c->engine->m_onlineAutoFormatState->observe(value == "true");
        if (c->engine->m_onlineAutoFormatState->ticket &&
            c->engine->m_onlineAutoFormatState->targetObserved &&
            c->engine->m_onlineAutoFormatState->receiptObserved) {
          QMetaObject::invokeMethod(
              c->engine,
              [worker = c->engine, epoch = c->epoch,
               ticket = c->engine->m_onlineAutoFormatState->ticket] {
                worker->enqueue([worker, epoch, ticket] {
                  if (worker->m_epoch == epoch &&
                      worker->m_onlineAutoFormatState->ticket == ticket)
                    worker->finishOnlineAutoFormat();
                });
              });
        }
      } else {
        c->engine->m_onlineAutoFormatState->clearKnown();
        if (c->engine->m_onlineAutoFormatState->ticket)
          c->engine->finishOnlineAutoFormat(
              "LibreOffice returned a malformed automatic formatting state");
      }
    }
    if (split > 0 && uno == ".uno:FormatPaintbrush") {
      const auto value = bytes.mid(split + 1);
      c->engine->m_formatPaintbrushKnown =
          value == "true" || value == "false";
      c->engine->m_formatPaintbrushActive = value == "true";
      if (c->engine->m_formatPaintbrushTicket &&
          c->engine->m_formatPaintbrushKnown &&
          c->engine->m_formatPaintbrushActive ==
              c->engine->m_formatPaintbrushTarget)
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             ticket = c->engine->m_formatPaintbrushTicket] {
              worker->enqueue([worker, epoch, ticket] {
                if (worker->m_epoch == epoch &&
                    worker->m_formatPaintbrushTicket == ticket)
                  worker->finishFormatPaintbrushState();
              });
            });
    }
    if (c->engine->m_formatPaintbrushIntent &&
        c->engine->m_formatPaintbrushMouseReleased &&
        (uno == ".uno:FormatPaintbrush" ||
         uno == ".uno:ModifiedStatus"))
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_formatPaintbrushIntent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_formatPaintbrushIntent == intent)
                worker->finishFormatPaintbrushApply();
            });
          });
    if (split > 0 && uno == ".uno:CurrentTrackedChangeId") {
      c->engine->m_currentRedlineId = QString::fromUtf8(bytes.mid(split + 1));
      if (c->engine->m_redlineNavigationTicket &&
          c->engine->m_currentRedlineId == c->engine->m_redlineNavigationId &&
          c->engine->m_nativeTextSelection.height() > 0)
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             ticket = c->engine->m_redlineNavigationTicket] {
              worker->enqueue([worker, epoch, ticket] {
                if (worker->m_epoch == epoch &&
                    worker->m_redlineNavigationTicket == ticket)
                  worker->finishRedlineNavigation();
              });
            });
      if (c->engine->m_redlineDecisionState->pending() &&
          c->engine->m_redlineDecisionState->moveToNext &&
          c->engine->m_redlineDecisionState->receiptObserved)
        QMetaObject::invokeMethod(
            c->engine,
            [worker = c->engine, epoch = c->epoch,
             intent = c->engine->m_redlineDecisionState->intent] {
              worker->enqueue([worker, epoch, intent] {
                if (worker->m_epoch == epoch &&
                    worker->m_redlineDecisionState->intent == intent)
                  worker->finishRedlineDecision();
              });
            });
    }
    if (split > 0 && isImageWrapCommand(uno)) {
      if (bytes.mid(split + 1) == "enabled") c->engine->m_imageWrapEnabled.insert(uno);
      else c->engine->m_imageWrapEnabled.remove(uno);
    }
    if (split > 0 && isImageArrangeCommand(uno)) {
      c->engine->m_imageArrangeState->observeState(
          uno, QString::fromUtf8(bytes.mid(split + 1)));
    }
    if (split > 0 && isImageAlignCommand(uno)) {
      c->engine->m_imageAlignState->observeState(
          uno, QString::fromUtf8(bytes.mid(split + 1)));
    }
    if (split > 0 && isTableMutationStateCommand(uno)) {
      if (bytes.mid(split + 1) == "enabled") c->engine->m_tableCommandsEnabled.insert(uno);
      else c->engine->m_tableCommandsEnabled.remove(uno);
    }
  }
  if (type == LOK_CALLBACK_GRAPHIC_SELECTION) {
    const auto selection =
        writerGraphicSelection(QByteArray(payload ? payload : ""));
    c->engine->m_writerGraphicId = selection.id;
    c->engine->m_writerGraphicBounds = selection.bounds;
    c->engine->m_writerGraphicHandles.clear();
    if (selection.valid)
      for (const auto &handle : selection.handles)
        c->engine->m_writerGraphicHandles.append(handle);
    c->engine->m_writerGraphicRotation = selection.rotation;
    c->engine->m_writerGraphicAsChar = selection.asChar;
    c->engine->m_graphicSelectionKnown = true;
    c->engine->m_graphicSelectionActive = QByteArray(payload ? payload : "").trimmed() != "EMPTY";
    if (c->engine->m_graphicSelectionActive)
      c->engine->m_tableDistributeRowsState->clearSelectionTracking();
    emit c->engine->graphicContext(c->epoch, ++c->engine->m_graphicGeneration,
                                  c->engine->m_writerGraphicId,
                                  c->engine->m_writerGraphicBounds,
                                  c->engine->m_writerGraphicHandles,
                                  c->engine->m_writerGraphicRotation,
                                  c->engine->m_writerGraphicAsChar);
    if (c->engine->m_imageResizeIntent && selection.valid &&
        selection.id == c->engine->m_imageResizeId &&
        selection.bounds != c->engine->m_imageResizeBoundsBefore) {
      const auto epoch = c->engine->m_imageResizeEpoch;
      const auto intent = c->engine->m_imageResizeIntent;
      QMetaObject::invokeMethod(
          c->engine, [worker = c->engine, epoch, intent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_imageResizeIntent == intent)
                worker->finishImageResize();
            });
          });
    }
  }
  if (type == LOK_CALLBACK_TEXT_SELECTION) {
    const QByteArray rawSelection = QByteArray(payload ? payload : "").trimmed();
    c->engine->m_nativeTextSelection =
        pageRectangle(QByteArray(payload ? payload : ""));
    if ((rawSelection.isEmpty() || rawSelection == "EMPTY") &&
        c->engine->m_tableDistributeRowsState->selectionSource !=
            TableDistributeRowsWorkerState::SelectionSource::None) {
      c->engine->m_tableDistributeRowsState->observeSelectionState(
          LOK_SELTYPE_NONE, c->engine->m_tableStack, c->engine->m_tableRow,
          c->engine->m_tableColumn);
      auto *worker = c->engine;
      if (!worker->m_contextRefreshPending) {
        worker->m_contextRefreshPending = true;
        QMetaObject::invokeMethod(worker, [worker] {
          worker->enqueue([worker] {
            worker->m_contextRefreshPending = false;
            worker->refreshTextContext();
          });
        });
      }
    }
    if (c->engine->m_redlineNavigationTicket &&
        c->engine->m_currentRedlineId == c->engine->m_redlineNavigationId &&
        c->engine->m_nativeTextSelection.height() > 0)
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           ticket = c->engine->m_redlineNavigationTicket] {
            worker->enqueue([worker, epoch, ticket] {
              if (worker->m_epoch == epoch &&
                  worker->m_redlineNavigationTicket == ticket)
                worker->finishRedlineNavigation();
            });
          });
    if (c->engine->m_redlineDecisionState->pending() &&
        c->engine->m_redlineDecisionState->moveToNext &&
        c->engine->m_redlineDecisionState->receiptObserved)
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           intent = c->engine->m_redlineDecisionState->intent] {
            worker->enqueue([worker, epoch, intent] {
              if (worker->m_epoch == epoch &&
                  worker->m_redlineDecisionState->intent == intent)
                worker->finishRedlineDecision();
            });
          });
  }
  if (type == LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED)
    c->engine->updateTableContext(QByteArray(payload ? payload : ""));
  if (type == LOK_CALLBACK_A11Y_SELECTION_CHANGED) {
    c->engine->m_nonTextContext = true;
    c->engine->m_searchCaretPosition = -1;
    c->engine->m_tableDistributeRowsState->clearSelectionTracking();
  } else if (type == LOK_CALLBACK_A11Y_FOCUS_CHANGED ||
           type == LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED ||
           type == LOK_CALLBACK_A11Y_TEXT_SELECTION_CHANGED ||
           type == LOK_CALLBACK_A11Y_CARET_CHANGED) {
    c->engine->m_nonTextContext = false;
    c->engine->m_textContextKnown = true;
    // A caret-only event can retain the previous cell's paragraph after
    // table Undo/Redo in Core25.8. Paragraph/focus or text-selection events
    // update the native paragraph, so only those can restore its availability.
    if (type != LOK_CALLBACK_A11Y_CARET_CHANGED) {
      c->engine->m_contextNeedsParagraph = false;
      c->engine->m_searchCaretPosition = -1;
    } else if (c->engine->m_contextNeedsParagraph) {
      const auto caret = QJsonDocument::fromJson(payload ? QByteArray(payload)
                                                         : QByteArray()).object();
      bool positionOk = false;
      const int position = caret.value("position").toVariant().toInt(&positionOk);
      c->engine->m_searchCaretPosition = positionOk && position >= 0 ? position : -1;
    }
    if (type == LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED)
      c->engine->m_tableFocusObserved = true;
  }
  if (type == LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR) {
    c->engine->m_nativeCaret = pageRectangle(QByteArray(payload ? payload : ""), true);
    if (c->engine->m_pageTicket)
      QMetaObject::invokeMethod(c->engine, [worker = c->engine, epoch = c->epoch, ticket = c->engine->m_pageTicket] {
        worker->enqueue([worker, epoch, ticket] {
          if (worker->m_epoch == epoch && worker->m_pageTicket == ticket) worker->finishPageNavigation();
        });
      });
    if (c->engine->m_commentNavigationTicket)
      QMetaObject::invokeMethod(
          c->engine,
          [worker = c->engine, epoch = c->epoch,
           ticket = c->engine->m_commentNavigationTicket] {
            worker->enqueue([worker, epoch, ticket] {
              if (worker->m_epoch == epoch &&
                  worker->m_commentNavigationTicket == ticket)
                worker->finishCommentNavigation();
            });
          });
  }
  if (!suppressPlainTextContentControlReceipt)
    emit c->engine->callback(c->epoch, type,
                             QByteArray(payload ? payload : ""));
  if (type == LOK_CALLBACK_A11Y_FOCUS_CHANGED ||
      // Writer uses this callback instead of FOCUS_CHANGED when moving
      // between cells (or leaving a table). Its listener has already updated
      // the focused paragraph; refresh even when the caret offset is equal.
      type == LOK_CALLBACK_A11Y_FOCUSED_CELL_CHANGED ||
      type == LOK_CALLBACK_A11Y_CARET_CHANGED ||
      type == LOK_CALLBACK_A11Y_TEXT_SELECTION_CHANGED ||
      type == LOK_CALLBACK_DOCUMENT_SIZE_CHANGED ||
      type == LOK_CALLBACK_INVALIDATE_VISIBLE_CURSOR ||
      type == LOK_CALLBACK_A11Y_SELECTION_CHANGED) {
    auto *worker = c->engine;
    if (!worker->m_contextRefreshPending) {
      worker->m_contextRefreshPending = true;
      QMetaObject::invokeMethod(worker, [worker] {
        worker->enqueue([worker] {
          worker->m_contextRefreshPending = false;
          worker->refreshTextContext();
          if (worker->m_pendingNoteCommand ==
                  ".uno:InsertNonBreakingSpace" ||
              worker->m_pendingNoteCommand == ".uno:InsertHardHyphen" ||
              worker->m_pendingNoteCommand == ".uno:InsertSoftHyphen")
            worker->finishInlineInsertion();
        });
      });
    }
  }
  if (c->engine->m_tableSelectionTicket && c->engine->m_tableSelectionReceipt)
    c->engine->finishTableSelection();
}
void LibreOfficeWorker::open(const QString &path, quint64 epoch,
                             bool createWriter) {
  close();
  m_epoch = epoch;
  QElapsedTimer clock;
  clock.start();
  if (const auto error = m_config.validate(); !error.isEmpty()) {
    emit failed(epoch, error);
    return;
  }
  if (!m_office) {
#ifdef LM_STOCK_LOK26
    if (const auto error = RuntimeManifest::verify(m_config.root, true);
        !error.isEmpty()) {
      emit failed(epoch, error);
      return;
    }
#endif
    if (!QDir().mkpath(m_config.profile)) {
      emit failed(epoch, "Cannot create isolated profile");
      return;
    }
    const auto dictionary = DictionaryProfileProvisioner::provision(m_config);
    if (!dictionary.error.isEmpty()) {
      emit failed(epoch, dictionary.error);
      return;
    }
    if (const auto error = m_config.validate(); !error.isEmpty()) {
      emit failed(epoch,
                  "Runtime changed while provisioning dictionary: " + error);
      return;
    }
    m_dictionaryAvailable = dictionary.available;
    m_config.configureEnvironment();
    m_office.reset(lok_init_2(
        (m_config.root + "/program").toUtf8().constData(),
        QUrl::fromLocalFile(m_config.profile).toEncoded().constData()));
    if (!m_office) {
      emit failed(epoch, "LibreOfficeKit initialization failed");
      return;
    }
    if (!m_office->pClass || m_office->pClass->nSize != sizeof(LibreOfficeKitClass)) {
      // Never dispatch a deleter through an unrecognized table. This
      // isolated helper stops here and the OS reclaims the native object.
      (void)m_office.release();
      emit failed(epoch, "LOK ABI incompatible: office class size");
      shutdown();
      return;
    }
    char *version = m_office->pClass->getVersionInfo(m_office.get());
    const auto error =
        RuntimeManifest::validateVersion(QByteArray(version ? version : ""));
    free(version);
    if (!error.isEmpty()) {
      emit failed(epoch, error);
      shutdown();
      return;
    }
    m_office->pClass->setOptionalFeatures(
        m_office.get(),
        LOK_FEATURE_VIEWID_IN_VISCURSOR_INVALIDATION_CALLBACK);
    // Desktop::Main installs SfxApplication before the first unipoll poll.
    // Loading before runLoop reaches that point dereferences an absent filter
    // matcher. Queue the load, then let the first poll execute it.
    m_operations.push_front([this, path, epoch, createWriter] {
      if (m_epoch == epoch && !m_stopping)
        open(path, epoch, createWriter);
    });
    runLoop();
    return;
  }
  auto *o = m_office.get();
  emit initialized(epoch);
  const auto source = createWriter
      ? QByteArrayLiteral("private:factory/swriter")
      : QUrl::fromLocalFile(path).toEncoded();
  m_document.reset(o->pClass->documentLoad(o, source.constData()));
  if (!m_document) {
    char *error = o->pClass->getError(o);
    emit failed(epoch,
                QString::fromUtf8(error ? error : "Document load failed"));
    if (error)
      o->pClass->freeError(error);
    return;
  }
  auto *d = m_document.get();
  if (!d->pClass || d->pClass->nSize != sizeof(LibreOfficeKitDocumentClass)) {
    (void)m_document.release();
    (void)m_office.release();
    emit failed(epoch, "LOK ABI incompatible: document class size");
    shutdown();
    return;
  }
  const auto subscribe = [this, d, epoch] {
    auto context = std::make_unique<CallbackContext>(CallbackContext{this, epoch});
    d->pClass->registerCallback(d, onCallback, context.get());
    m_contexts.push_back(std::move(context)); // Retain through office teardown.
  };
  QStringList mappings;
  if (const auto error =
          RuntimeManifest::validateLoadedLibraries(m_config.root, &mappings);
      !error.isEmpty()) {
    close();
    emit failed(epoch, error);
    return;
  }
  qInfo().noquote() << "Validated LO mappings:" << mappings.join('\n');
  if (d->pClass->getDocumentType(d) != LOK_DOCTYPE_TEXT) {
    close();
    emit failed(epoch, "This validation lab supports Writer documents");
    return;
  }
  subscribe();
  if (LIBREOFFICEKIT_DOCUMENT_HAS(d, setAccessibilityState))
    d->pClass->setAccessibilityState(d, d->pClass->getView(d), true);
  d->pClass->initializeForRendering(d,
                                    "{\"Author\":{\"type\":\"string\","
                                    "\"value\":\"Architecture Validation\"}}");
  m_initialRulerStatePending = true;
  long w = 0, h = 0;
  d->pClass->getDocumentSize(d, &w, &h);
  char *version = o->pClass->getVersionInfo(o);
  char *readOnlyJson = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto readOnlyObject =
      QJsonDocument::fromJson(QByteArray(readOnlyJson ? readOnlyJson : ""))
          .object();
  free(readOnlyJson);
  const auto initialAccess = initialReadOnly(readOnlyObject);
  if (!initialAccess) {
    free(version);
    emit failed(epoch, "Cannot establish native document read-only state");
    return;
  }
  const bool readOnly = *initialAccess;
  m_documentReadOnly = readOnly;
  m_documentPath = createWriter ? QString() : QFileInfo(path).absoluteFilePath();
  QString fontError;
  const auto fontFamilies = parseFontFamilies(
      commandCatalogue(d, ".uno:CharFontName"), &fontError);
  const auto styleCatalogue = commandCatalogue(d, ".uno:StyleApply");
  QString styleError;
  const auto paragraphStyles = parseParagraphStyles(styleCatalogue, &styleError);
  QString characterStyleError;
  const auto characterStyles =
      parseCharacterStyles(styleCatalogue, &characterStyleError);
  emit opened(epoch, QSize(int(w), int(h)), d->pClass->getParts(d),
              clock.nsecsElapsed() / 1e6, QString::fromUtf8(version), readOnly,
              fontFamilies, fontError, paragraphStyles, styleError,
              characterStyles, characterStyleError, m_dictionaryAvailable);
  free(version);
  refreshUndoRedoHistory();
  refreshBookmarkCatalogue();
  refreshCommentCatalogue();
  refreshRedlineCatalogue();
  refreshTextContext();
}
void LibreOfficeWorker::publishInitialRulerState() {
  if (!m_initialRulerStatePending || !m_document)
    return;
  const auto payload = initialRulerStateJson(m_document.get());
  if (!usableInitialRulerState(payload))
    return;
  m_initialRulerStatePending = false;
  emit callback(m_epoch, LOK_CALLBACK_RULER_UPDATE, payload);
}
void LibreOfficeWorker::refreshTextContext() {
  auto *d = m_document.get();
  if (!d || !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition))
    return;
  const int count = d->pClass->getParts(d);
  char *pagesRaw = d->pClass->getPartPageRectangles(d);
  const QByteArray pages(pagesRaw ? pagesRaw : "");
  const int current = physicalPageForCaret(pages, count, m_nativeCaret);
  const auto extent = physicalPageRectangle(pages, current, count);
  free(pagesRaw);
  if (count != m_physicalPages || current != m_currentPage ||
      extent != m_currentPageExtent) {
    m_physicalPages = count >= 1 && count <= 65535 ? count : 0;
    m_currentPage = current;
    m_currentPageExtent = extent;
    emit physicalPageCountChanged(m_epoch, m_physicalPages, m_currentPage,
                                  m_currentPageExtent);
  }
  if (m_nonTextContext || m_contextNeedsParagraph) {
    // Document-wide Find can start at a native text caret without using the
    // cached paragraph. Continue withholding surrounding text and cell identity.
    emit textContext(m_epoch, currentSearchCaretPosition() >= 0
                         ? QByteArrayLiteral(R"({"searchCaretAvailable":true})")
                         : QByteArray{}, -1);
    return;
  }
  char *paragraph = d->pClass->getA11yFocusedParagraph(d);
  const QByteArray payload(paragraph ? paragraph : "");
  auto object = QJsonDocument::fromJson(payload).object();
  // A selected table can retain a collapsed focused-paragraph snapshot.
  // Carry the actual kind separately: formatting remains usable on selected
  // text, but a stale collapsed snapshot cannot prove safe insertion.
  const int selectionType = LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
      ? d->pClass->getSelectionType(d) : LOK_SELTYPE_COMPLEX;
  m_tableDistributeRowsState->observeSelectionState(
      selectionType, m_tableStack, m_tableRow, m_tableColumn);
  object.insert("nativeSelectionType", selectionType);
  object.remove("currentFieldUpdateAvailable");
  if (selectionType == LOK_SELTYPE_NONE) {
    QString fieldError;
    const auto field = writerCurrentFieldState(d, &fieldError);
    if (field)
      object.insert("currentFieldUpdateAvailable", field->available);
  }
  // The paragraph and the Writer slot must be read on the same Kit turn.
  object.remove("fontHeightTwips");
  if (selectionType == LOK_SELTYPE_NONE || selectionType == LOK_SELTYPE_TEXT) {
    const int view = d->pClass->getView(d);
    const auto height = QJsonDocument::fromJson(
        commandCatalogue(d, ".uno:WriterFontHeight")).object();
    const int twips = height.value("twips").toInt(-1);
    if (view >= 0 && d->pClass->getView(d) == view &&
        height.value("viewId").toInt(-1) == view &&
        height.value("schema").toInt(-1) == 1 && height.size() == 3 &&
        twips > 0 && twips <= 200000)
      object.insert("fontHeightTwips", twips);
  }
  if (m_tableStack.size() == 1 && m_tableContextGeneration &&
      m_tableRow >= 0 && m_tableColumn >= 0 &&
      m_tableRow < m_tableStack.constFirst().height() &&
      m_tableColumn < m_tableStack.constFirst().width()) {
    object.insert("tableContextGeneration", QString::number(m_tableContextGeneration));
    object.insert("tableRow", m_tableRow);
    object.insert("tableColumn", m_tableColumn);
    object.insert("tableRowCount", m_tableStack.constFirst().height());
    object.insert("tableColumnCount", m_tableStack.constFirst().width());
    object.insert("tableMultiRowSelected",
                  m_tableDistributeRowsState->multiRowSelectionActive(
                      selectionType, m_tableStack, m_tableRow));
  }
  // The listener's construction defaults (empty content, position 0) do not
  // prove an empty document paragraph. Until real focus/caret or nonempty
  // native context is observed, expose context as unavailable.
  m_textContextKnown |= !object.value("content").toString().isEmpty();
  emit textContext(m_epoch, m_textContextKnown ? QJsonDocument(object).toJson(QJsonDocument::Compact) : QByteArray(),
                   m_textContextKnown ? d->pClass->getA11yCaretPosition(d)
                                      : -1);
  free(paragraph);
}
void LibreOfficeWorker::invalidateGraphicContext() {
  m_writerGraphicId.clear();
  m_writerGraphicBounds = {};
  m_writerGraphicHandles.clear();
  m_writerGraphicRotation = 0;
  m_writerGraphicAsChar = false;
  emit graphicContext(m_epoch, ++m_graphicGeneration, {}, {}, {}, 0, false);
}
void LibreOfficeWorker::updateTableContext(const QByteArray &payload) {
  const auto object = QJsonDocument::fromJson(payload).object();
  bool outOk = true;
  const int outCount = object.contains("outCount")
      ? object.value("outCount").toVariant().toInt(&outOk) : 0;
  bool valid = !object.isEmpty() && outOk && outCount >= 0 &&
               outCount <= m_tableStack.size();
  if (valid)
    for (int i = 0; i < outCount; ++i) m_tableStack.removeLast();
  const auto entered = object.value("inList").toArray();
  if (entered.size() > 8) valid = false;
  if (valid) {
    for (const auto &entry : entered) {
      const auto level = entry.toObject();
      bool rowsOk = false, columnsOk = false;
      const int rows = level.value("rowCount").toVariant().toInt(&rowsOk);
      const int columns = level.value("colCount").toVariant().toInt(&columnsOk);
      if (!rowsOk || !columnsOk || rows < 1 || rows > 65535 ||
          columns < 1 || columns > 65535) { valid = false; break; }
      m_tableStack.append(QSize(columns, rows));
    }
  }
  bool rowOk = false, columnOk = false;
  const int row = object.value("row").toVariant().toInt(&rowOk);
  const int column = object.value("col").toVariant().toInt(&columnOk);
  if (!valid || m_tableStack.isEmpty() || !rowOk || !columnOk || row < 0 || column < 0 ||
      row >= m_tableStack.constLast().height() || column >= m_tableStack.constLast().width()) {
    m_tableStack.clear(); m_tableRow = m_tableColumn = -1;
  } else {
    m_tableRow = row; m_tableColumn = column;
  }
  const bool sameTable =
      valid && outCount == 0 && entered.isEmpty() && m_tableStack.size() == 1;
  const int selectionType =
      (m_document && LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType))
          ? m_document->pClass->getSelectionType(m_document.get())
          : LOK_SELTYPE_COMPLEX;
  m_tableDistributeRowsState->observeTableContextUpdate(
      m_tableStack, m_tableRow, m_tableColumn, sameTable, selectionType);
  if (++m_tableContextGeneration == 0) ++m_tableContextGeneration;
}
void LibreOfficeWorker::finishTableSelection(const QString &error) {
  if (!m_tableSelectionTicket) return;
  if (error.isEmpty()) {
    auto *d = m_document.get();
    if (!m_tableSelectionReceipt || !d ||
        !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
        d->pClass->getSelectionType(d) != LOK_SELTYPE_TEXT)
      return;
  }
  const auto ticket = m_tableSelectionTicket;
  const QString command = m_tableSelectionCommand;
  m_tableSelectionDeadline->stop();
  m_tableSelectionTicket = 0; m_tableSelectionReceipt = false;
  m_tableSelectionCommand.clear();
  m_tableDistributeRowsState->observeTypedTableSelection(
      command, m_tableStack, m_tableRow, m_tableColumn, error.isEmpty());
  emit tableSelectionResult(m_epoch, ticket, error.isEmpty(), error);
  refreshTextContext();
}
int LibreOfficeWorker::currentSearchCaretPosition() const {
  auto *doc = m_document.get();
  if (!doc || !m_textContextKnown || m_nonTextContext ||
      m_graphicSelectionActive ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(doc, getA11yCaretPosition) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(doc, getSelectionType))
    return -1;
  const int position = doc->pClass->getA11yCaretPosition(doc);
  if (position < 0 ||
      (m_contextNeedsParagraph && position != m_searchCaretPosition))
    return -1;
  const auto selectionType = doc->pClass->getSelectionType(doc);
  return selectionType == LOK_SELTYPE_NONE || selectionType == LOK_SELTYPE_TEXT
      ? position : -1;
}
void LibreOfficeWorker::invalidateTableTextContext(
    int retainedSearchCaret, bool preserveSelectionAnchor) {
  if (!preserveSelectionAnchor)
    m_tableDistributeRowsState->clearSelectionTracking();
  if (!m_tableFocusObserved)
    return;
  // Keep this conservative until close: Core can omit table exit/focus
  // notifications after history restores. No cell text is synthesized.
  m_contextNeedsParagraph = true;
  m_searchCaretPosition = retainedSearchCaret;
  emit textContext(m_epoch, {}, -1);
}
void LibreOfficeWorker::replaceTextContext(const QString &expected, int cursor,
                                           int from, int length,
                                           const QString &commit,
                                           quint64 intent) {
  auto *d = m_document.get();
  QString error;
  if (m_bookmarkState->navigationTicket) {
    error = "Bookmark navigation is still pending";
  } else if (m_contextNeedsParagraph) {
    error = "Native paragraph context is unavailable after table navigation";
  } else if (!d || !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, removeTextContext)) {
    error = "Runtime does not support validated text replacement";
  } else {
    char *raw = d->pClass->getA11yFocusedParagraph(d);
    const auto paragraph =
        QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object();
    free(raw);
    const auto text = paragraph.value("content").toString();
    const int position = d->pClass->getA11yCaretPosition(d);
    const qint64 start = qint64(cursor) + from, end = start + length;
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
        d->pClass->getSelectionType(d) != LOK_SELTYPE_NONE ||
        text != expected || position != cursor || m_composing ||
        paragraph.value("start").toVariant().toInt() !=
            paragraph.value("end").toVariant().toInt())
      error = "Document context changed before replacement; request rejected";
    else if (length < 0 || from > 0 || qint64(from) + length < 0 || start < 0 ||
             end > text.size())
      error = "Replacement range is outside supported cursor-adjacent context";
    else {
      for (qsizetype i = start; i < end; ++i)
        if (text.at(i).unicode() < 0x20 || text.at(i).unicode() >= 0x7f)
          error = "Unicode deletion requires an offset-aware Core API";
    }
    if (error.isEmpty()) {
      invalidateGraphicContext();
      d->pClass->removeTextContext(d, 0, -from, from + length);
      d->pClass->postWindowExtTextInputEvent(d, 0, LOK_EXT_TEXTINPUT,
                                             commit.toUtf8().constData());
      d->pClass->postWindowExtTextInputEvent(d, 0, LOK_EXT_TEXTINPUT_END, "");
    }
  }
  if (!error.isEmpty())
    emit editUnchanged(m_epoch, intent, "Replacement rejected before mutation");
  emit replacementResult(m_epoch, error);
  refreshTextContext();
}
void LibreOfficeWorker::setSelectionHandle(bool start, QPoint twips) {
  if (m_bookmarkState->navigationTicket)
    return;
  invalidateGraphicContext();
  invalidateTableTextContext();
  if (auto *d = m_document.get())
    d->pClass->setTextSelection(
        d, start ? LOK_SETTEXTSELECTION_START : LOK_SETTEXTSELECTION_END,
        twips.x(), twips.y());
}
void LibreOfficeWorker::close() {
  m_pointerMenu.reset();
  m_initialRulerStatePending = false;
  m_undoRedoHistoryRefreshPending = false;
  m_undoRedoHistoryGeneration = 0;
  m_historyInput = 0;
  // The bounded TOC adapter owns an asynchronous native dialog. Close it
  // before releasing the document so a stale dialog cannot survive an epoch.
  cancelTableOfContentsDialog();
  closeIndexEntryDialog();
  cancelTableCaptionDialog();
  cancelTableOfContentsEditDialog();
  cancelSectionRenameDialog();
  cancelSectionRemovalDialog();
  m_pageDeadline->stop(); m_pageTicket = 0; m_targetPage = m_physicalPages = m_currentPage = 0;
  m_nativeCaret = m_targetExtent = m_currentPageExtent = {}; m_pageBlocked = false;
  m_searchDeadline->stop();
  m_searchTicket = 0; m_searchText.clear(); m_searchSelected.clear(); m_searchPayload.clear();
  m_searchAll = false;
  m_searchReceipt = m_searchNotFound = m_searchBlocked = false;
  m_literalReplaceDeadline->stop();
  m_literalReplaceIntent = m_literalReplaceMatchTicket = 0;
  m_literalReplaceText.clear();
  m_literalReplaceSelected.clear(); m_literalReplaceExpectedSelection.clear();
  m_literalReplaceParagraphBefore.clear();
  m_literalReplaceRectangle = {};
  m_literalReplaceUndoBefore = m_literalReplaceRedoBefore = -1;
  m_literalReplaceReceipt = m_literalReplaceReceiptSuccess =
      m_literalReplaceNotFound = false;
  m_literalReplaceMatchCase = false;
  m_literalReplaceMatchDiacritics = false;
  m_literalReplaceRegularExpression = false;
  m_literalReplaceBlocked = m_literalReplaceAll =
      m_literalReplaceFinishQueued = false;
  m_tableSelectionDeadline->stop();
  m_tableSelectionTicket = 0; m_tableSelectionReceipt = false;
  m_tableSelectionCommand.clear();
  m_splitCellDeadline->stop();
  m_splitCellAmount = 0;
  m_splitCellHorizontal = true;
  m_splitCellProportional = false;
  m_splitCellIntent = m_splitCellContextGeneration = 0;
  m_splitCellUndoBefore = m_splitCellRedoBefore = m_splitCellCursorBefore =
      m_splitCellSelectionBefore = -1;
  m_splitCellParagraphBefore.clear();
  m_tableBorderDeadline->stop();
  m_tableBorderPreset.clear();
  m_tableBorderIntent = m_tableBorderContextGeneration = 0;
  m_tableBorderUndoBefore = m_tableBorderRedoBefore =
      m_tableBorderCursorBefore = m_tableBorderSelectionBefore = -1;
  m_tableBorderParagraphBefore.clear();
  m_tableCellBackgroundDeadline->stop();
  m_tableCellBackgroundColor.clear();
  m_tableCellBackgroundIntent = m_tableCellBackgroundContextGeneration = 0;
  m_tableCellBackgroundUndoBefore = m_tableCellBackgroundRedoBefore =
      m_tableCellBackgroundCursorBefore =
          m_tableCellBackgroundSelectionBefore = -1;
  m_tableCellBackgroundParagraphBefore.clear();
  m_tableCellVerticalAlignmentDeadline->stop();
  m_tableCellVerticalAlignment.clear();
  m_tableCellVerticalAlignmentIntent =
      m_tableCellVerticalAlignmentContextGeneration = 0;
  m_tableCellVerticalAlignmentUndoBefore =
      m_tableCellVerticalAlignmentRedoBefore =
          m_tableCellVerticalAlignmentCursorBefore =
              m_tableCellVerticalAlignmentSelectionBefore = -1;
  m_tableCellVerticalAlignmentParagraphBefore.clear();
  m_tableToTextDeadline->stop();
  m_tableToTextDelimiter.clear();
  m_tableToTextIntent = m_tableToTextContextGeneration = 0;
  m_tableToTextUndoBefore = m_tableToTextRedoBefore = -1;
  m_tableToTextReceiptObserved = false;
  m_textToTableDeadline->stop();
  m_textToTableSelectionSha256.clear();
  m_textToTableSelectionUtf8Bytes = -1;
  m_textToTableIntent = m_textToTableContextGeneration = 0;
  m_textToTableUndoBefore = m_textToTableRedoBefore = -1;
  m_textToTableParagraphBefore.clear();
  m_textToTableReceiptObserved = false;
  cancelSortDialog();
  m_sortDeadline->stop();
  m_sortMode.clear();
  m_sortDescending = false;
  m_sortSelectionSha256.clear();
  m_sortSelectionUtf8Bytes = -1;
  m_sortIntent = m_sortContextGeneration = 0;
  m_sortUndoBefore = m_sortRedoBefore = -1;
  m_sortParagraphBefore.clear();
  m_sortWindowId = 0;
  m_sortResponseSent = m_sortDialogClosed =
      m_sortConfigurationSent = m_sortDirectionObserved =
          m_sortFinishQueued = false;
  cancelWordCountDialog();
  m_wordCount->reset();
  cancelSpellingDialog();
  m_spellingState->reset();
  cancelThesaurusDialog();
  m_thesaurusState->reset();
  cancelDocumentPropertiesDialog();
  m_documentPropertiesDeadline->stop();
  m_documentPropertiesTicket = m_documentPropertiesIntent =
      m_documentPropertiesContextGeneration = 0;
  m_documentPropertiesUndoBefore = m_documentPropertiesRedoBefore = -1;
  m_documentPropertiesWindowId = 0;
  m_documentPropertiesData.clear();
  m_documentPropertiesExpected.clear();
  m_documentPropertiesValues.clear();
  m_documentPropertiesReadingBack = false;
  m_documentPropertiesMutationStarted =
      m_documentPropertiesResponseSent = m_documentPropertiesDialogClosed =
          m_documentPropertiesFinishQueued = false;
  cancelParagraphIndentDialog();
  m_paragraphIndentState->reset();
  cancelPageColumnsDialog();
  m_tableLayoutState->reset();
  m_tableSplitState->reset();
  m_tableDistributeRowsState->resetAll();
  m_pageColumnsState->reset();
  cancelCharacterFormatDialog();
  m_characterFormatState->reset();
  m_tableStack.clear(); m_tableRow = m_tableColumn = -1;
  m_tableContextGeneration = 0;
  m_composing = false;
  m_nonTextContext = false;
  m_graphicSelectionKnown = m_graphicSelectionActive = false;
  m_imageWrapDeadline->stop();
  m_imageWrapCommand.clear();
  m_imageWrapId.clear();
  m_imageWrapIntent = m_imageWrapGeneration = m_imageWrapEpoch = 0;
  m_imageWrapUndoBefore = m_imageWrapRedoBefore = -1;
  m_imageReplacementDeadline->stop();
  m_imageReplacementId.clear();
  m_imageReplacementIntent = m_imageReplacementGeneration =
      m_imageReplacementEpoch = 0;
  m_imageReplacementUndoBefore = m_imageReplacementRedoBefore =
      m_imageReplacementCaretBefore = m_imageReplacementSelectionBefore = -1;
  m_imageReplacementParagraphBefore.clear();
  m_imageReplacementReceipt = false;
  m_imageResizeDeadline->stop();
  m_imageResizeId.clear();
  m_imageResizeIntent = m_imageResizeGeneration = m_imageResizeEpoch = 0;
  m_imageResizeHandle = 0;
  m_imageResizeStart = m_imageResizeEnd = {};
  m_imageResizeBoundsBefore = {};
  m_imageResizeUndoBefore = m_imageResizeRedoBefore = -1;
  invalidateGraphicContext();
  m_imageWrapEnabled.clear();
  m_imageArrangeState->resetAll();
  m_imageAlignState->resetAll();
  m_documentReadOnly = false;
  m_imageViewWritable = m_imageViewWritableKnown = m_pageBreakEnabled = false;
  m_noteCommandsEnabled.clear(); m_pendingNoteCommand.clear();
  m_noteIntent = m_noteContextGeneration = 0;
  m_noteUndoBefore = m_noteCursorBefore = -1;
  m_noteSelectionBefore = -1;
  m_noteParagraphBefore.clear();
  m_noteSelectionSha256.clear();
  m_noteSelectionUtf8Bytes = 0;
  m_noteReceipt = false;
  m_bookmarkState->resetAll();
  m_sectionState->resetAll();
  m_hyperlinkState->reset();
  m_hyperlinkState->enabled = false;
  m_textCaseDeadline->stop();
  m_textCaseCommand.clear();
  m_textCaseIntent = m_textCaseContextGeneration = 0;
  m_textCaseUndoBefore = m_textCaseCursorBefore =
      m_textCaseSelectionBefore = -1;
  m_textCaseParagraphBefore.clear();
  m_listActionDeadline->stop();
  m_listActionCommand.clear();
  m_listActionIntent = m_listActionContextGeneration = 0;
  m_listActionUndoBefore = m_listActionCursorBefore =
      m_listActionSelectionBefore = -1;
  m_listActionParagraphBefore.clear();
  m_listBulletObserved = m_listNumberingObserved = false;
  m_listBullet = m_listNumbering = false;
  m_listStructureState->resetAll();
  m_paragraphStyleDeadline->stop();
  m_nativeParagraphStyle.clear();
  m_pendingParagraphStyle.clear();
  m_nativeParagraphStyleObserved = false;
  m_paragraphStyleIntent = m_paragraphStyleContextGeneration = 0;
  m_paragraphStyleUndoBefore = m_paragraphStyleCursorBefore =
      m_paragraphStyleSelectionBefore = -1;
  m_paragraphStyleParagraphBefore.clear();
  m_paragraphStyleCreationDeadline->stop();
  m_pendingParagraphStyleCreation.clear();
  m_paragraphStyleCreationIntent =
      m_paragraphStyleCreationContextGeneration = 0;
  m_paragraphStyleCreationUndoBefore = m_paragraphStyleCreationRedoBefore =
      m_paragraphStyleCreationCursorBefore =
      m_paragraphStyleCreationSelectionBefore = -1;
  m_paragraphStyleCreationParagraphBefore.clear();
  m_paragraphStyleDeletionDeadline->stop();
  m_pendingParagraphStyleDeletion.clear();
  m_paragraphStyleDeletionIntent =
      m_paragraphStyleDeletionCatalogueGeneration = 0;
  m_paragraphStyleDeletionUndoBefore =
      m_paragraphStyleDeletionRedoBefore = -1;
  m_languageDeadline->stop();
  m_languageScope.clear();
  m_languageName.clear();
  m_nativeLanguageStatus.clear();
  m_languageIntent = m_languageContextGeneration = 0;
  m_languageUndoBefore = m_languageCursorBefore =
      m_languageSelectionBefore = -1;
  m_languageParagraphBefore.clear();
  m_languageStatusObserved = false;
  m_specialCharacterDeadline->stop();
  m_specialCharacterSymbols.clear();
  m_specialCharacterFontName.clear();
  m_specialCharacterExpectedAfter.clear();
  m_specialCharacterIntent = m_specialCharacterContextGeneration = 0;
  m_specialCharacterUndoBefore = m_specialCharacterCursorBefore =
      m_specialCharacterSelectionBefore = -1;
  m_specialCharacterParagraphBefore.clear();
  m_specialCharacterFinishQueued = false;
  m_insertDocumentDeadline->stop();
  m_insertDocumentSourceName.clear();
  m_insertDocumentIntent = 0;
  m_insertDocumentUndoBefore = m_insertDocumentRedoBefore =
      m_insertDocumentCursorBefore = m_insertDocumentSelectionBefore = -1;
  m_insertDocumentParagraphBefore.clear();
  m_insertDocumentFinishQueued = false;
  m_insertDocumentSnapshot.reset();
  m_tableOfContentsDeadline->stop();
  m_tableOfContentsEnabled = false;
  m_tableOfContentsIntent = m_tableOfContentsContextGeneration = 0;
  m_tableOfContentsWindowId = 0;
  m_tableOfContentsUndoBefore = m_tableOfContentsCursorBefore =
      m_tableOfContentsSelectionBefore = -1;
  m_tableOfContentsParagraphBefore.clear();
  m_tableOfContentsResponseSent = m_tableOfContentsDialogClosed =
      m_tableOfContentsFinishQueued = false;
  m_indexEntryState->reset();
  m_indexEntryState->enabled = false;
  m_tableCaptionDeadline->stop();
  m_tableCaptionEnabled = false;
  m_tableCaptionText.clear();
  m_tableCaptionGraphicId.clear();
  m_tableCaptionIntent = m_tableCaptionContextGeneration =
      m_tableCaptionTableContextGeneration = 0;
  m_tableCaptionGraphicGeneration = 0;
  m_tableCaptionImageTarget = false;
  m_tableCaptionWindowId = 0;
  m_tableCaptionUndoBefore = m_tableCaptionRedoBefore =
      m_tableCaptionCursorBefore = m_tableCaptionSelectionBefore = -1;
  m_tableCaptionParagraphBefore.clear();
  m_tableCaptionResponseSent = m_tableCaptionDialogClosed =
      m_tableCaptionFinishQueued = false;
  m_tableOfContentsUpdateDeadline->stop();
  m_tableOfContentsUpdateEnabled = false;
  m_tableOfContentsUpdateIntent =
      m_tableOfContentsUpdateContextGeneration = 0;
  m_tableOfContentsUpdateUndoBefore = m_tableOfContentsUpdateCursorBefore =
      m_tableOfContentsUpdateSelectionBefore = -1;
  m_tableOfContentsUpdateParagraphBefore.clear();
  m_tableOfContentsUpdateFinishQueued = false;
  m_fieldsUpdateDeadline->stop();
  m_fieldsUpdateIntent = 0;
  m_fieldsUpdateUndoBefore = m_fieldsUpdateRedoBefore = -1;
  m_fieldsUpdateFinishQueued = false;
  m_tableOfContentsRemovalDeadline->stop();
  m_tableOfContentsRemovalIntent =
      m_tableOfContentsRemovalContextGeneration = 0;
  m_tableOfContentsRemovalUndoBefore =
      m_tableOfContentsRemovalCursorBefore =
          m_tableOfContentsRemovalSelectionBefore = -1;
  m_tableOfContentsRemovalParagraphBefore.clear();
  m_tableOfContentsRemovalFinishQueued = false;
  m_tableOfContentsEditDeadline->stop();
  m_tableOfContentsEditTitle.clear();
  m_tableOfContentsEditIntent =
      m_tableOfContentsEditContextGeneration = 0;
  m_tableOfContentsEditWindowId = 0;
  m_tableOfContentsEditUndoBefore = m_tableOfContentsEditCursorBefore =
      m_tableOfContentsEditSelectionBefore = -1;
  m_tableOfContentsEditParagraphBefore.clear();
  m_tableOfContentsEditResponseSent = m_tableOfContentsEditDialogClosed =
      m_tableOfContentsEditFinishQueued = false;
  m_formulaObjectDeadline->stop();
  m_formulaObjectIntent = m_formulaObjectContextGeneration = 0;
  m_formulaObjectUndoBefore = m_formulaObjectCursorBefore =
      m_formulaObjectSelectionBefore = -1;
  m_formulaObjectParagraphBefore.clear();
  m_formulaObjectFinishQueued = false;
  m_formulaObjectEditorActive = false;
  m_referenceState->reset();
  m_referenceState->enabled = false;
  m_commentDeadline->stop();
  m_commentEnabled = false;
  m_pendingCommentText.clear(); m_pendingCommentAuthor.clear();
  m_commentIntent = m_commentContextGeneration = 0;
  m_commentUndoBefore = m_commentCursorBefore =
      m_commentSelectionBefore = -1;
  m_commentParagraphBefore.clear();
  m_commentNavigationDeadline->stop();
  m_commentCatalogue.clear();
  m_commentCatalogueGeneration = 0;
  m_commentCatalogueError.clear();
  m_commentCatalogueRefreshPending = false;
  m_commentCatalogueRefreshAgain = false;
  m_commentNavigationTicket = m_commentNavigationGeneration = 0;
  m_commentNavigationId.clear();
  m_commentNavigationTarget = {};
  m_commentNavigationUndoBefore = m_commentNavigationRedoBefore = -1;
  m_commentDeletionDeadline->stop();
  m_commentDeletionIntent = m_commentDeletionGeneration = 0;
  m_commentDeletionId.clear();
  m_commentDeletionCallbackAction.clear();
  m_commentDeletionCallbackId.clear();
  m_commentDeletionReceiptObserved = false;
  m_commentDeletionUndoBefore = m_commentDeletionRedoBefore = -1;
  m_commentDeletionCatalogueBefore.clear();
  m_redlineNavigationDeadline->stop();
  m_redlineCatalogue.clear();
  m_redlineCatalogueGeneration = 0;
  m_redlineCatalogueRefreshPending = false;
  m_redlineCatalogueRefreshAgain = false;
  m_redlineNavigationTicket = m_redlineNavigationGeneration = 0;
  m_redlineNavigationId.clear();
  m_redlineNavigationTarget = {};
  m_nativeTextSelection = {};
  m_currentRedlineId.clear();
  m_redlineNavigationUndoBefore = m_redlineNavigationRedoBefore = -1;
  m_redlineDecisionState->reset();
  m_trackedChangesVisibilityDeadline->stop();
  m_trackedChangesVisibilityTicket = 0;
  m_trackedChangesVisibilityKnown = false;
  m_trackedChangesVisible = m_trackedChangesVisibilityTarget = false;
  m_trackedChangesVisibilityUndoBefore =
      m_trackedChangesVisibilityRedoBefore = -1;
  m_trackedChangesVisibilityCatalogueBefore.clear();
  m_formattingMarksDeadline->stop();
  m_formattingMarksTicket = 0;
  m_formattingMarksKnown = false;
  m_formattingMarksVisible = m_formattingMarksTarget = false;
  m_formattingMarksUndoBefore = m_formattingMarksRedoBefore = -1;
  m_viewLayoutState->reset();
  m_selectionModeState->resetAll();
  m_onlineAutoFormatState->resetAll();
  m_tableSplitState->reset();
  m_spellOnlineDeadline->stop();
  m_spellOnlineTicket = 0;
  m_spellOnlineKnown = false;
  m_spellOnlineEnabled = m_spellOnlineTarget = false;
  m_spellOnlineUndoBefore = m_spellOnlineRedoBefore = -1;
  m_formatPaintbrushStateDeadline->stop();
  m_formatPaintbrushApplyDeadline->stop();
  m_formatPaintbrushTicket = m_formatPaintbrushIntent = 0;
  m_formatPaintbrushKnown = m_formatPaintbrushActive =
      m_formatPaintbrushTarget = m_formatPaintbrushMouseReleased = false;
  m_formatPaintbrushUndoBefore = m_formatPaintbrushRedoBefore = -1;
  m_textContextKnown = false;
  m_lastCurrentFieldUpdateTicket = 0;
  m_tableFocusObserved = m_contextNeedsParagraph = false;
  m_searchCaretPosition = -1;
  m_tableCommandsEnabled.clear();
  m_documentPath.clear();
  m_document.reset();
  m_insertGraphicSnapshot.reset();
}
void LibreOfficeWorker::closeAfterEmbeddedEditor(
    std::function<void()> completion) {
  if (m_formulaObjectEditorActive && m_document && m_loopRunning) {
    // postKeyEvent queues native work. Put the actual destruction at the
    // front of our operation queue while preserving Close-before-following-
    // Open message order.
    m_formulaObjectEditorActive = false;
    m_document->pClass->postKeyEvent(m_document.get(), LOK_KEYEVENT_KEYINPUT,
                                     0, 1281);
    m_operations.push_front(
        [this, completion = std::move(completion)]() mutable {
          close();
          if (completion)
            completion();
        });
    // Keep the continuation ahead of a following Open message, but give VCL
    // two loop returns: one for Escape and one for the focus/callback flush.
    m_operations.push_front([] {});
    return;
  }
  close();
  if (completion)
    completion();
}
void LibreOfficeWorker::paint(const QList<TileRequest> &requests, quint64 epoch,
                              quint64 ticket, quint64 revision) {
  if (!m_document || epoch != m_epoch)
    return emit tiles(epoch, ticket, revision, {}, 0);
  QElapsedTimer clock;
  clock.start();
  TileBatch result;
  if (requests.size() > MaximumBatchTiles) {
    emit failed(epoch, "Paint batch tile count exceeds limit");
    emit tiles(epoch, ticket, revision, {}, 0);
    return;
  }
  qint64 budget = 0;
  for (const auto &r : requests) {
    const auto bytes = tileBytes(r.pixels);
    if (bytes < 0 || r.key.isEmpty() || r.key.size() > 256 ||
        r.twips.width() < 1 || r.twips.height() < 1 ||
        (budget += bytes) > TileBatchBytes) {
      emit failed(epoch, "Rejected oversized or malformed paint batch");
      emit tiles(epoch, ticket, revision, {}, 0);
      return;
    }
  }
  auto *d = m_document.get();
  for (const auto &r : requests) {
    if (m_latest->load() != ticket)
      break;
    QImage image(r.pixels, QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
      emit failed(epoch, "Tile image allocation failed");
      break;
    }
    // Writer's tiled renderer leaves the surrounding workspace transparent.
    // Preserve it so the view background can show outside the actual pages.
    image.fill(Qt::transparent);
    d->pClass->paintTile(d, image.bits(), r.pixels.width(), r.pixels.height(),
                         r.twips.x(), r.twips.y(), r.twips.width(),
                         r.twips.height());
    if (d->pClass->getTileMode(d) == LOK_TILEMODE_RGBA)
      image = image.rgbSwapped();
    result.push_back({r.key, image});
  }
  // The public state is zeroed before Writer has laid out its first viewport.
  // A completed real tile paint is the earliest reliable fallback point.
  publishInitialRulerState();
  emit tiles(epoch, ticket, revision, result, clock.nsecsElapsed() / 1e6);
}
int LibreOfficeWorker::historyCount(bool redo) const {
  if (!m_document)
    return -1;
  char *raw = m_document->pClass->getCommandValues(
      m_document.get(), redo ? ".uno:RedoCount" : ".uno:UndoCount");
  bool valid = false;
  const int count = QByteArray(raw ? raw : "").trimmed().toInt(&valid);
  free(raw);
  return valid ? count : -1;
}
// Only the pinned single-owner Kit calls this after key or text paste
// returns on the dispatch thread. This identifies the read boundary,
// not a successful edit, a save receipt or a threaded Kit barrier.
void LibreOfficeWorker::finishHistoryInput(quint64 intent) {
  if (!intent || !m_document)
    return;
  // A successful paste can leave the tile and selection streams silent.
  // Re-read from Writer after this input, without inferring its outcome.
  scheduleCountSnapshot();
  m_historyInput = intent;
  scheduleUndoRedoHistoryRefresh();
}
void LibreOfficeWorker::scheduleUndoRedoHistoryRefresh() {
  if (m_undoRedoHistoryRefreshPending || !m_document)
    return;
  m_undoRedoHistoryRefreshPending = true;
  const auto epoch = m_epoch;
  enqueue([this, epoch] {
    m_undoRedoHistoryRefreshPending = false;
    if (m_document && m_epoch == epoch)
      refreshUndoRedoHistory();
  });
}
void LibreOfficeWorker::refreshUndoRedoHistory() {
  if (!m_document)
    return;
  auto values = [this](const char *command) {
    char *raw = m_document->pClass->getCommandValues(m_document.get(), command);
    const QByteArray result(raw ? raw : "");
    free(raw);
    return result;
  };
  const int undoCount = historyCount(false);
  const int redoCount = historyCount(true);
  const auto history = parseUndoRedoHistory(
      values(".uno:Undo"), values(".uno:Redo"), undoCount, redoCount);
  emit undoRedoHistory(m_epoch, ++m_undoRedoHistoryGeneration,
                       history.undo, history.redo, history.error, m_historyInput);
}
QByteArray LibreOfficeWorker::paragraphSnapshot() const {
  if (!m_document || m_contextNeedsParagraph ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getA11yFocusedParagraph))
    return {};
  char *raw = m_document->pClass->getA11yFocusedParagraph(m_document.get());
  const QByteArray snapshot(raw ? raw : "");
  free(raw);
  return snapshot;
}
void LibreOfficeWorker::command(const QString &uno, const QByteArray &args,
                                quint64 intent, bool validatedPageBreak,
                                bool validatedAutomaticContent,
                                const QString &text, int cursor,
                                bool validatedFieldsUpdate, int anchor,
                                quint64 contextGeneration,
                                bool validatedPlainTextContentControl) {
  if (!isWellFormedUnoCommand(uno, args)) {
    emit editUnchanged(m_epoch, intent, "Malformed UNO command rejected");
    return;
  }
  if (m_bookmarkState->navigationTicket) {
    if (intent)
      emit editUnchanged(m_epoch, intent,
                         "Bookmark navigation is still pending");
    return;
  }
  if (m_listStructureState->pending()) {
    if (intent)
      emit editUnchanged(m_epoch, intent,
                         "List structure action is still pending");
    return;
  }
  if (m_tableDistributeRowsState->pending()) {
    if (intent)
      emit editUnchanged(m_epoch, intent,
                         "Distribute Rows Evenly is still pending");
    return;
  }
  const QString lowered = uno.toLower();
#ifdef LM_STOCK_LOK26
  // Other typed-only dialogs are denied below on both ABIs. Close the
  // remaining raw routes on a runtime without JSDialog or a poll barrier.
  if (lowered == ".uno:wordcountdialog" || lowered == ".uno:fontdialog" ||
      lowered == ".uno:paragraphdialog" || lowered == ".uno:setdocumentproperties" ||
      lowered == ".uno:spellingandgrammardialog" ||
      lowered == ".uno:insertobjectstarmath") {
    emit editUnchanged(m_epoch, intent,
                       tr("This runtime does not support this native editor."));
    return;
  }
#endif
  if (lowered == ".uno:insertdoc") {
    emit editUnchanged(m_epoch, intent,
                       "Text from File requires the typed API");
    return;
  }
  if (lowered == ".uno:openhyperlinkoncursor" && !args.isEmpty()) {
    emit editUnchanged(m_epoch, intent,
                       "Open Hyperlink does not accept arguments");
    return;
  }
  if ((lowered == ".uno:shadowed" || lowered == ".uno:outlinefont") &&
      (!args.isEmpty() || m_documentReadOnly ||
       (m_imageViewWritableKnown && !m_imageViewWritable))) {
    if (intent)
      emit editUnchanged(
          m_epoch, intent,
          !args.isEmpty()
              ? "Character shadow and outline toggles do not accept arguments"
              : "Character shadow and outline toggles require a writable document");
    return;
  }
  if (lowered == ".uno:saveacopy") {
    emit editUnchanged(m_epoch, intent,
                       "Save a Copy requires the typed Save a Copy API");
    return;
  }
  if (lowered == ".uno:reload") {
    emit editUnchanged(m_epoch, intent,
                       "Reload requires a typed document replacement API");
    return;
  }
  if (lowered == ".uno:formatcolumns") {
    emit editUnchanged(m_epoch, intent,
                       "Page columns require the typed API");
    return;
  }
  if (lowered == ".uno:repeat") {
    emit editUnchanged(m_epoch, intent,
                       "Repeat requires an observable native repeat target");
    return;
  }
  if (lowered == ".uno:formatpaintbrush") {
    emit editUnchanged(m_epoch, intent,
                       "Clone Formatting requires the typed state API");
    return;
  }
  if (lowered == ".uno:spellonline") {
    emit editUnchanged(m_epoch, intent,
                       "Automatic spellcheck requires the typed state API");
    return;
  }
  if (lowered == ".uno:onlineautoformat") {
    emit editUnchanged(
        m_epoch, intent,
        "Automatic formatting while typing requires the typed state API");
    return;
  }
  if (lowered == ".uno:thesaurusdialog" ||
      lowered == ".uno:thesaurusfromcontext") {
    emit editUnchanged(m_epoch, intent,
                       "Thesaurus requires the typed dialog API");
    return;
  }
  if (isTextCaseCommandCi(uno, lowered)) {
    emit editUnchanged(m_epoch, intent,
                       "Text-case conversion requires the typed API");
    return;
  }
  if (isListActionCommandCi(uno, lowered)) {
    emit editUnchanged(m_epoch, intent,
                       "List management requires the typed API");
    return;
  }
  if (isListStructureCommandCi(uno, lowered)) {
    if (intent)
      emit editUnchanged(m_epoch, intent,
                         "Rejected raw list-structure command");
    emit listStructureResult(m_epoch, intent, 0, uno, false, false,
                             "Use the validated list-structure API");
    return;
  }
  if (lowered == ".uno:styleupdatebyexample") {
    emit editUnchanged(m_epoch, intent,
                       "Paragraph-style update requires the typed API");
    return;
  }
  if (lowered == ".uno:languagestatus") {
    emit editUnchanged(m_epoch, intent,
                       "Language selection requires the typed API");
    return;
  }
  if (lowered == ".uno:insertsymbol" || lowered == ".uno:charmapcontrol") {
    emit editUnchanged(m_epoch, intent,
                       "Special-character insertion requires the typed API");
    return;
  }
  if (lowered == ".uno:insertmultiindex") {
    emit editUnchanged(
        m_epoch, intent,
        "Table-of-contents insertion requires the typed dialog adapter");
    return;
  }
  if (lowered == ".uno:insertindexesentry") {
    emit editUnchanged(
        m_epoch, intent,
        "Index Entry insertion requires the typed selected-text API");
    return;
  }
  if (lowered == ".uno:updatecurindex") {
    emit editUnchanged(
        m_epoch, intent,
        "Table-of-contents update requires the typed current-index API");
    return;
  }
  if (lowered == ".uno:updatefields") {
    if (!validatedFieldsUpdate || uno != ".uno:UpdateFields" ||
        !args.isEmpty()) {
      emit editUnchanged(m_epoch, intent,
                         "Field update requires the typed API");
      return;
    }
    updateFields(m_epoch, intent);
    return;
  }
  if (lowered == ".uno:updateselectedfield") {
    emit editUnchanged(
        m_epoch, intent,
        "Update Selected Field requires the typed identity-correlated API");
    return;
  }
  if (lowered == ".uno:updateall" || lowered == ".uno:updatealllinks") {
    emit editUnchanged(
        m_epoch, intent,
        "Update All and external-link refresh require verified typed APIs");
    return;
  }
  if (lowered == ".uno:removetableof") {
    emit editUnchanged(
        m_epoch, intent,
        "Table-of-contents removal requires the typed current-index API");
    return;
  }
  if (lowered == ".uno:editcurindex") {
    emit editUnchanged(
        m_epoch, intent,
        "Table-of-contents edit requires the typed current-index API");
    return;
  }
  if (lowered == ".uno:gotopage") {
    emit editUnchanged(m_epoch, intent, "Page navigation requires the typed physical page API"); return;
  }
  if (lowered == ".uno:executesearch") {
    emit editUnchanged(m_epoch, intent, "Raw search/replace arguments require a separately verified API"); return;
  }
  if (lowered == ".uno:insertbookmark") {
    emit editUnchanged(m_epoch, intent,
                       "Bookmark insertion requires the typed bookmark API");
    return;
  }
  if (lowered == ".uno:gotomark") {
    emit editUnchanged(m_epoch, intent,
                       "Bookmark navigation requires the typed bookmark API");
    return;
  }
  if (lowered == ".uno:deletebookmark") {
    emit editUnchanged(m_epoch, intent,
                       "Bookmark deletion requires the typed bookmark API");
    return;
  }
  if (lowered == ".uno:reinstatetrackedchange" ||
      lowered == ".uno:reinstatetrackedchangetonext" ||
      lowered == ".uno:reinstatealltrackedchanges" ||
      lowered == ".uno:accepttrackedchange" ||
      lowered == ".uno:rejecttrackedchange" ||
      lowered == ".uno:accepttrackedchangetonext" ||
      lowered == ".uno:rejecttrackedchangetonext" ||
      lowered == ".uno:acceptalltrackedchanges" ||
      lowered == ".uno:rejectalltrackedchanges" ||
      lowered == ".uno:previoustrackedchange" ||
      lowered == ".uno:nexttrackedchange") {
    if (intent)
      emit editUnchanged(
          m_epoch, intent,
          "Tracked-change actions require the typed tracked-change API");
    return;
  }
  if (lowered == ".uno:converttabletotext") {
    emit editUnchanged(
        m_epoch, intent,
        "Table to Text requires the typed cell-context API");
    return;
  }
  if (lowered == ".uno:converttexttotable") {
    emit editUnchanged(
        m_epoch, intent,
        "Text to Table requires the typed native-selection API");
    return;
  }
  if (lowered == ".uno:converttabletext") {
    emit editUnchanged(
        m_epoch, intent,
        "Table conversion requires the typed native-context APIs");
    return;
  }
  if (lowered == ".uno:insertsection") {
    emit editUnchanged(m_epoch, intent,
                       "Section insertion requires the typed section API");
    return;
  }
  if (lowered == ".uno:editregion" || lowered == ".uno:editcurrentregion") {
    emit editUnchanged(m_epoch, intent,
                       "Section management requires the typed section API");
    return;
  }
  if (lowered == ".uno:hyperlinkdialog" || lowered == ".uno:sethyperlink") {
    emit editUnchanged(m_epoch, intent,
                       "Hyperlink insertion requires the typed hyperlink API");
    return;
  }
  if (lowered == ".uno:insertreferencefield" || lowered == ".uno:insertfield") {
    emit editUnchanged(m_epoch, intent,
                       "Cross-reference insertion requires the typed reference API");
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
    emit editUnchanged(
        m_epoch, intent,
        "Content Control command requires a verified typed API");
    return;
  }
  if (lowered == ".uno:insertplaintextcontentcontrol") {
    QString error;
    if (!validatedPlainTextContentControl ||
        uno != ".uno:InsertPlainTextContentControl")
      error = "Plain Text Content Control requires its typed API";
    else if (!args.isEmpty())
      error = "Plain Text Content Control does not accept arguments";
    else if (!contextGeneration ||
             !m_noteCommandsEnabled.contains(uno) ||
             !m_imageViewWritable || m_documentReadOnly || m_noteIntent)
      error = "Plain Text Content Control is unavailable in the current native context";
    else if (!m_tableStack.isEmpty())
      error = "Plain Text Content Control v1 requires an ordinary text selection outside a table";
    else if (const auto contextError =
                 textCaseContextError(text, cursor, anchor, m_epoch);
             !contextError.isEmpty())
      error = "The text selection changed before Plain Text Content Control insertion";
    QByteArray selectionSha256;
    int selectionUtf8Bytes = 0;
    if (error.isEmpty())
      error = boundedTextSelectionIdentity(m_document.get(),
                                           &selectionSha256,
                                           &selectionUtf8Bytes);
    if (!error.isEmpty()) {
      emit editUnchanged(m_epoch, intent, error);
      return;
    }
    m_pendingNoteCommand = uno;
    m_noteIntent = intent;
    m_noteContextGeneration = contextGeneration;
    m_noteUndoBefore = historyCount(false);
    m_noteParagraphBefore = paragraphSnapshot();
    m_noteCursorBefore =
        m_document->pClass->getA11yCaretPosition(m_document.get());
    m_noteSelectionBefore = m_document->pClass->getSelectionType(
        m_document.get());
    m_noteSelectionSha256 = selectionSha256;
    m_noteSelectionUtf8Bytes = selectionUtf8Bytes;
    m_noteReceipt = false;
    invalidateTableTextContext();
  }
  if (isTableSelectionCommandCi(uno, lowered)) {
    emit editUnchanged(m_epoch, intent,
                       "Table selection requires the typed cell-context API");
    return;
  }
  if (isSplitTableCellCommandCi(uno, lowered)) {
    emit editUnchanged(m_epoch, intent,
                       "Split Cells requires the typed cell-context API");
    return;
  }
  if (isSplitTableCommandCi(uno, lowered)) {
    emit editUnchanged(m_epoch, intent,
                       "Split Table requires the typed cell-context API");
    return;
  }
  if (lowered == ".uno:setborderstyle" || lowered == ".uno:tabledialog") {
    emit editUnchanged(m_epoch, intent,
                       "Table Borders requires the typed cell-context API");
    return;
  }
  if (lowered == ".uno:tablecellbackgroundcolor") {
    emit editUnchanged(
        m_epoch, intent,
        "Cell Background requires the typed cell-context API");
    return;
  }
  if (isTableCellVerticalAlignmentCommandCi(uno, lowered)) {
    emit editUnchanged(
        m_epoch, intent,
        "Cell vertical alignment requires the typed cell-context API");
    return;
  }
  if (isTableDistributeRowsCommandCi(uno, lowered)) {
    emit editUnchanged(
        m_epoch, intent,
        "Distribute Rows Evenly requires the typed table-context API");
    return;
  }
  if (isTableDistributeColumnsCommandCi(uno, lowered)) {
    emit editUnchanged(
        m_epoch, intent,
        "Distribute Columns Evenly is disabled (PARKED native Undo defect)");
    return;
  }
  if (isTableMergeCommandCi(uno, lowered)) {
    emit editUnchanged(
        m_epoch, intent,
        "Merge Table is disabled (PARKED native modal and Undo blocker)");
    return;
  }
  if (lowered == ".uno:insertcaptiondialog") {
    emit editUnchanged(
        m_epoch, intent,
        "Caption insertion requires the typed dialog API");
    return;
  }
  if (lowered == ".uno:sortdialog" || lowered == ".uno:tablesort") {
    emit editUnchanged(
        m_epoch, intent,
        "Sort requires the typed Sort API");
    return;
  }
  if (lowered == ".uno:insertpagebreak") {
    auto error = (!validatedPageBreak || uno != ".uno:InsertPagebreak" ||
                  !args.isEmpty() || !m_pageBreakEnabled ||
                  !m_imageViewWritable)
        ? QString("Page break requires its validated writable native text context")
        : insertionContextError(text, cursor, m_epoch);
    if (!error.isEmpty()) { emit editUnchanged(m_epoch, intent, error); return; }
    invalidateTableTextContext();
  }
  if (lowered == ".uno:insertlinebreak" ||
      lowered == ".uno:insertcolumnbreak" ||
      lowered == ".uno:insertnonbreakingspace" ||
      lowered == ".uno:inserthardhyphen" ||
      lowered == ".uno:insertsofthyphen" ||
      lowered == ".uno:insertpagenumberfield" ||
      lowered == ".uno:insertpagecountfield" ||
      lowered == ".uno:insertdatefield" ||
      lowered == ".uno:inserttitlefield" ||
      lowered == ".uno:insertfootnote" ||
      lowered == ".uno:insertendnote") {
    const bool canonicalAutomaticContent =
        uno == ".uno:InsertLinebreak" || uno == ".uno:InsertColumnBreak" ||
        uno == ".uno:InsertNonBreakingSpace" ||
        uno == ".uno:InsertHardHyphen" || uno == ".uno:InsertSoftHyphen" ||
        uno == ".uno:InsertPageNumberField" ||
        uno == ".uno:InsertPageCountField" || uno == ".uno:InsertDateField" ||
        uno == ".uno:InsertTitleField" || uno == ".uno:InsertFootnote" ||
        uno == ".uno:InsertEndnote";
    const bool nativeAvailability = uno == ".uno:InsertLinebreak" ||
                                    uno == ".uno:InsertNonBreakingSpace" ||
                                    uno == ".uno:InsertHardHyphen" ||
                                    uno == ".uno:InsertSoftHyphen" ||
                                    m_noteCommandsEnabled.contains(uno);
    QString error;
    if (!validatedAutomaticContent || !canonicalAutomaticContent)
      error = "Automatic content insertion requires its typed API";
    else if (!args.isEmpty())
      error = "Automatic content insertion does not accept unverified arguments";
    else if (!nativeAvailability)
      error = "Automatic content insertion is unavailable in the native command state";
    else if (m_documentReadOnly)
      error = "Automatic content insertion requires a writable document";
    else if (uno != ".uno:InsertLinebreak" &&
             uno != ".uno:InsertNonBreakingSpace" &&
             uno != ".uno:InsertHardHyphen" &&
             uno != ".uno:InsertSoftHyphen" && !m_imageViewWritable)
      error = "Automatic content insertion requires a verified writable native view";
    else if (m_noteIntent)
      error = "Another automatic content insertion is still pending";
    else
      error = insertionContextError(text, cursor, m_epoch);
    if (!error.isEmpty()) { emit editUnchanged(m_epoch, intent, error); return; }
    m_pendingNoteCommand = uno;
    m_noteIntent = intent;
    m_noteUndoBefore = historyCount(false);
    m_noteParagraphBefore = paragraphSnapshot();
    m_noteCursorBefore = m_document->pClass->getA11yCaretPosition(m_document.get());
    m_noteSelectionBefore = LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
        ? m_document->pClass->getSelectionType(m_document.get()) : -1;
    invalidateTableTextContext();
  }
  if (isImageWrapCommandCi(uno, lowered)) {
    emit editUnchanged(m_epoch, intent, "Image wrapping requires its validated object token");
    emit imageWrapRejected(m_epoch, intent, "Use the validated image wrap API");
    return;
  }
  if (isImageAnchorCommandCi(uno, lowered)) {
    if (intent) emit editUnchanged(m_epoch, intent,
                                   "Rejected raw image-anchor command");
    emit imageAnchorResult(m_epoch, intent, m_graphicGeneration,
                           m_writerGraphicId, uno, false,
                           "Use the validated image anchor API");
    return;
  }
  if (isImageArrangeCommandCi(uno, lowered)) {
    if (intent) emit editUnchanged(m_epoch, intent,
                                   "Rejected raw image-arrange command");
    emit imageArrangeResult(m_epoch, intent, m_graphicGeneration,
                            m_writerGraphicId, uno, false, false,
                            "Use the validated image arrange API");
    return;
  }
  if (isImageAlignCommandCi(uno, lowered)) {
    if (intent) emit editUnchanged(m_epoch, intent,
                                   "Rejected raw image-align command");
    emit imageAlignResult(m_epoch, intent, m_graphicGeneration,
                          m_writerGraphicId, uno, false, false,
                          "Use the validated image align API");
    return;
  }
  if (lowered == ".uno:changepicture" || lowered == ".uno:insertgraphic") {
    if (intent)
      emit editUnchanged(m_epoch, intent,
                         "Rejected raw image insertion/replacement command");
    return;
  }
  invalidateGraphicContext();
  if (isTableStructureCommandCi(uno, lowered)) {
    emit editUnchanged(m_epoch, intent, "Table structure requires a validated text snapshot");
    emit tableStructureRejected(m_epoch, intent, "Use the validated table action API");
    return;
  }
  if ((lowered == ".uno:undo" || lowered == ".uno:redo") &&
      historyCount(lowered == ".uno:redo") == 0) {
    emit editUnchanged(m_epoch, intent, "Native undo/redo history is empty");
    return;
  }
  if (lowered == ".uno:undo" || lowered == ".uno:redo" ||
      lowered.startsWith(".uno:goto") || lowered.startsWith(".uno:jumpto") ||
      lowered.startsWith(".uno:select"))
    invalidateTableTextContext();
  if (auto *d = m_document.get()) {
    d->pClass->postUnoCommand(d, uno.toUtf8().constData(),
                              args.isEmpty() ? nullptr : args.constData(),
                              uno != ".uno:InsertLinebreak" &&
                                  uno != ".uno:InsertColumnBreak" &&
                                  uno != ".uno:InsertNonBreakingSpace" &&
                                  uno != ".uno:InsertHardHyphen" &&
                                  uno != ".uno:InsertSoftHyphen");
    // In the pinned unipoll stage these notified Writer slots dispatch
    // synchronously. Read the actual projection before the next operation
    // can observe the new selection with the previous paragraph. This read
    // does not acknowledge a mutation or override a table focus veto.
    if (d == m_document.get() &&
        (lowered == ".uno:undo" || lowered == ".uno:redo" ||
         lowered == ".uno:selectall"))
      refreshTextContext();
  }
  if ((uno == ".uno:InsertLinebreak" ||
       uno == ".uno:InsertColumnBreak" ||
       uno == ".uno:InsertNonBreakingSpace" ||
       uno == ".uno:InsertHardHyphen" ||
       uno == ".uno:InsertSoftHyphen") &&
      m_noteIntent && m_document) {
    const auto epoch = m_epoch;
    const auto pendingIntent = m_noteIntent;
    enqueue([this, epoch, pendingIntent] {
      if (m_epoch == epoch && m_noteIntent == pendingIntent &&
          (m_pendingNoteCommand == ".uno:InsertLinebreak" ||
           m_pendingNoteCommand == ".uno:InsertColumnBreak" ||
           m_pendingNoteCommand == ".uno:InsertNonBreakingSpace" ||
           m_pendingNoteCommand == ".uno:InsertHardHyphen" ||
           m_pendingNoteCommand == ".uno:InsertSoftHyphen"))
        finishInlineInsertion();
    });
  }
}

void LibreOfficeWorker::finishPlainTextContentControl(const QString &error) {
  if (!m_noteIntent ||
      m_pendingNoteCommand != ".uno:InsertPlainTextContentControl" ||
      !m_document)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_noteIntent;
  const auto generation = m_noteContextGeneration;
  QByteArray currentSha256;
  int currentUtf8Bytes = 0;
  const QString selectionError = boundedTextSelectionIdentity(
      m_document.get(), &currentSha256, &currentUtf8Bytes);
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const int selectionAfter =
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1;
  const bool inserted = error.isEmpty() && m_noteReceipt &&
      m_noteUndoBefore >= 0 && undoAfter == m_noteUndoBefore + 1 &&
      redoAfter == 0 && selectionAfter == LOK_SELTYPE_TEXT &&
      selectionError.isEmpty() && currentSha256 == m_noteSelectionSha256 &&
      currentUtf8Bytes == m_noteSelectionUtf8Bytes;
  const bool unchanged = !inserted && m_noteUndoBefore >= 0 &&
      undoAfter == m_noteUndoBefore &&
      m_document->pClass->getA11yCaretPosition(m_document.get()) ==
          m_noteCursorBefore &&
      selectionAfter == m_noteSelectionBefore &&
      paragraphSnapshot() == m_noteParagraphBefore;
  QString problem = error;
  if (!inserted && problem.isEmpty())
    problem =
        "LibreOffice did not confirm one reversible Plain Text Content Control insertion; unsaved state remains protected";
  m_noteIntent = m_noteContextGeneration = 0;
  m_pendingNoteCommand.clear();
  m_noteUndoBefore = m_noteCursorBefore = -1;
  m_noteSelectionBefore = -1;
  m_noteParagraphBefore.clear();
  m_noteSelectionSha256.clear();
  m_noteSelectionUtf8Bytes = 0;
  m_noteReceipt = false;
  const QJsonObject result{
      {"commandName", ".uno:InsertPlainTextContentControl"},
      {"success", inserted},
      {"wasModified", inserted},
      {"unchanged", unchanged},
      {"validatedPlainTextContentControl", true},
      {"generation", QString::number(generation)},
      {"error", problem}};
  emit callback(epoch, LOK_CALLBACK_UNO_COMMAND_RESULT,
                QJsonDocument(result).toJson(QJsonDocument::Compact));
  refreshTextContext();
}
void LibreOfficeWorker::finishInlineInsertion() {
  if (!m_noteIntent ||
      (m_pendingNoteCommand != ".uno:InsertLinebreak" &&
       m_pendingNoteCommand != ".uno:InsertColumnBreak" &&
       m_pendingNoteCommand != ".uno:InsertNonBreakingSpace" &&
       m_pendingNoteCommand != ".uno:InsertHardHyphen" &&
       m_pendingNoteCommand != ".uno:InsertSoftHyphen") ||
      !m_document)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_noteIntent;
  const auto command = m_pendingNoteCommand;
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const int cursorAfter =
      m_document->pClass->getA11yCaretPosition(m_document.get());
  const int selectionAfter =
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1;
  char *raw = LIBREOFFICEKIT_DOCUMENT_HAS(
                  m_document.get(), getA11yFocusedParagraph)
                  ? m_document->pClass->getA11yFocusedParagraph(
                        m_document.get())
                  : nullptr;
  const QByteArray paragraphAfter(raw ? raw : "");
  free(raw);
  const bool historyInserted = m_noteUndoBefore >= 0 &&
      undoAfter == m_noteUndoBefore + 1 && redoAfter == 0 &&
      selectionAfter == m_noteSelectionBefore;
  const bool inserted = historyInserted &&
      (command == ".uno:InsertColumnBreak" ||
       (command == ".uno:InsertTitleField" &&
        cursorAfter > m_noteCursorBefore &&
        !paragraphAfter.isEmpty() && paragraphAfter != m_noteParagraphBefore) ||
       (cursorAfter == m_noteCursorBefore + 1 &&
        !paragraphAfter.isEmpty() && paragraphAfter != m_noteParagraphBefore));
  const bool unchanged = command != ".uno:InsertNonBreakingSpace" &&
      command != ".uno:InsertHardHyphen" &&
      command != ".uno:InsertSoftHyphen" &&
      m_noteUndoBefore >= 0 &&
      undoAfter == m_noteUndoBefore &&
      cursorAfter == m_noteCursorBefore &&
      selectionAfter == m_noteSelectionBefore &&
      paragraphAfter == m_noteParagraphBefore;
  if (!inserted && !unchanged)
    return; // Keep the dirty/pending fence for the existing timeout boundary.
  m_noteIntent = 0;
  m_pendingNoteCommand.clear();
  m_noteUndoBefore = m_noteCursorBefore = -1;
  m_noteSelectionBefore = -1;
  m_noteParagraphBefore.clear();
  if (unchanged) {
    emit editUnchanged(
        epoch, intent,
        QString("LibreOffice rejected %1 without changing the document")
            .arg(command));
    return;
  }
  const QJsonObject result{{"commandName", command},
                           {"success", true}, {"wasModified", true}};
  emit callback(epoch, LOK_CALLBACK_UNO_COMMAND_RESULT,
                QJsonDocument(result).toJson(QJsonDocument::Compact));
}
void LibreOfficeWorker::insertBookmark(const QString &name, const QString &expected,
                                       int cursor, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent, "Bookmark insertion rejected before mutation");
    emit bookmarkInsertionResult(epoch, intent, name, false, reason);
  };
  if (const auto error = bookmarkNameError(name); !error.isEmpty()) {
    reject(error); return;
  }
  if (!m_bookmarkState->enabled || !m_imageViewWritable || m_bookmarkState->intent ||
      m_bookmarkState->deletionIntent) {
    reject("Bookmark insertion is unavailable in the current native context"); return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch); !error.isEmpty()) {
    reject(error); return;
  }
  const auto command = bookmarkCatalogueCommand(name);
  const auto catalogue = parseBookmarkCatalogue(
      commandCatalogue(m_document.get(), command.constData()));
  if (!catalogue.error.isEmpty()) {
    reject(catalogue.error); return;
  }
  if (catalogue.names.contains(name)) {
    reject("A bookmark with this name already exists"); return;
  }
  m_bookmarkState->pendingName = name;
  m_bookmarkState->intent = intent;
  m_bookmarkState->receiptPending = false;
  m_bookmarkState->undoBefore = historyCount(false);
  m_bookmarkState->paragraphBefore = paragraphSnapshot();
  m_bookmarkState->cursorBefore = m_document->pClass->getA11yCaretPosition(m_document.get());
  m_bookmarkState->selectionBefore = LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
      ? m_document->pClass->getSelectionType(m_document.get()) : -1;
  invalidateTableTextContext();
  const auto arguments = bookmarkArguments(name);
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:InsertBookmark",
                                     arguments.constData(), true);
}
void LibreOfficeWorker::finishBookmarkInsertion() {
  if (!m_bookmarkState->intent || !m_document) return;
  const auto epoch = m_epoch;
  const auto intent = m_bookmarkState->intent;
  const auto name = m_bookmarkState->pendingName;
  const auto command = bookmarkCatalogueCommand(name);
  const auto catalogue = parseBookmarkCatalogue(
      commandCatalogue(m_document.get(), command.constData()));
  const auto decision = m_bookmarkState->resolveInsertion(
      catalogue.names, catalogue.error, historyCount(false),
      paragraphSnapshot(),
      m_document->pClass->getA11yCaretPosition(m_document.get()),
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1);
  if (decision.unchanged)
    emit editUnchanged(
        epoch, intent,
        "LibreOffice rejected bookmark insertion without changing the document");
  emit bookmarkInsertionResult(epoch, intent, name, decision.inserted,
                               decision.error);
  if (decision.inserted)
    scheduleBookmarkCatalogueRefresh();
}

void LibreOfficeWorker::refreshBookmarkCatalogue() {
  if (!m_document)
    return;
  const auto parsed = parseBookmarkCatalogue(commandCatalogue(
      m_document.get(), bookmarkCatalogueCommand().constData()));
  m_bookmarkState->catalogue = parsed.error.isEmpty() ? parsed.names : QStringList();
  ++m_bookmarkState->catalogueGeneration;
  emit bookmarkCatalogue(m_epoch, m_bookmarkState->catalogueGeneration,
                         m_bookmarkState->catalogue, parsed.error);
}

void LibreOfficeWorker::scheduleBookmarkCatalogueRefresh() {
  if (m_bookmarkState->catalogueRefreshPending) {
    m_bookmarkState->catalogueRefreshAgain = true;
    return;
  }
  const auto epoch = m_epoch;
  m_bookmarkState->catalogueRefreshPending = true;
  QMetaObject::invokeMethod(this, [this, epoch] {
    enqueue([this, epoch] {
      m_bookmarkState->catalogueRefreshPending = false;
      if (m_epoch == epoch)
        refreshBookmarkCatalogue();
      if (!m_bookmarkState->catalogueRefreshAgain)
        return;
      m_bookmarkState->catalogueRefreshAgain = false;
      if (m_epoch == epoch)
        scheduleBookmarkCatalogueRefresh();
    });
  });
}

bool LibreOfficeWorker::bookmarkNavigationConflictPending() const {
  return m_bookmarkState->intent || m_bookmarkState->deletionIntent || m_pageTicket ||
      m_literalReplaceIntent || m_tableSelectionTicket ||
      m_commentNavigationTicket || m_redlineNavigationTicket || m_composing ||
      m_noteIntent || m_sectionState->intent || m_sectionState->renameIntent ||
      m_sectionState->removalIntent || m_hyperlinkState->intent || m_textCaseIntent ||
      m_listActionIntent || m_listStructureState->pending() ||
      m_paragraphStyleIntent ||
      m_paragraphStyleCreationIntent || m_paragraphStyleDeletionIntent ||
      m_languageIntent || m_splitCellIntent || m_tableBorderIntent ||
      m_tableCellBackgroundIntent || m_tableCellVerticalAlignmentIntent ||
      m_specialCharacterIntent || m_insertDocumentIntent ||
      m_tableOfContentsIntent || m_tableOfContentsUpdateIntent ||
      m_fieldsUpdateIntent ||
      m_tableOfContentsRemovalIntent || m_tableOfContentsEditIntent ||
      m_tableCaptionIntent ||
      m_formulaObjectIntent || m_referenceState->intent || m_commentIntent ||
      m_commentDeletionIntent || m_redlineDecisionState->pending() ||
      m_trackedChangesVisibilityTicket || m_formattingMarksTicket ||
      m_viewLayoutState->ticket || m_selectionModeState->ticket ||
      m_onlineAutoFormatState->ticket || m_spellOnlineTicket ||
      m_formatPaintbrushTicket || m_formatPaintbrushIntent ||
      m_textToTableIntent || m_sortIntent ||
      (m_wordCount->ticket &&
       m_wordCount->phase == WordCountWorkerState::Phase::Opening) ||
      m_documentPropertiesTicket || m_documentPropertiesIntent ||
      m_paragraphIndentState->ticket || m_paragraphIndentState->intent ||
      m_tableLayoutState->pending() ||
      m_tableSplitState->pending() ||
      m_tableDistributeRowsState->pending() ||
      m_pageColumnsState->ticket || m_pageColumnsState->intent ||
      m_characterFormatState->ticket || m_characterFormatState->intent ||
      m_thesaurusState->ticket || m_thesaurusState->intent;
}

bool LibreOfficeWorker::textToTableConflictPending() const {
  // Capture and conversion both depend on one stable native selection and on
  // attributing the next history entry to this intent.  Keep them out of every
  // bounded native mutation/navigation already covered by the shared guard,
  // plus operations that own a selection-changing ticket themselves.
  return m_bookmarkState->navigationTicket || m_searchTicket ||
      m_tableToTextIntent || bookmarkNavigationConflictPending();
}

bool LibreOfficeWorker::sortConflictPending() const {
  return m_bookmarkState->navigationTicket || m_searchTicket ||
      m_tableToTextIntent || textToTableConflictPending() || m_sortIntent;
}

void LibreOfficeWorker::goToBookmark(const QString &name,
                                     quint64 catalogueGeneration,
                                     quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit bookmarkNavigationResult(epoch, ticket, name, catalogueGeneration,
                                  {}, 0, {}, error);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !ticket ||
      !bookmarkIdentityError(name).isEmpty() || !catalogueGeneration ||
      catalogueGeneration != m_bookmarkState->catalogueGeneration ||
      m_bookmarkState->navigationTicket || bookmarkNavigationConflictPending() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getPartPageRectangles) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yCaretPosition)) {
    reject("Bookmark navigation requires the current bookmark list and native document context");
    return;
  }

  const auto current = parseBookmarkCatalogue(commandCatalogue(
      document, bookmarkCatalogueCommand().constData()));
  if (!current.error.isEmpty() || current.names != m_bookmarkState->catalogue) {
    reject("The bookmark list changed; choose the bookmark again");
    // Keep the terminal receipt ahead of its refreshed catalogue. The GUI can
    // then distinguish a safe pre-dispatch rejection from an unexplained
    // catalogue replacement after native navigation may have started.
    refreshBookmarkCatalogue();
    return;
  }
  if (!current.names.contains(name)) {
    reject("The selected bookmark is no longer available");
    return;
  }

  m_bookmarkState->navigationTicket = ticket;
  m_bookmarkState->navigationName = name;
  m_bookmarkState->navigationGeneration = catalogueGeneration;
  char *paragraphRaw =
      document->pClass->getA11yFocusedParagraph(document);
  m_bookmarkState->navigationParagraphBefore =
      QByteArray(paragraphRaw ? paragraphRaw : "");
  free(paragraphRaw);
  m_bookmarkState->navigationCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_bookmarkState->navigationCaretBefore = m_nativeCaret;
  char *pagesRaw = document->pClass->getPartPageRectangles(document);
  m_bookmarkState->navigationPageBefore = physicalPageForCaret(
      QByteArray(pagesRaw ? pagesRaw : ""), document->pClass->getParts(document),
      m_nativeCaret);
  free(pagesRaw);
  m_bookmarkState->navigationUndoBefore = historyCount(false);
  m_bookmarkState->navigationRedoBefore = historyCount(true);
  m_bookmarkState->navigationReceiptObserved = false;
  m_bookmarkState->navigationDeadline->start(10000);
  invalidateGraphicContext();
  invalidateTableTextContext();
  const auto arguments = goToBookmarkArguments(name);
  document->pClass->postUnoCommand(document, ".uno:GotoMark",
                                   arguments.constData(), true);
}

void LibreOfficeWorker::finishBookmarkNavigation(const QString &failure) {
  if (!m_bookmarkState->navigationTicket)
    return;

  auto *document = m_document.get();
  const auto epoch = m_epoch;
  const auto ticket = m_bookmarkState->navigationTicket;
  const auto name = m_bookmarkState->navigationName;
  const auto generation = m_bookmarkState->navigationGeneration;
  QString error = failure;
  QString confirmation;
  QRectF caret;
  int physicalPage = 0;
  bool refreshCatalogueAfterResult = false;

  if (error.isEmpty()) {
    if (!document || generation != m_bookmarkState->catalogueGeneration ||
        !m_bookmarkState->navigationReceiptObserved ||
        m_bookmarkState->navigationUndoBefore < 0 ||
        m_bookmarkState->navigationRedoBefore < 0 ||
        historyCount(false) != m_bookmarkState->navigationUndoBefore ||
        historyCount(true) != m_bookmarkState->navigationRedoBefore) {
      error = "Bookmark navigation changed history unexpectedly or lost native context";
    } else {
      const auto fresh = parseBookmarkCatalogue(commandCatalogue(
          document, bookmarkCatalogueCommand().constData()));
      if (!fresh.error.isEmpty() || fresh.names != m_bookmarkState->catalogue ||
          !fresh.names.contains(name)) {
        refreshCatalogueAfterResult = true;
        error = "The bookmark list changed during navigation";
      }
    }
  }

  if (error.isEmpty()) {
    const auto bookmark = parseCurrentBookmark(commandCatalogue(
        document, currentBookmarkCommand(name).constData()));
    if (!bookmark.error.isEmpty()) {
      error = bookmark.error;
    } else {
      caret = m_nativeCaret;
      char *pagesRaw = document->pClass->getPartPageRectangles(document);
      physicalPage = physicalPageForCaret(
          QByteArray(pagesRaw ? pagesRaw : ""), document->pClass->getParts(document),
          caret);
      free(pagesRaw);
      if (caret.height() <= 0 || !physicalPage) {
        error = "LibreOffice did not expose bookmark navigation geometry";
      } else if (bookmark.name == name) {
        confirmation = "exact";
      } else if (!bookmark.name.isEmpty()) {
        error = "LibreOffice moved to a different bookmark";
      } else {
        char *paragraphRaw =
            document->pClass->getA11yFocusedParagraph(document);
        const QByteArray paragraphAfter(paragraphRaw ? paragraphRaw : "");
        free(paragraphRaw);
        const int cursorAfter =
            document->pClass->getA11yCaretPosition(document);
        const bool moved = paragraphAfter != m_bookmarkState->navigationParagraphBefore ||
            cursorAfter != m_bookmarkState->navigationCursorBefore ||
            caret != m_bookmarkState->navigationCaretBefore ||
            physicalPage != m_bookmarkState->navigationPageBefore;
        // Writer's public current-bookmark query deliberately returns no
        // identity for collapsed point bookmarks. The official exact-name
        // handler plus changed native location is bounded movement evidence;
        // a no-move result remains explicitly weaker and never claims exact
        // target identity.
        confirmation = moved ? "observed-movement" : "idempotent-unconfirmed";
      }
    }
  }

  m_bookmarkState->resetNavigation();
  refreshTextContext();
  emit bookmarkNavigationResult(
      epoch, ticket, name, generation, error.isEmpty() ? confirmation : QString(),
      error.isEmpty() ? physicalPage : 0, error.isEmpty() ? caret : QRectF(),
      error);
  if (refreshCatalogueAfterResult)
    refreshBookmarkCatalogue();
}

void LibreOfficeWorker::deleteBookmark(const QString &name,
                                       quint64 catalogueGeneration,
                                       quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Bookmark deletion rejected before mutation");
    emit bookmarkDeletionResult(epoch, intent, name, catalogueGeneration,
                                false, false, reason);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !intent || !catalogueGeneration ||
      catalogueGeneration != m_bookmarkState->catalogueGeneration ||
      !m_imageViewWritable || !bookmarkIdentityError(name).isEmpty() ||
      m_bookmarkState->deletionIntent || m_bookmarkState->navigationTicket ||
      bookmarkNavigationConflictPending()) {
    reject("Bookmark deletion requires the current writable bookmark list and native document context");
    return;
  }

  const auto current = parseBookmarkCatalogue(commandCatalogue(
      document, bookmarkCatalogueCommand().constData()));
  if (!current.error.isEmpty()) {
    reject(current.error);
    return;
  }
  if (current.names != m_bookmarkState->catalogue) {
    reject("The bookmark list changed; choose the bookmark again");
    refreshBookmarkCatalogue();
    return;
  }
  if (!current.names.contains(name)) {
    reject("The selected bookmark is no longer available");
    return;
  }

  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Bookmark deletion requires observable native edit history");
    return;
  }

  m_bookmarkState->deletionIntent = intent;
  m_bookmarkState->deletionName = name;
  m_bookmarkState->deletionGeneration = catalogueGeneration;
  m_bookmarkState->deletionCatalogueBefore = current.names;
  m_bookmarkState->deletionUndoBefore = undoBefore;
  m_bookmarkState->deletionRedoBefore = redoBefore;
  m_bookmarkState->deletionReceiptObserved = false;
  m_bookmarkState->deletionDeadline->start(10000);
  invalidateGraphicContext();
  invalidateTableTextContext();
  const auto arguments = deleteBookmarkArguments(name);
  document->pClass->postUnoCommand(document, ".uno:DeleteBookmark",
                                   arguments.constData(), true);
}

void LibreOfficeWorker::finishBookmarkDeletion(const QString &failure) {
  if (!m_bookmarkState->deletionIntent)
    return;

  m_bookmarkState->deletionDeadline->stop();
  auto *document = m_document.get();
  const auto epoch = m_epoch;
  const auto intent = m_bookmarkState->deletionIntent;
  const auto name = m_bookmarkState->deletionName;
  const auto generation = m_bookmarkState->deletionGeneration;
  QString error = failure;
  BookmarkCatalogue current;
  int undoAfter = -1;
  int redoAfter = -1;
  if (document) {
    current = parseBookmarkCatalogue(commandCatalogue(
        document, bookmarkCatalogueCommand().constData()));
    undoAfter = historyCount(false);
    redoAfter = historyCount(true);
  } else {
    current.error =
        "Bookmark context disappeared; unsaved state remains protected";
  }

  const auto decision = m_bookmarkState->resolveDeletion(
      current.names, current.error, undoAfter, redoAfter);
  error = decision.error;
  if (decision.deleted) {
    // Publish the authoritative post-delete catalogue first. The terminal
    // result retains the request generation, while UI handlers can already
    // observe this incremented generation and exact remaining identity list.
    m_bookmarkState->catalogue = current.names;
    ++m_bookmarkState->catalogueGeneration;
    emit bookmarkCatalogue(epoch, m_bookmarkState->catalogueGeneration,
                           m_bookmarkState->catalogue, {});
  } else if (decision.unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice rejected bookmark deletion without changing the document");
  }
  emit bookmarkDeletionResult(epoch, intent, name, generation,
                              decision.deleted, decision.mutationStarted,
                              error);
  refreshTextContext();
}
void LibreOfficeWorker::insertSection(const QString &name,
                                      const QString &expected, int cursor,
                                      quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Section insertion rejected before mutation");
    emit sectionInsertionResult(epoch, intent, name, {}, false, reason);
  };
  if (const auto error = sectionNameError(name); !error.isEmpty()) {
    reject(error);
    return;
  }
  if (!m_sectionState->enabled || !m_imageViewWritable || m_sectionState->intent ||
      m_sectionState->renameIntent || m_sectionState->removalIntent) {
    reject("Section insertion is unavailable in the current native context");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  m_sectionState->pendingName = name;
  m_sectionState->actualName.clear();
  m_sectionState->intent = intent;
  m_sectionState->receiptPending = m_sectionState->receiptSuccess = false;
  m_sectionState->undoBefore = historyCount(false);
  m_sectionState->redoBefore = historyCount(true);
  m_sectionState->paragraphBefore = paragraphSnapshot();
  m_sectionState->cursorBefore =
      m_document->pClass->getA11yCaretPosition(m_document.get());
  m_sectionState->selectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1;
  invalidateTableTextContext();
  const auto arguments = sectionArguments(name);
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:InsertSection",
                                     arguments.constData(), true);
}
void LibreOfficeWorker::finishSectionInsertion() {
  if (!m_sectionState->intent || !m_document)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_sectionState->intent;
  const auto requested = m_sectionState->pendingName;
  const auto actual = m_sectionState->actualName;
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const auto decision = m_sectionState->resolveInsertion(
      undoAfter, redoAfter, paragraphSnapshot(),
      m_document->pClass->getA11yCaretPosition(m_document.get()),
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1);
  if (decision.unchanged)
    emit editUnchanged(
        epoch, intent,
        "LibreOffice rejected section insertion without changing the document");
  if (decision.inserted) {
    // Core 25.8 does not always publish a fresh EditRegion state callback
    // after a typed InsertSection dispatch. A confirmed insertion establishes
    // the same native precondition directly: this writable document now has
    // a section that Edit Sections can inspect. The dialog contract remains
    // the final authority and still fails closed for zero/multiple entries.
    m_sectionState->renameEnabled = true;
    emit callback(epoch, LOK_CALLBACK_STATE_CHANGED,
                  QByteArrayLiteral(".uno:EditRegion=enabled"));
  }
  emit sectionInsertionResult(epoch, intent, requested, actual,
                              decision.inserted, decision.error);
}
void LibreOfficeWorker::renameOnlySection(const QString &name, quint64 epoch,
                                          quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Section rename rejected before mutation");
    emit sectionRenameResult(epoch, intent, {}, name, false, reason);
  };
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  if (const auto error = sectionNameError(name); !error.isEmpty()) {
    reject(error);
    return;
  }
  if (epoch != m_epoch || !m_document || !m_sectionState->renameEnabled ||
      !m_imageViewWritable || m_sectionState->renameIntent ||
      m_sectionState->removalIntent || m_sectionState->intent ||
      m_tableOfContentsIntent || m_tableOfContentsUpdateIntent ||
      m_tableOfContentsRemovalIntent || m_tableOfContentsEditIntent ||
      m_tableCaptionIntent ||
      m_formulaObjectIntent || m_insertDocumentIntent) {
    reject("Section rename is unavailable in the current native context");
    return;
  }
  m_sectionState->renamePreviousName.clear();
  m_sectionState->renameRequestedName = name;
  m_sectionState->renameIntent = intent;
  m_sectionState->renameWindowId = 0;
  m_sectionState->renameUndoBefore = historyCount(false);
  m_sectionState->renameRedoBefore = historyCount(true);
  m_sectionState->renameParagraphBefore = paragraphSnapshot();
  m_sectionState->renameCursorBefore =
      m_document->pClass->getA11yCaretPosition(m_document.get());
  m_sectionState->renameSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1;
  m_sectionState->renameResponseSent = false;
  m_sectionState->renameDialogClosed = false;
  m_sectionState->renameFinishQueued = false;
  m_sectionState->renameDeadline->start(15000);
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:EditRegion",
                                     nullptr, true);
}
void LibreOfficeWorker::cancelSectionRenameDialog() {
  if (!m_document || !m_sectionState->renameWindowId ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray arguments =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(
      m_document.get(), m_sectionState->renameWindowId, arguments.constData());
}
void LibreOfficeWorker::finishSectionRename(const QString &failure) {
  if (!m_sectionState->renameIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_sectionState->renameIntent;
  const auto previous = m_sectionState->renamePreviousName;
  const auto requested = m_sectionState->renameRequestedName;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const auto decision = m_sectionState->resolveRename(
      bool(m_document), undoAfter, redoAfter,
      m_document ? paragraphSnapshot() : QByteArray(),
      m_document ? m_document->pClass->getA11yCaretPosition(m_document.get())
                 : -1,
      m_document && LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(),
                                                getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1,
      failure);
  if (decision.unchanged)
    emit editUnchanged(
        epoch, intent,
        "LibreOffice rejected section rename without changing the document");
  emit sectionRenameResult(epoch, intent, previous, requested,
                           decision.renamed, decision.error);
  refreshTextContext();
}
void LibreOfficeWorker::removeOnlySection(quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Section removal rejected before mutation");
    emit sectionRemovalResult(epoch, intent, {}, false, false, reason);
  };
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  if (epoch != m_epoch || !m_document || !m_sectionState->renameEnabled ||
      !m_imageViewWritable || !intent || m_sectionState->removalIntent ||
      m_sectionState->renameIntent || m_sectionState->intent ||
      m_tableOfContentsIntent || m_tableOfContentsUpdateIntent ||
      m_tableOfContentsRemovalIntent || m_tableOfContentsEditIntent ||
      m_tableCaptionIntent ||
      m_formulaObjectIntent || m_insertDocumentIntent) {
    reject("Section removal is unavailable in the current native context");
    return;
  }
  m_sectionState->removalPreviousName.clear();
  m_sectionState->removalRejection.clear();
  m_sectionState->removalIntent = intent;
  m_sectionState->removalWindowId = 0;
  m_sectionState->removalUndoBefore = historyCount(false);
  m_sectionState->removalRedoBefore = historyCount(true);
  m_sectionState->removalParagraphBefore = paragraphSnapshot();
  m_sectionState->removalCursorBefore =
      m_document->pClass->getA11yCaretPosition(m_document.get());
  m_sectionState->removalSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1;
  m_sectionState->removalRemoveSent = false;
  m_sectionState->removalCancelSent = false;
  m_sectionState->removalEmptyTreeObserved = false;
  m_sectionState->removalOkSent = false;
  m_sectionState->removalDialogClosed = false;
  m_sectionState->removalNativeDisabledObserved = false;
  m_sectionState->removalFinishQueued = false;
  m_sectionState->removalPhaseAmbiguous = false;
  m_sectionState->removalDeadline->start(15000);
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:EditRegion",
                                     nullptr, true);
}
void LibreOfficeWorker::cancelSectionRemovalDialog() {
  if (!m_document || !m_sectionState->removalWindowId ||
      m_sectionState->removalDialogClosed ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray arguments =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(
      m_document.get(), m_sectionState->removalWindowId, arguments.constData());
}
void LibreOfficeWorker::finishSectionRemoval(const QString &failure) {
  if (!m_sectionState->removalIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_sectionState->removalIntent;
  const auto previous = m_sectionState->removalPreviousName;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const auto decision = m_sectionState->resolveRemoval(
      bool(m_document), undoAfter, redoAfter,
      m_document ? paragraphSnapshot() : QByteArray(),
      m_document ? m_document->pClass->getA11yCaretPosition(m_document.get())
                 : -1,
      m_document && LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(),
                                                getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -1,
      failure);
  if (decision.removed) {
    m_sectionState->renameEnabled = false;
  } else if (decision.unchanged) {
    emit editUnchanged(
        epoch, intent,
        "LibreOffice rejected section removal without changing the document");
  }
  emit sectionRemovalResult(epoch, intent, previous, decision.removed,
                            decision.mutationStarted, decision.error);
  refreshTextContext();
}
QString LibreOfficeWorker::hyperlinkContextError(const QString &expected,
                                                 int cursor, int anchor,
                                                 quint64 epoch) const {
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || m_composing || m_nonTextContext ||
      m_contextNeedsParagraph || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || expected.size() > 65536 ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition))
    return "Hyperlink insertion requires a current native text context";
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                         .object().value("success");
  free(raw);
  if (state != QJsonValue(false) && state != QJsonValue(QStringLiteral("false")))
    return "Hyperlink insertion requires a verified writable document";
  raw = d->pClass->getA11yFocusedParagraph(d);
  const auto context = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                           .object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const int selection = d->pClass->getSelectionType(d);
  const bool collapsed = selection == LOK_SELTYPE_NONE && startOk && endOk &&
      ((start == -1 && end == -1) ||
       (start == cursor && end == cursor && anchor == cursor));
  const bool selected = selection == LOK_SELTYPE_TEXT && startOk && endOk &&
      start == anchor && end == cursor && anchor != cursor;
  if (!context.contains("content") || context.value("content").toString() != expected ||
      cursor < 0 || cursor > expected.size() || anchor < 0 ||
      anchor > expected.size() || d->pClass->getA11yCaretPosition(d) != cursor ||
      (!collapsed && !selected))
    return "The text selection changed before hyperlink insertion; choose the action again";
  return {};
}
void LibreOfficeWorker::insertHyperlink(const QString &text, const QString &url,
                                        const QString &expected, int cursor,
                                        int anchor, quint64 contextGeneration,
                                        quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Hyperlink insertion rejected before mutation");
    emit hyperlinkInsertionResult(epoch, intent, contextGeneration, text, url,
                                  false, reason);
  };
  if (const auto error = hyperlinkInputError(text, url); !error.isEmpty()) {
    reject(error); return;
  }
  if (!contextGeneration || !m_hyperlinkState->enabled || !m_imageViewWritable ||
      m_hyperlinkState->intent || m_bookmarkState->navigationTicket) {
    reject("Hyperlink insertion is unavailable in the current native context");
    return;
  }
  if (const auto error = hyperlinkContextError(expected, cursor, anchor, epoch);
      !error.isEmpty()) {
    reject(error); return;
  }
  if (anchor != cursor) {
    const auto first = qMin(anchor, cursor);
    const auto count = qAbs(anchor - cursor);
    if (expected.mid(first, count) != text) {
      reject("Selected-text hyperlink insertion must preserve the current text");
      return;
    }
  }
  auto *d = m_document.get();
  m_hyperlinkState->begin(
      text, url, contextGeneration, intent, historyCount(false),
      paragraphSnapshot(), d->pClass->getA11yCaretPosition(d),
      d->pClass->getSelectionType(d));
  invalidateTableTextContext();
  const auto arguments = hyperlinkArguments(text, url);
  d->pClass->postUnoCommand(d, ".uno:SetHyperlink", arguments.constData(), true);
}
void LibreOfficeWorker::finishHyperlinkInsertion() {
  if (!m_hyperlinkState->intent || !m_document) return;
  const auto epoch = m_epoch;
  const auto intent = m_hyperlinkState->intent;
  const auto generation = m_hyperlinkState->contextGeneration;
  const auto text = m_hyperlinkState->text;
  const auto url = m_hyperlinkState->url;
  const auto decision = m_hyperlinkState->resolve(
      historyCount(false), paragraphSnapshot(),
      m_document->pClass->getA11yCaretPosition(m_document.get()),
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -2);
  if (decision.unchanged)
    emit editUnchanged(epoch, intent, decision.error);
  emit hyperlinkInsertionResult(epoch, intent, generation, text, url,
                                decision.inserted, decision.error);
}
QString LibreOfficeWorker::textCaseContextError(const QString &expected,
                                                int cursor, int anchor,
                                                quint64 epoch) const {
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || m_composing || m_nonTextContext ||
      m_contextNeedsParagraph || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || expected.size() > 65536 ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition))
    return "Text-case conversion requires a current native text context";
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                         .object().value("success");
  free(raw);
  if (state != QJsonValue(false) &&
      state != QJsonValue(QStringLiteral("false")))
    return "Text-case conversion requires a verified writable document";
  raw = d->pClass->getA11yFocusedParagraph(d);
  const auto context = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                           .object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const int selection = d->pClass->getSelectionType(d);
  const bool collapsed = selection == LOK_SELTYPE_NONE && startOk && endOk &&
      ((start == -1 && end == -1) ||
       (start == cursor && end == cursor && anchor == cursor));
  const bool selected = selection == LOK_SELTYPE_TEXT && startOk && endOk &&
      start == anchor && end == cursor && anchor != cursor;
  if (!context.contains("content") ||
      context.value("content").toString() != expected || cursor < 0 ||
      cursor > expected.size() || anchor < 0 || anchor > expected.size() ||
      d->pClass->getA11yCaretPosition(d) != cursor ||
      (!collapsed && !selected))
    return "The text selection changed before text-case conversion; choose the action again";
  return {};
}
void LibreOfficeWorker::changeTextCase(
    const QString &uno, const QString &expected, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Text-case conversion rejected before mutation");
    emit textCaseResult(epoch, intent, contextGeneration, uno, false, reason);
  };
  if (!isTextCaseCommand(uno)) {
    reject("Unsupported text-case command");
    return;
  }
  if (!contextGeneration || !m_imageViewWritable || m_textCaseIntent ||
      m_listStructureState->pending() || m_tableDistributeRowsState->pending()) {
    reject("Text-case conversion is unavailable in the current native context");
    return;
  }
  if (const auto error = textCaseContextError(expected, cursor, anchor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  auto *d = m_document.get();
  m_textCaseCommand = uno;
  m_textCaseContextGeneration = contextGeneration;
  m_textCaseIntent = intent;
  m_textCaseUndoBefore = historyCount(false);
  m_textCaseParagraphBefore = paragraphSnapshot();
  m_textCaseCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_textCaseSelectionBefore = d->pClass->getSelectionType(d);
  m_textCaseDeadline->start(15000);
  invalidateTableTextContext();
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::finishTextCase(const QString &failure) {
  if (!m_textCaseIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_textCaseIntent;
  const auto generation = m_textCaseContextGeneration;
  const auto command = m_textCaseCommand;
  QString error = failure;
  bool applied = error.isEmpty() && m_document;
  if (!m_document && error.isEmpty())
    error = "Text-case document context disappeared; unsaved state remains protected";
  if (!error.isEmpty() && m_document) {
    const bool unchanged = m_textCaseUndoBefore >= 0 &&
        historyCount(false) == m_textCaseUndoBefore &&
        paragraphSnapshot() == m_textCaseParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_textCaseCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_textCaseSelectionBefore;
    if (unchanged)
      emit editUnchanged(epoch, intent,
                         "LibreOffice rejected text-case conversion without changing the document");
    else
      error = "LibreOffice did not confirm text-case conversion; unsaved state remains protected";
  }
  m_textCaseDeadline->stop();
  m_textCaseCommand.clear();
  m_textCaseIntent = m_textCaseContextGeneration = 0;
  m_textCaseUndoBefore = m_textCaseCursorBefore =
      m_textCaseSelectionBefore = -1;
  m_textCaseParagraphBefore.clear();
  emit textCaseResult(epoch, intent, generation, command, applied, error);
  refreshTextContext();
}
void LibreOfficeWorker::applyListAction(
    const QString &uno, const QString &expected, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent, "List action rejected before mutation");
    emit listActionResult(epoch, intent, contextGeneration, uno, false, reason);
  };
  if (!isListActionCommand(uno)) {
    reject("Unsupported list action");
    return;
  }
  const bool listObserved = m_listBulletObserved && m_listNumberingObserved;
  const bool inList = m_listBullet || m_listNumbering;
  const bool validContext = uno == ".uno:NumberingStart"
      ? m_listNumbering : inList;
  if (!contextGeneration || !m_imageViewWritable || m_listActionIntent ||
      m_listStructureState->pending() ||
      m_tableDistributeRowsState->pending() || !listObserved || !validContext) {
    reject("List action is unavailable in the current native list context");
    return;
  }
  if (const auto contextError =
          textCaseContextError(expected, cursor, anchor, epoch);
      !contextError.isEmpty()) {
    reject("The text selection changed before the list action; choose it again");
    return;
  }
  auto *d = m_document.get();
  m_listActionCommand = uno;
  m_listActionContextGeneration = contextGeneration;
  m_listActionIntent = intent;
  m_listActionUndoBefore = historyCount(false);
  m_listActionParagraphBefore = paragraphSnapshot();
  m_listActionCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_listActionSelectionBefore = d->pClass->getSelectionType(d);
  m_listActionDeadline->start(15000);
  const QByteArray args = uno == ".uno:NumberingStart"
      ? QByteArrayLiteral(
            R"({"NumberingStart":{"type":"boolean","value":true}})")
      : QByteArray();
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(),
                            args.isEmpty() ? nullptr : args.constData(), true);
}
void LibreOfficeWorker::finishListAction(const QString &failure) {
  if (!m_listActionIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_listActionIntent;
  const auto generation = m_listActionContextGeneration;
  const auto command = m_listActionCommand;
  QString error = failure;
  bool applied = false;
  if (m_document && m_listActionUndoBefore >= 0)
    applied = historyCount(false) == m_listActionUndoBefore + 1;
  if (!m_document && error.isEmpty())
    error = "List-action document context disappeared; unsaved state remains protected";
  if (!applied && m_document) {
    const bool unchanged = historyCount(false) == m_listActionUndoBefore &&
        paragraphSnapshot() == m_listActionParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_listActionCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_listActionSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent, "LibreOffice left the list unchanged");
      if (error.isEmpty())
        error = "The list action is not available at this list item";
    } else {
      error = "LibreOffice did not confirm the list action; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_listActionDeadline->stop();
  m_listActionCommand.clear();
  m_listActionIntent = m_listActionContextGeneration = 0;
  m_listActionUndoBefore = m_listActionCursorBefore =
      m_listActionSelectionBefore = -1;
  m_listActionParagraphBefore.clear();
  emit listActionResult(epoch, intent, generation, command, applied, error);
  refreshTextContext();
}
void LibreOfficeWorker::applyListStructure(
    const QString &uno, const QString &expected, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "List structure action rejected before mutation");
    emit listStructureResult(epoch, intent, contextGeneration, uno, false, true,
                             reason);
  };
  auto *d = m_document.get();
  if (!isListStructureCommand(uno)) {
    reject("Unsupported list structure command");
    return;
  }
  if (!d || !intent || epoch != m_epoch || !contextGeneration ||
      m_listStructureState->pending() ||
      m_bookmarkState->navigationTicket || m_searchTicket ||
      m_tableToTextIntent || m_spellingState->ticket ||
      m_spellingState->intent || m_indexEntryState->intent ||
      bookmarkNavigationConflictPending()) {
    reject("List structure action is unavailable in the current native context");
    return;
  }
  if (m_documentReadOnly || !m_imageViewWritableKnown ||
      !m_imageViewWritable) {
    reject("List structure action requires a verified writable document");
    return;
  }
  if (!m_listStructureState->commandAvailable(uno)) {
    reject("List structure action is unavailable at this list item");
    return;
  }
  if (const auto contextError =
          textCaseContextError(expected, cursor, anchor, epoch);
      !contextError.isEmpty()) {
    reject(contextError.contains(QStringLiteral("writable"))
               ? QStringLiteral(
                     "List structure action requires a verified writable document")
               : QStringLiteral(
                     "The text selection changed before the list structure action; choose it again"));
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("List structure action could not establish native history state");
    return;
  }
  const QByteArray paragraphBefore = paragraphSnapshot();
  const int cursorBefore = d->pClass->getA11yCaretPosition(d);
  const int selectionBefore = LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
      ? d->pClass->getSelectionType(d)
      : -1;
  m_listStructureState->begin(intent, epoch, contextGeneration, uno, undoBefore,
                              redoBefore, cursorBefore, selectionBefore,
                              paragraphBefore);
  m_listStructureState->deadline->start(15000);
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::finishListStructure(const QString &failure) {
  if (!m_listStructureState->pending())
    return;
  const auto epoch = m_listStructureState->epoch;
  const auto intent = m_listStructureState->intent;
  const auto generation = m_listStructureState->contextGeneration;
  const auto uno = m_listStructureState->uno;
  auto *d = m_document.get();
  const bool documentAvailable = d != nullptr && epoch == m_epoch;
  const int undoAfter = documentAvailable ? historyCount(false) : -1;
  const int redoAfter = documentAvailable ? historyCount(true) : -1;
  const QByteArray paragraphAfter =
      documentAvailable ? paragraphSnapshot() : QByteArray();
  const int cursorAfter =
      documentAvailable ? d->pClass->getA11yCaretPosition(d) : -1;
  const int selectionAfter =
      (documentAvailable && LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType))
          ? d->pClass->getSelectionType(d)
          : -1;
  const auto decision = m_listStructureState->resolve(
      documentAvailable, undoAfter, redoAfter, paragraphAfter, cursorAfter,
      selectionAfter, failure);
  if (decision.applied) {
    scheduleUndoRedoHistoryRefresh();
  } else if (decision.unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice left the list structure unchanged");
  }
  emit listStructureResult(epoch, intent, generation, uno, decision.applied,
                           decision.unchanged, decision.error);
  refreshTextContext();
}
void LibreOfficeWorker::updateParagraphStyle(
    const QString &styleName, const QString &expected, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Paragraph-style update rejected before mutation");
    emit paragraphStyleUpdateResult(epoch, intent, contextGeneration,
                                    styleName, false, reason);
  };
  if (!contextGeneration || !m_imageViewWritable ||
      m_paragraphStyleIntent || m_paragraphStyleCreationIntent ||
      styleName.isEmpty() ||
      styleName.size() > 256 || styleName.contains(QChar::Null) ||
      !m_nativeParagraphStyleObserved ||
      m_nativeParagraphStyle != styleName) {
    reject("Paragraph-style update is unavailable in the current native style context");
    return;
  }
  if (const auto contextError =
          textCaseContextError(expected, cursor, anchor, epoch);
      !contextError.isEmpty()) {
    reject("The text selection or paragraph style changed; choose Update Style again");
    return;
  }
  auto *d = m_document.get();
  if (!LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      d->pClass->getSelectionType(d) != LOK_SELTYPE_NONE) {
    reject("Update Style v1 requires a collapsed caret in one paragraph");
    return;
  }
  m_pendingParagraphStyle = styleName;
  m_paragraphStyleContextGeneration = contextGeneration;
  m_paragraphStyleIntent = intent;
  m_paragraphStyleUndoBefore = historyCount(false);
  m_paragraphStyleParagraphBefore = paragraphSnapshot();
  m_paragraphStyleCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_paragraphStyleSelectionBefore = d->pClass->getSelectionType(d);
  m_paragraphStyleDeadline->start(15000);
  d->pClass->postUnoCommand(d, ".uno:StyleUpdateByExample", nullptr, true);
}
void LibreOfficeWorker::finishParagraphStyleUpdate(const QString &failure) {
  if (!m_paragraphStyleIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_paragraphStyleIntent;
  const auto generation = m_paragraphStyleContextGeneration;
  const auto styleName = m_pendingParagraphStyle;
  QString error = failure;
  bool applied = false;
  if (m_document && m_paragraphStyleUndoBefore >= 0)
    applied = historyCount(false) == m_paragraphStyleUndoBefore + 1;
  if (!m_document && error.isEmpty())
    error = "Paragraph-style context disappeared; unsaved state remains protected";
  if (!applied && m_document) {
    const bool unchanged = historyCount(false) == m_paragraphStyleUndoBefore &&
        paragraphSnapshot() == m_paragraphStyleParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_paragraphStyleCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_paragraphStyleSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the paragraph style unchanged");
      if (error.isEmpty())
        error = "The current paragraph style cannot be updated from this selection";
    } else {
      error = "LibreOffice did not confirm the paragraph-style update; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_paragraphStyleDeadline->stop();
  m_pendingParagraphStyle.clear();
  m_paragraphStyleIntent = m_paragraphStyleContextGeneration = 0;
  m_paragraphStyleUndoBefore = m_paragraphStyleCursorBefore =
      m_paragraphStyleSelectionBefore = -1;
  m_paragraphStyleParagraphBefore.clear();
  emit paragraphStyleUpdateResult(epoch, intent, generation, styleName,
                                  applied, error);
  refreshTextContext();
}
void LibreOfficeWorker::createParagraphStyle(
    const QString &styleName, const QString &expected, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Paragraph-style creation rejected before mutation");
    emit paragraphStyleCreationResult(epoch, intent, contextGeneration,
                                      styleName, false, {}, reason);
  };
  const bool validName = styleName == styleName.trimmed() &&
      !styleName.isEmpty() && styleName.size() <= 256 &&
      !styleName.contains(QChar::Null) && !styleName.contains('\n') &&
      !styleName.contains('\r');
  if (!contextGeneration || !m_imageViewWritable || !validName ||
      m_paragraphStyleIntent || m_paragraphStyleCreationIntent ||
      !m_nativeParagraphStyleObserved) {
    reject("Paragraph-style creation is unavailable in the current native style context");
    return;
  }
  if (const auto contextError =
          textCaseContextError(expected, cursor, anchor, epoch);
      !contextError.isEmpty()) {
    reject("The text selection or paragraph style changed; choose New Style again");
    return;
  }
  auto *d = m_document.get();
  if (!LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      d->pClass->getSelectionType(d) != LOK_SELTYPE_NONE) {
    reject("New Style v1 requires a collapsed caret in one paragraph");
    return;
  }
  QString catalogueError;
  const auto styles = parseParagraphStyles(
      commandCatalogue(d, ".uno:StyleApply"), &catalogueError);
  if (!catalogueError.isEmpty()) {
    reject("Cannot establish the current paragraph-style catalogue");
    return;
  }
  if (styles.contains(styleName)) {
    reject("A paragraph style with this name already exists");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("New Style requires a reliable native history boundary");
    return;
  }
  m_pendingParagraphStyleCreation = styleName;
  m_paragraphStyleCreationContextGeneration = contextGeneration;
  m_paragraphStyleCreationIntent = intent;
  m_paragraphStyleCreationUndoBefore = undoBefore;
  m_paragraphStyleCreationRedoBefore = redoBefore;
  m_paragraphStyleCreationParagraphBefore = paragraphSnapshot();
  m_paragraphStyleCreationCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_paragraphStyleCreationSelectionBefore = d->pClass->getSelectionType(d);
  m_paragraphStyleCreationDeadline->start(15000);
  const auto arguments = QJsonDocument(QJsonObject{
      {"Param", QJsonObject{{"type", "string"}, {"value", styleName}}},
      {"Family", QJsonObject{{"type", "short"}, {"value", 2}}}})
                             .toJson(QJsonDocument::Compact);
  d->pClass->postUnoCommand(d, ".uno:StyleNewByExample",
                            arguments.constData(), true);
}
void LibreOfficeWorker::finishParagraphStyleCreation(const QString &failure) {
  if (!m_paragraphStyleCreationIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_paragraphStyleCreationIntent;
  const auto generation = m_paragraphStyleCreationContextGeneration;
  const auto styleName = m_pendingParagraphStyleCreation;
  QString error = failure;
  QString catalogueError;
  QStringList styles;
  if (m_document)
    styles = parseParagraphStyles(
        commandCatalogue(m_document.get(), ".uno:StyleApply"),
        &catalogueError);
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool historyChanged = m_document &&
      m_paragraphStyleCreationUndoBefore >= 0 &&
      undoAfter > m_paragraphStyleCreationUndoBefore && redoAfter == 0;
  const bool created = historyChanged && catalogueError.isEmpty() &&
      styles.contains(styleName);
  if (!m_document && error.isEmpty())
    error = "Paragraph-style context disappeared; unsaved state remains protected";
  if (!created && m_document) {
    const bool unchanged =
        undoAfter == m_paragraphStyleCreationUndoBefore &&
        redoAfter == m_paragraphStyleCreationRedoBefore &&
        catalogueError.isEmpty() && !styles.contains(styleName) &&
        paragraphSnapshot() == m_paragraphStyleCreationParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_paragraphStyleCreationCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_paragraphStyleCreationSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the paragraph-style catalogue unchanged");
      if (error.isEmpty())
        error = "LibreOffice did not create this paragraph style";
    } else {
      error = "LibreOffice did not confirm paragraph-style creation; unsaved state remains protected";
    }
  }
  if (created)
    error.clear();
  m_paragraphStyleCreationDeadline->stop();
  m_pendingParagraphStyleCreation.clear();
  m_paragraphStyleCreationIntent =
      m_paragraphStyleCreationContextGeneration = 0;
  m_paragraphStyleCreationUndoBefore = m_paragraphStyleCreationRedoBefore =
      m_paragraphStyleCreationCursorBefore =
      m_paragraphStyleCreationSelectionBefore = -1;
  m_paragraphStyleCreationParagraphBefore.clear();
  emit paragraphStyleCreationResult(epoch, intent, generation, styleName,
                                    created, styles, error);
  refreshTextContext();
}
void LibreOfficeWorker::deleteParagraphStyle(
    const QString &styleName, quint64 catalogueGeneration, quint64 epoch,
    quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Paragraph-style deletion rejected before mutation");
    emit paragraphStyleDeletionResult(epoch, intent, catalogueGeneration,
                                      styleName, false, {}, reason);
  };
  const bool validName = styleName == styleName.trimmed() &&
      !styleName.isEmpty() && styleName.size() <= 256 &&
      !styleName.contains(QChar::Null) && !styleName.contains('\n') &&
      !styleName.contains('\r');
  if (!catalogueGeneration || !m_imageViewWritable || !validName ||
      m_paragraphStyleDeletionIntent || m_paragraphStyleIntent ||
      m_paragraphStyleCreationIntent) {
    reject("Paragraph-style deletion is unavailable in the current native style context");
    return;
  }
  auto *d = m_document.get();
  if (!d) {
    reject("The document changed before the paragraph style was deleted");
    return;
  }
  QString catalogueError;
  const auto styles = parseParagraphStyles(
      commandCatalogue(d, ".uno:StyleApply"), &catalogueError);
  if (!catalogueError.isEmpty() || !styles.contains(styleName)) {
    reject("The paragraph style is no longer present; refresh Styles and choose it again");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Delete Style requires a reliable native history boundary");
    return;
  }
  m_pendingParagraphStyleDeletion = styleName;
  m_paragraphStyleDeletionCatalogueGeneration = catalogueGeneration;
  m_paragraphStyleDeletionIntent = intent;
  m_paragraphStyleDeletionUndoBefore = undoBefore;
  m_paragraphStyleDeletionRedoBefore = redoBefore;
  m_paragraphStyleDeletionDeadline->start(15000);
  const auto arguments = QJsonDocument(QJsonObject{
      {"Param", QJsonObject{{"type", "string"}, {"value", styleName}}},
      {"Family", QJsonObject{{"type", "short"}, {"value", 2}}}})
                             .toJson(QJsonDocument::Compact);
  d->pClass->postUnoCommand(d, ".uno:DeleteStyle",
                            arguments.constData(), true);
}
void LibreOfficeWorker::finishParagraphStyleDeletion(
    const QString &failure) {
  if (!m_paragraphStyleDeletionIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_paragraphStyleDeletionIntent;
  const auto generation = m_paragraphStyleDeletionCatalogueGeneration;
  const auto styleName = m_pendingParagraphStyleDeletion;
  QString error = failure;
  QString catalogueError;
  QStringList styles;
  if (m_document)
    styles = parseParagraphStyles(
        commandCatalogue(m_document.get(), ".uno:StyleApply"),
        &catalogueError);
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool deleted = m_document && catalogueError.isEmpty() &&
      !styles.contains(styleName) &&
      undoAfter > m_paragraphStyleDeletionUndoBefore && redoAfter == 0;
  if (!m_document && error.isEmpty())
    error = "Paragraph-style context disappeared; unsaved state remains protected";
  if (!deleted && m_document) {
    const bool unchanged = catalogueError.isEmpty() &&
        styles.contains(styleName) &&
        undoAfter == m_paragraphStyleDeletionUndoBefore &&
        redoAfter == m_paragraphStyleDeletionRedoBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the paragraph-style catalogue unchanged");
      if (error.isEmpty())
        error = "LibreOffice did not delete this paragraph style";
    } else {
      error = "LibreOffice did not confirm paragraph-style deletion; unsaved state remains protected";
    }
  }
  if (deleted)
    error.clear();
  m_paragraphStyleDeletionDeadline->stop();
  m_pendingParagraphStyleDeletion.clear();
  m_paragraphStyleDeletionIntent =
      m_paragraphStyleDeletionCatalogueGeneration = 0;
  m_paragraphStyleDeletionUndoBefore =
      m_paragraphStyleDeletionRedoBefore = -1;
  emit paragraphStyleDeletionResult(epoch, intent, generation, styleName,
                                    deleted, styles, error);
  refreshTextContext();
}
void LibreOfficeWorker::refreshParagraphStyleCatalogue() {
  if (!m_document)
    return;
  QString error;
  const auto styles = parseParagraphStyles(
      commandCatalogue(m_document.get(), ".uno:StyleApply"), &error);
  emit paragraphStyleCatalogueChanged(m_epoch, styles, error);
}
void LibreOfficeWorker::setLanguage(
    const QString &scope, const QString &language, const QString &expected,
    int cursor, int anchor, quint64 contextGeneration, quint64 epoch,
    quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Language selection rejected before mutation");
    emit languageSelectionResult(epoch, intent, contextGeneration, scope,
                                 language, false, reason);
  };
  const auto argument = languageArgument(scope, language);
  if (argument.isEmpty()) {
    reject("Unsupported language selection");
    return;
  }
  if (!contextGeneration || !m_imageViewWritable || m_languageIntent ||
      !m_languageStatusObserved ||
      (language == "LANGUAGE_NONE" && cursor == anchor)) {
    reject("Language selection is unavailable in the current native context");
    return;
  }
  if (scope == "Current" &&
      languageStatusMatchesName(m_nativeLanguageStatus, language)) {
    reject("The current selection already uses this language");
    return;
  }
  if (const auto contextError =
          textCaseContextError(expected, cursor, anchor, epoch);
      !contextError.isEmpty()) {
    reject("The text selection changed before language selection; choose it again");
    return;
  }
  auto *d = m_document.get();
  m_languageScope = scope;
  m_languageName = language;
  m_languageContextGeneration = contextGeneration;
  m_languageIntent = intent;
  m_languageUndoBefore = historyCount(false);
  m_languageParagraphBefore = paragraphSnapshot();
  m_languageCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_languageSelectionBefore = d->pClass->getSelectionType(d);
  m_languageDeadline->start(15000);
  const auto args = QJsonDocument(QJsonObject{
      {"Language", QJsonObject{{"type", "string"},
                               {"value", argument}}}})
                        .toJson(QJsonDocument::Compact);
  d->pClass->postUnoCommand(d, ".uno:LanguageStatus", args.constData(), true);
}
void LibreOfficeWorker::finishLanguageSelection(const QString &failure) {
  if (!m_languageIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_languageIntent;
  const auto generation = m_languageContextGeneration;
  const auto scope = m_languageScope;
  const auto language = m_languageName;
  QString error = failure;
  bool applied = false;
  if (m_document && m_languageUndoBefore >= 0)
    applied = historyCount(false) == m_languageUndoBefore + 1;
  if (!m_document && error.isEmpty())
    error = "Language-selection document context disappeared; unsaved state remains protected";
  if (!applied && m_document) {
    const bool unchanged = historyCount(false) == m_languageUndoBefore &&
        paragraphSnapshot() == m_languageParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_languageCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_languageSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the language unchanged");
      if (error.isEmpty())
        error = "The requested language is already effective or unavailable";
    } else if (error.isEmpty()) {
      error = "LibreOffice did not confirm language selection; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_languageDeadline->stop();
  m_languageScope.clear();
  m_languageName.clear();
  m_languageIntent = m_languageContextGeneration = 0;
  m_languageUndoBefore = m_languageCursorBefore =
      m_languageSelectionBefore = -1;
  m_languageParagraphBefore.clear();
  emit languageSelectionResult(epoch, intent, generation, scope, language,
                               applied, error);
  refreshTextContext();
}
QString LibreOfficeWorker::specialCharacterContextError(
    const QString &expected, int cursor, int anchor, quint64 epoch) const {
  const auto textCaseError = textCaseContextError(expected, cursor, anchor, epoch);
  if (!textCaseError.isEmpty())
    return "Special-character insertion requires the current native text selection";
  return {};
}
void LibreOfficeWorker::insertSpecialCharacter(
    const QString &symbols, const QString &fontName,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Special-character insertion rejected before mutation");
    emit specialCharacterResult(epoch, intent, contextGeneration, symbols,
                                fontName, false, reason);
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
  if (!validText(symbols, 64, false) ||
      !validText(fontName, 256, true)) {
    reject("Special-character text or font is invalid");
    return;
  }
  if (!contextGeneration || !m_imageViewWritable ||
      m_specialCharacterIntent || m_textCaseIntent) {
    reject("Special-character insertion is unavailable in the current native context");
    return;
  }
  if (const auto error =
          specialCharacterContextError(expectedText, cursor, anchor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  auto *d = m_document.get();
  const int start = qMin(cursor, anchor);
  const int end = qMax(cursor, anchor);
  m_specialCharacterSymbols = symbols;
  m_specialCharacterFontName = fontName;
  m_specialCharacterExpectedAfter = expectedText.left(start) + symbols +
                                    expectedText.mid(end);
  m_specialCharacterContextGeneration = contextGeneration;
  m_specialCharacterIntent = intent;
  m_specialCharacterUndoBefore = historyCount(false);
  m_specialCharacterParagraphBefore = paragraphSnapshot();
  m_specialCharacterCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_specialCharacterSelectionBefore = d->pClass->getSelectionType(d);
  m_specialCharacterFinishQueued = false;
  m_specialCharacterDeadline->start(15000);
  invalidateTableTextContext();
  QJsonObject arguments{
      {"Symbols", QJsonObject{{"type", "string"}, {"value", symbols}}}};
  if (!fontName.isEmpty())
    arguments.insert("FontName",
                     QJsonObject{{"type", "string"}, {"value", fontName}});
  const auto bytes = QJsonDocument(arguments).toJson(QJsonDocument::Compact);
  d->pClass->postUnoCommand(d, ".uno:InsertSymbol", bytes.constData(), true);
}
void LibreOfficeWorker::finishSpecialCharacter(const QString &failure) {
  if (!m_specialCharacterIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_specialCharacterIntent;
  const auto generation = m_specialCharacterContextGeneration;
  const auto symbols = m_specialCharacterSymbols;
  const auto fontName = m_specialCharacterFontName;
  QString error = failure;
  const auto after = m_document
      ? QJsonDocument::fromJson(paragraphSnapshot()).object()
            .value("content").toString()
      : QString();
  const bool inserted = m_document && m_specialCharacterUndoBefore >= 0 &&
      historyCount(false) == m_specialCharacterUndoBefore + 1 &&
      after == m_specialCharacterExpectedAfter;
  if (inserted) {
    error.clear();
  } else if (!m_document && error.isEmpty()) {
    error = "Special-character document context disappeared; unsaved state remains protected";
  } else if (m_document) {
    const bool unchanged = historyCount(false) == m_specialCharacterUndoBefore &&
        paragraphSnapshot() == m_specialCharacterParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_specialCharacterCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_specialCharacterSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice rejected special-character insertion without changing the document");
      if (error.isEmpty())
        error = "LibreOffice rejected special-character insertion";
    } else {
      error = "LibreOffice did not confirm special-character insertion; unsaved state remains protected";
    }
  }
  m_specialCharacterDeadline->stop();
  m_specialCharacterSymbols.clear();
  m_specialCharacterFontName.clear();
  m_specialCharacterExpectedAfter.clear();
  m_specialCharacterIntent = m_specialCharacterContextGeneration = 0;
  m_specialCharacterUndoBefore = m_specialCharacterCursorBefore =
      m_specialCharacterSelectionBefore = -1;
  m_specialCharacterParagraphBefore.clear();
  m_specialCharacterFinishQueued = false;
  emit specialCharacterResult(epoch, intent, generation, symbols, fontName,
                              inserted, error);
  refreshTextContext();
}

void LibreOfficeWorker::updateCurrentField(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &reason) {
    emit currentFieldUpdateResult(epoch, ticket, contextGeneration, false,
                                  false, reason);
  };
  if (!ticket || ticket <= m_lastCurrentFieldUpdateTicket ||
      !contextGeneration || !m_imageViewWritable ||
      !textCaseContextError(expectedText, cursor, anchor, epoch).isEmpty()) {
    reject("Update Selected Field requires the current writable text context");
    return;
  }
  auto *document = m_document.get();
  if (!document || anchor != cursor ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType) ||
      document->pClass->getSelectionType(document) != LOK_SELTYPE_NONE ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, updateWriterCurrentField) ||
      !document->pClass->updateWriterCurrentField) {
    reject("Update Selected Field is unavailable in the current native field context");
    return;
  }

  QString stateError;
  const auto field = writerCurrentFieldState(document, &stateError);
  if (!field || !field->available) {
    reject(stateError.isEmpty()
               ? QStringLiteral("No supported writable field is selected")
               : stateError);
    return;
  }

  m_lastCurrentFieldUpdateTicket = ticket;
  char *raw = document->pClass->updateWriterCurrentField(
      document, field->identity.toUtf8().constData());
  const QByteArray receiptBytes(raw ? raw : "");
  free(raw);
  QString receiptError;
  const auto receipt = parseKitCurrentFieldUpdateReceipt(
      receiptBytes, field->viewId, field->identity, &receiptError);
  if (!receipt) {
    reject(receiptError);
    return;
  }
  if (receipt->status == KitCurrentFieldUpdateStatus::Unsafe) {
    reject("Writer current-field update violated the no-history operation contract");
    return;
  }
  if (receipt->status == KitCurrentFieldUpdateStatus::Rejected) {
    reject(QStringLiteral("Writer rejected Update Selected Field: ") +
           receipt->nativeStatus);
    refreshTextContext();
    return;
  }

  const bool updated =
      receipt->status == KitCurrentFieldUpdateStatus::Applied;
  emit currentFieldUpdateResult(epoch, ticket, contextGeneration, updated,
                                !updated, {});
  refreshTextContext();
}
void LibreOfficeWorker::insertTableOfContents(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Table-of-contents insertion rejected before mutation");
    emit tableOfContentsResult(epoch, intent, contextGeneration, false,
                               reason);
  };
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  if (!contextGeneration || !m_tableOfContentsEnabled ||
      !m_imageViewWritable || m_tableOfContentsIntent ||
      m_tableOfContentsUpdateIntent || m_tableOfContentsRemovalIntent ||
      m_tableOfContentsEditIntent || m_tableCaptionIntent ||
      m_bookmarkState->navigationTicket) {
    reject(
        "Table-of-contents insertion is unavailable in the current native context");
    return;
  }
  if (const auto error = insertionContextError(expectedText, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  auto *document = m_document.get();
  m_tableOfContentsIntent = intent;
  m_tableOfContentsContextGeneration = contextGeneration;
  m_tableOfContentsUndoBefore = historyCount(false);
  m_tableOfContentsParagraphBefore = paragraphSnapshot();
  m_tableOfContentsCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_tableOfContentsSelectionBefore =
      document->pClass->getSelectionType(document);
  m_tableOfContentsWindowId = 0;
  m_tableOfContentsResponseSent = false;
  m_tableOfContentsDialogClosed = false;
  m_tableOfContentsFinishQueued = false;
  m_tableOfContentsDeadline->start(15000);
  invalidateTableTextContext();
  document->pClass->postUnoCommand(document, ".uno:InsertMultiIndex", nullptr,
                                   true);
}
void LibreOfficeWorker::cancelTableOfContentsDialog() {
  if (!m_document || !m_tableOfContentsWindowId ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray arguments =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(
      m_document.get(), m_tableOfContentsWindowId, arguments.constData());
}
void LibreOfficeWorker::finishTableOfContents(const QString &failure) {
  if (!m_tableOfContentsIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableOfContentsIntent;
  const auto generation = m_tableOfContentsContextGeneration;
  QString error = failure;
  const bool inserted = m_document && m_tableOfContentsResponseSent &&
      m_tableOfContentsDialogClosed && m_tableOfContentsUndoBefore >= 0 &&
      historyCount(false) == m_tableOfContentsUndoBefore + 1;
  if (inserted) {
    error.clear();
  } else if (!m_document && error.isEmpty()) {
    error =
        "Table-of-contents document context disappeared; unsaved state remains protected";
  } else if (m_document) {
    const bool unchanged =
        historyCount(false) == m_tableOfContentsUndoBefore &&
        paragraphSnapshot() == m_tableOfContentsParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableOfContentsCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableOfContentsSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice rejected table-of-contents insertion without changing the document");
      if (error.isEmpty())
        error = "LibreOffice rejected table-of-contents insertion";
    } else {
      error =
          "LibreOffice did not confirm table-of-contents insertion; unsaved state remains protected";
    }
  }
  m_tableOfContentsDeadline->stop();
  m_tableOfContentsIntent = m_tableOfContentsContextGeneration = 0;
  m_tableOfContentsWindowId = 0;
  m_tableOfContentsUndoBefore = m_tableOfContentsCursorBefore =
      m_tableOfContentsSelectionBefore = -1;
  m_tableOfContentsParagraphBefore.clear();
  m_tableOfContentsResponseSent = m_tableOfContentsDialogClosed =
      m_tableOfContentsFinishQueued = false;
  emit tableOfContentsResult(epoch, intent, generation, inserted, error);
  refreshTextContext();
}
QString LibreOfficeWorker::indexEntryContextError(
    const QString &selectedText, const QString &expectedText, int cursor,
    int anchor, quint64 epoch) const {
  if (selectedText.isEmpty() || selectedText.size() > 4096 ||
      cursor == anchor)
    return "Index Entry insertion requires a bounded native text selection";
  if (!textCaseContextError(expectedText, cursor, anchor, epoch).isEmpty())
    return "The text selection changed before Index Entry insertion; choose the action again";
  const int begin = qMin(cursor, anchor);
  const int end = qMax(cursor, anchor);
  if (begin < 0 || end > expectedText.size() ||
      expectedText.mid(begin, end - begin) != selectedText)
    return "The selected Index Entry text changed before insertion";
  return {};
}

void LibreOfficeWorker::insertIndexEntry(
    const QString &selectedText, const QString &expectedText, int cursor,
    int anchor, quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Index Entry insertion rejected before mutation");
    emit indexEntryResult(epoch, intent, contextGeneration, selectedText,
                          false, reason);
  };
  auto *document = m_document.get();
  auto *state = m_indexEntryState.get();
  if (!document || epoch != m_epoch || !intent || !contextGeneration ||
      !state->enabled || state->intent || !m_imageViewWritable ||
      bookmarkNavigationConflictPending() ||
      !lokSupportsJsDialog(document)) {
    reject("Index Entry insertion is unavailable in the current native text context");
    return;
  }
  if (const auto error = indexEntryContextError(
          selectedText, expectedText, cursor, anchor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Index Entry insertion requires observable document history");
    return;
  }
  state->selectedText = selectedText;
  state->intent = intent;
  state->contextGeneration = contextGeneration;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->paragraphBefore = paragraphSnapshot();
  state->cursorBefore = document->pClass->getA11yCaretPosition(document);
  state->selectionBefore = document->pClass->getSelectionType(document);
  state->deadline->start(15000);
  invalidateTableTextContext();
  document->pClass->postUnoCommand(
      document, ".uno:InsertIndexesEntry", nullptr, true);
}

void LibreOfficeWorker::closeIndexEntryDialog() {
  auto *state = m_indexEntryState.get();
  if (!m_document || !state->windowId || state->dialogClosed ||
      state->closeSent)
    return;
  state->closeSent = true;
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:InsertIndexesEntry", nullptr, true);
}

void LibreOfficeWorker::finishIndexEntry(const QString &failure) {
  auto *state = m_indexEntryState.get();
  if (!state->intent)
    return;
  const auto epoch = m_epoch;
  const auto intent = state->intent;
  const auto generation = state->contextGeneration;
  const auto selectedText = state->selectedText;
  QString error = failure;
  const bool inserted = m_document && error.isEmpty() && state->insertSent &&
      state->closeSent && state->dialogClosed && state->undoBefore >= 0 &&
      historyCount(false) == state->undoBefore + 1 &&
      historyCount(true) == 0;
  if (!inserted && error.isEmpty())
    error = "LibreOffice did not confirm Index Entry insertion; unsaved state remains protected";
  const bool unchanged = m_document && !state->insertSent &&
      historyCount(false) == state->undoBefore &&
      historyCount(true) == state->redoBefore &&
      paragraphSnapshot() == state->paragraphBefore &&
      m_document->pClass->getA11yCaretPosition(m_document.get()) ==
          state->cursorBefore &&
      m_document->pClass->getSelectionType(m_document.get()) ==
          state->selectionBefore;
  if (!inserted && unchanged)
    emit editUnchanged(epoch, intent,
                       "LibreOffice rejected Index Entry insertion without changing the document");
  closeIndexEntryDialog();
  state->reset();
  emit indexEntryResult(epoch, intent, generation, selectedText, inserted,
                        error);
  refreshTextContext();
}

void LibreOfficeWorker::insertTableCaption(
    const QString &caption, const QString &expectedText, int cursor, int row,
    int column, int rows, int columns, quint64 contextGeneration,
    quint64 tableContextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Table-caption insertion rejected before mutation");
    emit tableCaptionResult(epoch, intent, contextGeneration,
                            tableContextGeneration, caption, false, reason);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !intent || !contextGeneration ||
      !tableContextGeneration || !validCaption(caption) ||
      !m_tableCaptionEnabled || !m_imageViewWritable ||
      m_tableCaptionIntent || bookmarkNavigationConflictPending() ||
      !lokSupportsJsDialog(document)) {
    reject("Caption insertion is unavailable in the current native table context");
    return;
  }
  if (const auto error = insertionContextError(expectedText, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  if (tableContextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn || rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 0 || column < 0 ||
      row >= rows || column >= columns) {
    reject("The table cell changed before caption insertion");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Caption insertion requires observable document history");
    return;
  }
  m_tableCaptionText = caption;
  m_tableCaptionGraphicId.clear();
  m_tableCaptionIntent = intent;
  m_tableCaptionContextGeneration = contextGeneration;
  m_tableCaptionTableContextGeneration = tableContextGeneration;
  m_tableCaptionGraphicGeneration = 0;
  m_tableCaptionImageTarget = false;
  m_tableCaptionUndoBefore = undoBefore;
  m_tableCaptionRedoBefore = redoBefore;
  m_tableCaptionParagraphBefore = paragraphSnapshot();
  m_tableCaptionCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_tableCaptionSelectionBefore = document->pClass->getSelectionType(document);
  m_tableCaptionWindowId = 0;
  m_tableCaptionResponseSent = false;
  m_tableCaptionDialogClosed = false;
  m_tableCaptionFinishQueued = false;
  m_tableCaptionDeadline->start(15000);
  invalidateTableTextContext();
  document->pClass->postUnoCommand(
      document, ".uno:InsertCaptionDialog", nullptr, true);
}
void LibreOfficeWorker::insertImageCaption(
    const QString &caption, const QString &graphicId,
    quint64 graphicGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Image-caption insertion rejected before mutation");
    emit imageCaptionResult(epoch, intent, graphicGeneration, graphicId,
                            caption, false, reason);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !intent || graphicId.isEmpty() ||
      !graphicGeneration || !validCaption(caption) || !m_tableCaptionEnabled ||
      !m_imageViewWritable || m_tableCaptionIntent ||
      bookmarkNavigationConflictPending() ||
      !lokSupportsJsDialog(document)) {
    reject("Caption insertion is unavailable for the current native image selection");
    return;
  }
  if (!m_graphicSelectionKnown || !m_graphicSelectionActive ||
      graphicId != m_writerGraphicId ||
      graphicGeneration != m_graphicGeneration) {
    reject("The selected image changed before caption insertion");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Caption insertion requires observable document history");
    return;
  }
  m_tableCaptionText = caption;
  m_tableCaptionGraphicId = graphicId;
  m_tableCaptionIntent = intent;
  m_tableCaptionContextGeneration = 0;
  m_tableCaptionTableContextGeneration = 0;
  m_tableCaptionGraphicGeneration = graphicGeneration;
  m_tableCaptionImageTarget = true;
  m_tableCaptionUndoBefore = undoBefore;
  m_tableCaptionRedoBefore = redoBefore;
  m_tableCaptionParagraphBefore.clear();
  m_tableCaptionCursorBefore = document->pClass->getA11yCaretPosition(document);
  m_tableCaptionSelectionBefore = document->pClass->getSelectionType(document);
  m_tableCaptionWindowId = 0;
  m_tableCaptionResponseSent = false;
  m_tableCaptionDialogClosed = false;
  m_tableCaptionFinishQueued = false;
  m_tableCaptionDeadline->start(15000);
  document->pClass->postUnoCommand(
      document, ".uno:InsertCaptionDialog", nullptr, true);
}
void LibreOfficeWorker::cancelTableCaptionDialog() {
  if (!m_document || !m_tableCaptionWindowId ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray arguments =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(
      m_document.get(), m_tableCaptionWindowId, arguments.constData());
}
void LibreOfficeWorker::finishTableCaption(const QString &failure) {
  if (!m_tableCaptionIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableCaptionIntent;
  const auto generation = m_tableCaptionContextGeneration;
  const auto tableGeneration = m_tableCaptionTableContextGeneration;
  const auto graphicGeneration = m_tableCaptionGraphicGeneration;
  const auto graphicId = m_tableCaptionGraphicId;
  const bool imageTarget = m_tableCaptionImageTarget;
  const auto caption = m_tableCaptionText;
  QString error = failure;
  const bool inserted = m_document && m_tableCaptionResponseSent &&
      m_tableCaptionDialogClosed && m_tableCaptionUndoBefore >= 0 &&
      historyCount(false) == m_tableCaptionUndoBefore + 1 &&
      historyCount(true) == 0;
  if (inserted) {
    error.clear();
  } else if (!m_document && error.isEmpty()) {
    error = imageTarget
        ? "Image-caption document context disappeared; unsaved state remains protected"
        : "Table-caption document context disappeared; unsaved state remains protected";
  } else if (m_document) {
    const bool unchanged = !m_tableCaptionResponseSent &&
        historyCount(false) == m_tableCaptionUndoBefore &&
        historyCount(true) == m_tableCaptionRedoBefore &&
        (imageTarget
             ? m_writerGraphicId == graphicId &&
                 m_graphicGeneration == graphicGeneration &&
                 m_graphicSelectionKnown && m_graphicSelectionActive
             : paragraphSnapshot() == m_tableCaptionParagraphBefore) &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableCaptionCursorBefore &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableCaptionSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          imageTarget
              ? "LibreOffice rejected image-caption insertion without changing the document"
              : "LibreOffice rejected table-caption insertion without changing the document");
      if (error.isEmpty())
        error = imageTarget
            ? "LibreOffice rejected image-caption insertion"
            : "LibreOffice rejected table-caption insertion";
    } else {
      error = imageTarget
          ? "LibreOffice did not confirm image-caption insertion; unsaved state remains protected"
          : "LibreOffice did not confirm table-caption insertion; unsaved state remains protected";
    }
  }
  m_tableCaptionDeadline->stop();
  m_tableCaptionText.clear();
  m_tableCaptionGraphicId.clear();
  m_tableCaptionIntent = m_tableCaptionContextGeneration =
      m_tableCaptionTableContextGeneration = 0;
  m_tableCaptionGraphicGeneration = 0;
  m_tableCaptionWindowId = 0;
  m_tableCaptionUndoBefore = m_tableCaptionRedoBefore =
      m_tableCaptionCursorBefore = m_tableCaptionSelectionBefore = -1;
  m_tableCaptionParagraphBefore.clear();
  m_tableCaptionResponseSent = m_tableCaptionDialogClosed =
      m_tableCaptionFinishQueued = false;
  m_tableCaptionImageTarget = false;
  if (imageTarget)
    emit imageCaptionResult(epoch, intent, graphicGeneration, graphicId,
                            caption, inserted, error);
  else
    emit tableCaptionResult(epoch, intent, generation, tableGeneration,
                            caption, inserted, error);
  refreshTextContext();
}
QString LibreOfficeWorker::tableOfContentsUpdateContextError(
    const QString &expected, int cursor, quint64 epoch) const {
  const auto error = insertionContextError(expected, cursor, epoch);
  if (!error.isEmpty())
    return error;
  return m_tableOfContentsUpdateEnabled
      ? QString()
      : QStringLiteral(
            "The cursor is no longer inside the current table of contents");
}
void LibreOfficeWorker::updateTableOfContents(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Table-of-contents update rejected before mutation");
    emit tableOfContentsUpdateResult(epoch, intent, contextGeneration, false,
                                     reason);
  };
  if (!contextGeneration || !m_imageViewWritable ||
      m_tableOfContentsUpdateIntent || m_tableOfContentsRemovalIntent ||
      m_tableOfContentsEditIntent || m_tableOfContentsIntent ||
      m_tableCaptionIntent ||
      m_formulaObjectIntent || m_specialCharacterIntent || m_textCaseIntent ||
      m_bookmarkState->navigationTicket) {
    reject(
        "Table-of-contents update is unavailable in the current native context");
    return;
  }
  if (const auto error = tableOfContentsUpdateContextError(
          expectedText, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  auto *document = m_document.get();
  m_tableOfContentsUpdateIntent = intent;
  m_tableOfContentsUpdateContextGeneration = contextGeneration;
  m_tableOfContentsUpdateUndoBefore = historyCount(false);
  m_tableOfContentsUpdateParagraphBefore = paragraphSnapshot();
  m_tableOfContentsUpdateCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_tableOfContentsUpdateSelectionBefore =
      document->pClass->getSelectionType(document);
  m_tableOfContentsUpdateFinishQueued = false;
  m_tableOfContentsUpdateDeadline->start(15000);
  invalidateTableTextContext();
  document->pClass->postUnoCommand(document, ".uno:UpdateCurIndex", nullptr,
                                   true);
}
void LibreOfficeWorker::finishTableOfContentsUpdate(const QString &failure) {
  if (!m_tableOfContentsUpdateIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableOfContentsUpdateIntent;
  const auto generation = m_tableOfContentsUpdateContextGeneration;
  QString error = failure;
  const bool updated = m_document && m_tableOfContentsUpdateUndoBefore >= 0 &&
      historyCount(false) == m_tableOfContentsUpdateUndoBefore + 1;
  if (updated) {
    error.clear();
  } else if (!m_document && error.isEmpty()) {
    error =
        "Table-of-contents document context disappeared; unsaved state remains protected";
  } else if (m_document) {
    const bool unchanged =
        historyCount(false) == m_tableOfContentsUpdateUndoBefore &&
        paragraphSnapshot() == m_tableOfContentsUpdateParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableOfContentsUpdateCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableOfContentsUpdateSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice rejected table-of-contents update without changing the document");
      if (error.isEmpty())
        error = "LibreOffice rejected table-of-contents update";
    } else {
      error =
          "LibreOffice did not confirm table-of-contents update; unsaved state remains protected";
    }
  }
  m_tableOfContentsUpdateDeadline->stop();
  m_tableOfContentsUpdateIntent =
      m_tableOfContentsUpdateContextGeneration = 0;
  m_tableOfContentsUpdateUndoBefore = m_tableOfContentsUpdateCursorBefore =
      m_tableOfContentsUpdateSelectionBefore = -1;
  m_tableOfContentsUpdateParagraphBefore.clear();
  m_tableOfContentsUpdateFinishQueued = false;
  emit tableOfContentsUpdateResult(epoch, intent, generation, updated, error);
  refreshTextContext();
}
void LibreOfficeWorker::updateFields(quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Field update rejected before mutation");
    emit fieldsUpdateResult(epoch, intent, false, reason);
  };
  if (epoch != m_epoch || !intent || !m_document || m_documentReadOnly ||
      !m_imageViewWritable || m_fieldsUpdateIntent ||
      bookmarkNavigationConflictPending()) {
    reject("Field update is unavailable in the current native context");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("LibreOffice did not expose reliable field-update history state");
    return;
  }
  m_fieldsUpdateIntent = intent;
  m_fieldsUpdateUndoBefore = undoBefore;
  m_fieldsUpdateRedoBefore = redoBefore;
  m_fieldsUpdateFinishQueued = false;
  m_fieldsUpdateDeadline->start(15000);
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:UpdateFields",
                                     nullptr, true);
}
void LibreOfficeWorker::finishFieldsUpdate(const QString &failure) {
  if (!m_fieldsUpdateIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_fieldsUpdateIntent;
  QString error = failure;
  bool refreshed = false;
  if (m_document && error.isEmpty()) {
    const int undoAfter = historyCount(false);
    const int redoAfter = historyCount(true);
    if (undoAfter == m_fieldsUpdateUndoBefore &&
        redoAfter == m_fieldsUpdateRedoBefore) {
      refreshed = true;
    } else {
      error =
          "Field update changed native Undo/Redo history unexpectedly; unsaved state remains protected";
    }
  } else if (!m_document && error.isEmpty()) {
    error =
        "Field-update document context disappeared; unsaved state remains protected";
  }
  m_fieldsUpdateDeadline->stop();
  m_fieldsUpdateIntent = 0;
  m_fieldsUpdateUndoBefore = m_fieldsUpdateRedoBefore = -1;
  m_fieldsUpdateFinishQueued = false;
  emit fieldsUpdateResult(epoch, intent, refreshed, error);
  refreshTextContext();
}
void LibreOfficeWorker::removeTableOfContents(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Table-of-contents removal rejected before mutation");
    emit tableOfContentsRemovalResult(epoch, intent, contextGeneration, false,
                                      reason);
  };
  if (!contextGeneration || !m_imageViewWritable ||
      m_tableOfContentsRemovalIntent || m_tableOfContentsUpdateIntent ||
      m_tableOfContentsEditIntent || m_tableOfContentsIntent ||
      m_tableCaptionIntent ||
      m_formulaObjectIntent ||
      m_specialCharacterIntent || m_textCaseIntent ||
      m_bookmarkState->navigationTicket) {
    reject(
        "Table-of-contents removal is unavailable in the current native context");
    return;
  }
  if (const auto error = tableOfContentsUpdateContextError(
          expectedText, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  auto *document = m_document.get();
  m_tableOfContentsRemovalIntent = intent;
  m_tableOfContentsRemovalContextGeneration = contextGeneration;
  m_tableOfContentsRemovalUndoBefore = historyCount(false);
  m_tableOfContentsRemovalParagraphBefore = paragraphSnapshot();
  m_tableOfContentsRemovalCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_tableOfContentsRemovalSelectionBefore =
      document->pClass->getSelectionType(document);
  m_tableOfContentsRemovalFinishQueued = false;
  m_tableOfContentsRemovalDeadline->start(15000);
  invalidateTableTextContext();
  document->pClass->postUnoCommand(document, ".uno:RemoveTableOf", nullptr,
                                   true);
}
void LibreOfficeWorker::finishTableOfContentsRemoval(const QString &failure) {
  if (!m_tableOfContentsRemovalIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableOfContentsRemovalIntent;
  const auto generation = m_tableOfContentsRemovalContextGeneration;
  QString error = failure;
  const bool removed = m_document && m_tableOfContentsRemovalUndoBefore >= 0 &&
      historyCount(false) == m_tableOfContentsRemovalUndoBefore + 1;
  if (removed) {
    error.clear();
  } else if (!m_document && error.isEmpty()) {
    error =
        "Table-of-contents document context disappeared; unsaved state remains protected";
  } else if (m_document) {
    const bool unchanged =
        historyCount(false) == m_tableOfContentsRemovalUndoBefore &&
        paragraphSnapshot() == m_tableOfContentsRemovalParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableOfContentsRemovalCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableOfContentsRemovalSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice rejected table-of-contents removal without changing the document");
      if (error.isEmpty())
        error = "LibreOffice rejected table-of-contents removal";
    } else {
      error =
          "LibreOffice did not confirm table-of-contents removal; unsaved state remains protected";
    }
  }
  m_tableOfContentsRemovalDeadline->stop();
  m_tableOfContentsRemovalIntent =
      m_tableOfContentsRemovalContextGeneration = 0;
  m_tableOfContentsRemovalUndoBefore = m_tableOfContentsRemovalCursorBefore =
      m_tableOfContentsRemovalSelectionBefore = -1;
  m_tableOfContentsRemovalParagraphBefore.clear();
  m_tableOfContentsRemovalFinishQueued = false;
  emit tableOfContentsRemovalResult(epoch, intent, generation, removed, error);
  refreshTextContext();
}
void LibreOfficeWorker::editTableOfContents(
    const QString &title, const QString &expectedText, int cursor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Table-of-contents edit rejected before mutation");
    emit tableOfContentsEditResult(epoch, intent, contextGeneration, title,
                                   false, reason);
  };
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  if (!contextGeneration || title.isEmpty() || title.size() > 256 ||
      !m_imageViewWritable || m_tableOfContentsEditIntent ||
      m_tableOfContentsRemovalIntent || m_tableOfContentsUpdateIntent ||
      m_tableOfContentsIntent || m_tableCaptionIntent || m_formulaObjectIntent ||
      m_specialCharacterIntent || m_textCaseIntent ||
      m_bookmarkState->navigationTicket) {
    reject(
        "Table-of-contents edit is unavailable in the current native context");
    return;
  }
  if (const auto error = tableOfContentsUpdateContextError(
          expectedText, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  auto *document = m_document.get();
  m_tableOfContentsEditTitle = title;
  m_tableOfContentsEditIntent = intent;
  m_tableOfContentsEditContextGeneration = contextGeneration;
  m_tableOfContentsEditUndoBefore = historyCount(false);
  m_tableOfContentsEditParagraphBefore = paragraphSnapshot();
  m_tableOfContentsEditCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_tableOfContentsEditSelectionBefore =
      document->pClass->getSelectionType(document);
  m_tableOfContentsEditWindowId = 0;
  m_tableOfContentsEditResponseSent = false;
  m_tableOfContentsEditDialogClosed = false;
  m_tableOfContentsEditFinishQueued = false;
  m_tableOfContentsEditDeadline->start(15000);
  invalidateTableTextContext();
  document->pClass->postUnoCommand(document, ".uno:EditCurIndex", nullptr,
                                   true);
}
void LibreOfficeWorker::cancelTableOfContentsEditDialog() {
  if (!m_document || !m_tableOfContentsEditWindowId ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray arguments =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(
      m_document.get(), m_tableOfContentsEditWindowId, arguments.constData());
}
void LibreOfficeWorker::finishTableOfContentsEdit(const QString &failure) {
  if (!m_tableOfContentsEditIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableOfContentsEditIntent;
  const auto generation = m_tableOfContentsEditContextGeneration;
  const auto title = m_tableOfContentsEditTitle;
  QString error = failure;
  const bool edited = m_document && m_tableOfContentsEditResponseSent &&
      m_tableOfContentsEditDialogClosed &&
      m_tableOfContentsEditUndoBefore >= 0 &&
      historyCount(false) == m_tableOfContentsEditUndoBefore + 1;
  if (edited) {
    error.clear();
  } else if (!m_document && error.isEmpty()) {
    error =
        "Table-of-contents document context disappeared; unsaved state remains protected";
  } else if (m_document) {
    const bool unchanged =
        historyCount(false) == m_tableOfContentsEditUndoBefore &&
        paragraphSnapshot() == m_tableOfContentsEditParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableOfContentsEditCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableOfContentsEditSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice rejected table-of-contents edit without changing the document");
      if (error.isEmpty())
        error = "LibreOffice rejected table-of-contents edit";
    } else {
      error =
          "LibreOffice did not confirm table-of-contents edit; unsaved state remains protected";
    }
  }
  m_tableOfContentsEditDeadline->stop();
  m_tableOfContentsEditTitle.clear();
  m_tableOfContentsEditIntent =
      m_tableOfContentsEditContextGeneration = 0;
  m_tableOfContentsEditWindowId = 0;
  m_tableOfContentsEditUndoBefore = m_tableOfContentsEditCursorBefore =
      m_tableOfContentsEditSelectionBefore = -1;
  m_tableOfContentsEditParagraphBefore.clear();
  m_tableOfContentsEditResponseSent = m_tableOfContentsEditDialogClosed =
      m_tableOfContentsEditFinishQueued = false;
  emit tableOfContentsEditResult(epoch, intent, generation, title, edited,
                                 error);
  refreshTextContext();
}
void LibreOfficeWorker::insertFormulaObject(
    const QString &expectedText, int cursor, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Formula Object insertion rejected before mutation");
    emit formulaObjectResult(epoch, intent, contextGeneration, false, reason);
  };
  // Embedded Math teardown requires the Escape/poll barrier in shutdown().
  if (!m_loopRunning || !contextGeneration || !m_imageViewWritable || m_formulaObjectIntent ||
      m_tableOfContentsIntent || m_tableOfContentsUpdateIntent ||
      m_tableOfContentsRemovalIntent || m_tableOfContentsEditIntent ||
      m_tableCaptionIntent ||
      m_specialCharacterIntent || m_textCaseIntent ||
      m_bookmarkState->navigationTicket) {
    reject("Formula Object insertion is unavailable in the current native context");
    return;
  }
  if (const auto error = insertionContextError(expectedText, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  auto *document = m_document.get();
  m_formulaObjectIntent = intent;
  m_formulaObjectContextGeneration = contextGeneration;
  m_formulaObjectUndoBefore = historyCount(false);
  m_formulaObjectParagraphBefore = paragraphSnapshot();
  m_formulaObjectCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_formulaObjectSelectionBefore =
      document->pClass->getSelectionType(document);
  m_formulaObjectFinishQueued = false;
  m_formulaObjectDeadline->start(15000);
  invalidateTableTextContext();
  document->pClass->postUnoCommand(
      document, ".uno:InsertObjectStarMath", nullptr, true);
}
void LibreOfficeWorker::finishFormulaObject(const QString &failure) {
  if (!m_formulaObjectIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_formulaObjectIntent;
  const auto generation = m_formulaObjectContextGeneration;
  QString error = failure;
  const bool inserted = m_document && m_formulaObjectUndoBefore >= 0 &&
      historyCount(false) == m_formulaObjectUndoBefore + 1;
  if (inserted) {
    error.clear();
    m_formulaObjectEditorActive = true;
  } else if (!m_document && error.isEmpty()) {
    error =
        "Formula Object document context disappeared; unsaved state remains protected";
  } else if (m_document) {
    const bool unchanged =
        historyCount(false) == m_formulaObjectUndoBefore &&
        paragraphSnapshot() == m_formulaObjectParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_formulaObjectCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_formulaObjectSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice rejected Formula Object insertion without changing the document");
      if (error.isEmpty())
        error = "LibreOffice rejected Formula Object insertion";
    } else {
      error =
          "LibreOffice did not confirm Formula Object insertion; unsaved state remains protected";
    }
  }
  m_formulaObjectDeadline->stop();
  m_formulaObjectIntent = m_formulaObjectContextGeneration = 0;
  m_formulaObjectUndoBefore = m_formulaObjectCursorBefore =
      m_formulaObjectSelectionBefore = -1;
  m_formulaObjectParagraphBefore.clear();
  m_formulaObjectFinishQueued = false;
  emit formulaObjectResult(epoch, intent, generation, inserted, error);
}
void LibreOfficeWorker::insertReference(const QString &target,
                                        const QString &expectedText, int cursor,
                                        quint64 contextGeneration,
                                        quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Cross-reference insertion rejected before mutation");
    emit referenceInsertionResult(epoch, intent, contextGeneration, target,
                                  false, reason);
  };
  if (const auto error = referenceTargetError(target); !error.isEmpty()) {
    reject(error); return;
  }
  if (!contextGeneration || !m_referenceState->enabled || !m_imageViewWritable ||
      m_referenceState->intent) {
    reject("Cross-reference insertion is unavailable in the current native context");
    return;
  }
  if (const auto error = insertionContextError(expectedText, cursor, epoch);
      !error.isEmpty()) {
    reject(error); return;
  }
  const auto catalogue = parseBookmarkCatalogue(commandCatalogue(
      m_document.get(), bookmarkCatalogueCommand(target).constData()));
  if (!catalogue.error.isEmpty()) {
    reject(catalogue.error); return;
  }
  if (!catalogue.names.contains(target)) {
    reject("The selected bookmark no longer exists"); return;
  }
  auto *d = m_document.get();
  m_referenceState->begin(
      target, contextGeneration, intent, historyCount(false),
      paragraphSnapshot(), d->pClass->getA11yCaretPosition(d),
      d->pClass->getSelectionType(d));
  invalidateTableTextContext();
  const auto arguments = pageReferenceArguments(target);
  d->pClass->postUnoCommand(d, ".uno:InsertField", arguments.constData(), true);
}
void LibreOfficeWorker::finishReferenceInsertion() {
  if (!m_referenceState->intent || !m_document) return;
  const auto epoch = m_epoch;
  const auto intent = m_referenceState->intent;
  const auto generation = m_referenceState->contextGeneration;
  const auto target = m_referenceState->target;
  const auto decision = m_referenceState->resolve(
      historyCount(false), paragraphSnapshot(),
      m_document->pClass->getA11yCaretPosition(m_document.get()),
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType)
          ? m_document->pClass->getSelectionType(m_document.get())
          : -2);
  if (decision.unchanged)
    emit editUnchanged(epoch, intent, decision.error);
  emit referenceInsertionResult(epoch, intent, generation, target,
                                decision.inserted, decision.error);
}
QString LibreOfficeWorker::commentContextError(const QString &expected,
                                               int cursor, int anchor,
                                               quint64 epoch) const {
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || m_composing || m_nonTextContext ||
      m_contextNeedsParagraph || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || expected.size() > 65536 ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition))
    return "Comment insertion requires a current native text context";
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                         .object().value("success");
  free(raw);
  if (state != QJsonValue(false) &&
      state != QJsonValue(QStringLiteral("false")))
    return "Comment insertion requires a verified writable document";
  raw = d->pClass->getA11yFocusedParagraph(d);
  const auto context = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                           .object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const int selection = d->pClass->getSelectionType(d);
  const bool collapsed = selection == LOK_SELTYPE_NONE && startOk && endOk &&
      ((start == -1 && end == -1) ||
       (start == cursor && end == cursor && anchor == cursor));
  const bool selected = selection == LOK_SELTYPE_TEXT && startOk && endOk &&
      start == anchor && end == cursor && anchor != cursor;
  if (!context.contains("content") ||
      context.value("content").toString() != expected || cursor < 0 ||
      cursor > expected.size() || anchor < 0 || anchor > expected.size() ||
      d->pClass->getA11yCaretPosition(d) != cursor ||
      (!collapsed && !selected))
    return "The text selection changed before comment insertion; choose the action again";
  return {};
}
void LibreOfficeWorker::insertComment(
    const QString &text, const QString &author, const QString &expectedText,
    int cursor, int anchor, quint64 contextGeneration, quint64 epoch,
    quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Comment insertion rejected before mutation");
    emit commentInsertionResult(epoch, intent, contextGeneration, text,
                                author, false, reason);
  };
  if (const auto error = commentInputError(text, author); !error.isEmpty()) {
    reject(error); return;
  }
  if (!contextGeneration || !m_commentEnabled || !m_imageViewWritable ||
      m_commentIntent || m_commentDeletionIntent) {
    reject("Comment insertion is unavailable in the current native context");
    return;
  }
  if (const auto error =
          commentContextError(expectedText, cursor, anchor, epoch);
      !error.isEmpty()) {
    reject(error); return;
  }
  auto *d = m_document.get();
  m_pendingCommentText = text;
  m_pendingCommentAuthor = author;
  m_commentContextGeneration = contextGeneration;
  m_commentIntent = intent;
  m_commentUndoBefore = historyCount(false);
  m_commentParagraphBefore = paragraphSnapshot();
  m_commentCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_commentSelectionBefore = d->pClass->getSelectionType(d);
  invalidateTableTextContext();
  m_commentDeadline->start(10000);
  const auto arguments = commentArguments(text, author);
  // Core 25.8.3.2 reports success=false for this command even when it inserts
  // the comment. LOK_CALLBACK_COMMENT Add is the authoritative completion.
  d->pClass->postUnoCommand(d, ".uno:InsertAnnotation",
                            arguments.constData(), true);
}
void LibreOfficeWorker::finishCommentInsertion(bool inserted,
                                                const QString &failure) {
  if (!m_commentIntent || !m_document) return;
  m_commentDeadline->stop();
  const auto epoch = m_epoch;
  const auto intent = m_commentIntent;
  const auto generation = m_commentContextGeneration;
  const auto text = m_pendingCommentText;
  const auto author = m_pendingCommentAuthor;
  QString error = failure;
  if (!inserted) {
    const int undoAfter = historyCount(false);
    const bool unchanged = m_commentUndoBefore >= 0 &&
        undoAfter == m_commentUndoBefore &&
        paragraphSnapshot() == m_commentParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_commentCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_commentSelectionBefore;
    if (unchanged) {
      if (error.isEmpty())
        error = "LibreOffice rejected comment insertion without changing the document";
      emit editUnchanged(epoch, intent, error);
    } else if (error.isEmpty() || error.contains("timed out")) {
      error = "LibreOffice did not confirm comment insertion; unsaved state remains protected";
    }
  }
  m_pendingCommentText.clear(); m_pendingCommentAuthor.clear();
  m_commentIntent = m_commentContextGeneration = 0;
  m_commentUndoBefore = m_commentCursorBefore =
      m_commentSelectionBefore = -1;
  m_commentParagraphBefore.clear();
  emit commentInsertionResult(epoch, intent, generation, text, author,
                              inserted, error);
}
void LibreOfficeWorker::refreshCommentCatalogue() {
  if (!m_document) return;
  const auto raw = commentCatalogueJson(m_document.get());
  const auto parsed =
      parseCommentCatalogue(raw, reportedDocumentSize(m_document.get()));
  const auto comments = parsed.error.isEmpty() ? parsed.comments : QVariantList();
  if (m_commentCatalogueGeneration > 0 &&
      parsed.error == m_commentCatalogueError &&
      (parsed.error.isEmpty()
           ? sameCommentCatalogueContent(comments, m_commentCatalogue)
           : comments == m_commentCatalogue)) {
    // Geometry and layout status are view-local. Refresh the worker's
    // navigation target without invalidating a UI selection of the same
    // ordered comment identities and content.
    m_commentCatalogue = comments;
    return;
  }
  m_commentCatalogue = comments;
  m_commentCatalogueError = parsed.error;
  ++m_commentCatalogueGeneration;
  emit commentCatalogue(m_epoch, m_commentCatalogueGeneration,
                        m_commentCatalogue, m_commentCatalogueError);
}
void LibreOfficeWorker::scheduleCommentCatalogueRefresh() {
  if (m_commentCatalogueRefreshPending) {
    m_commentCatalogueRefreshAgain = true;
    return;
  }
  const auto epoch = m_epoch;
  m_commentCatalogueRefreshPending = true;
  QMetaObject::invokeMethod(this, [this, epoch] {
    enqueue([this, epoch] {
      m_commentCatalogueRefreshPending = false;
      if (m_epoch == epoch) refreshCommentCatalogue();
      if (!m_commentCatalogueRefreshAgain) return;
      m_commentCatalogueRefreshAgain = false;
      if (m_epoch == epoch) scheduleCommentCatalogueRefresh();
    });
  });
}
void LibreOfficeWorker::goToComment(const QString &id,
                                    quint64 catalogueGeneration,
                                    quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit commentNavigationResult(epoch, ticket, id, catalogueGeneration, {},
                                 error);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !ticket ||
      !commentIdentityError(id).isEmpty() || !catalogueGeneration ||
      catalogueGeneration != m_commentCatalogueGeneration ||
      m_commentNavigationTicket || m_commentDeletionIntent ||
      m_commentIntent || m_redlineNavigationTicket ||
      m_bookmarkState->navigationTicket || m_literalReplaceIntent ||
      m_pageTicket || m_searchTicket || m_tableSelectionTicket) {
    reject("Comment navigation requires the current comment list");
    return;
  }
  const auto current = parseCommentCatalogue(
      commentCatalogueJson(document), reportedDocumentSize(document));
  if (!current.error.isEmpty() ||
      !sameCommentCatalogueContent(current.comments, m_commentCatalogue)) {
    refreshCommentCatalogue();
    reject("The comment list changed; choose the comment again");
    return;
  }
  // Writer may reflow an unchanged annotation between catalogue publication
  // and activation (for example after changing page layout). Keep the stable
  // content generation while navigating with the latest native geometry.
  m_commentCatalogue = current.comments;
  const auto found = std::find_if(
      current.comments.cbegin(), current.comments.cend(),
      [&](const QVariant &value) {
        return value.toMap().value("id").toString() == id;
      });
  if (found == current.comments.cend()) {
    reject("The selected comment is no longer available");
    return;
  }
  const auto target = commentNavigationTarget(found->toMap());
  if (target.height() <= 0 || target.x() < 0 || target.y() < 0) {
    reject("The selected comment has no usable Writer position");
    return;
  }
  m_commentNavigationTicket = ticket;
  m_commentNavigationId = id;
  m_commentNavigationGeneration = catalogueGeneration;
  m_commentNavigationTarget = target;
  m_commentNavigationUndoBefore = historyCount(false);
  m_commentNavigationRedoBefore = historyCount(true);
  m_commentNavigationDeadline->start(10000);
  const auto point = target.center();
  const bool alreadyAtTarget =
      m_nativeCaret.height() > 0 &&
      target.adjusted(-120, -120, 120, 120).contains(m_nativeCaret.center());
  document->pClass->postMouseEvent(document, LOK_MOUSEEVENT_MOUSEBUTTONDOWN,
                                  qRound(point.x()), qRound(point.y()), 1, 1, 0);
  document->pClass->postMouseEvent(document, LOK_MOUSEEVENT_MOUSEBUTTONUP,
                                  qRound(point.x()), qRound(point.y()), 1, 1, 0);
  // Clicking the location that already owns the caret emits no visible-cursor
  // callback. Finish after returning through the worker queue in that case;
  // an actual move still completes from the authoritative LOK callback.
  if (alreadyAtTarget)
    QMetaObject::invokeMethod(this, [this, epoch, ticket] {
      enqueue([this, epoch, ticket] {
        if (m_epoch == epoch && m_commentNavigationTicket == ticket)
          finishCommentNavigation();
      });
    });
}
void LibreOfficeWorker::finishCommentNavigation(const QString &failure) {
  if (!m_commentNavigationTicket) return;
  m_commentNavigationDeadline->stop();
  const auto epoch = m_epoch;
  const auto ticket = m_commentNavigationTicket;
  const auto id = m_commentNavigationId;
  const auto generation = m_commentNavigationGeneration;
  const auto target = m_commentNavigationTarget;
  QString error = failure;
  if (error.isEmpty()) {
    const auto nearTarget = target.adjusted(-120, -120, 120, 120);
    const auto caretPoint = m_nativeCaret.center();
    if (!m_document || generation != m_commentCatalogueGeneration ||
        m_commentNavigationUndoBefore < 0 ||
        m_commentNavigationRedoBefore < 0 ||
        historyCount(false) != m_commentNavigationUndoBefore ||
        historyCount(true) != m_commentNavigationRedoBefore)
      error = "Comment navigation changed document history unexpectedly";
    else if (m_nativeCaret.height() <= 0 || !nearTarget.contains(caretPoint))
      error = "LibreOffice did not move to the selected comment";
  }
  m_commentNavigationTicket = m_commentNavigationGeneration = 0;
  m_commentNavigationId.clear();
  m_commentNavigationTarget = {};
  m_commentNavigationUndoBefore = m_commentNavigationRedoBefore = -1;
  emit commentNavigationResult(epoch, ticket, id, generation,
                               error.isEmpty() ? target : QRectF(), error);
}
void LibreOfficeWorker::deleteComment(const QString &id,
                                      quint64 catalogueGeneration,
                                      quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent,
                       "Comment deletion rejected before mutation");
    emit commentDeletionResult(epoch, intent, id, catalogueGeneration, false,
                               error);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !intent)
    return reject("Comment deletion requires the current document epoch and intent");
  if (!m_imageViewWritable)
    return reject("Comment deletion requires a writable native document");
  if (m_commentIntent || m_commentNavigationTicket ||
      m_commentDeletionIntent || m_pageTicket || m_searchTicket ||
      m_tableSelectionTicket)
    return reject("Comment deletion conflicts with another native operation");
  if (!catalogueGeneration ||
      catalogueGeneration != m_commentCatalogueGeneration)
    return reject(QString("Comment deletion requires the current comment list (%1 != %2)")
                      .arg(catalogueGeneration)
                      .arg(m_commentCatalogueGeneration));
  if (!commentIdentityError(id).isEmpty())
    return reject("Comment identity is unavailable or malformed");
  const auto current = parseCommentCatalogue(
      commentCatalogueJson(document), reportedDocumentSize(document));
  if (!current.error.isEmpty() ||
      !sameCommentCatalogueContent(current.comments, m_commentCatalogue)) {
    refreshCommentCatalogue();
    reject("The comment list changed; choose the comment again");
    return;
  }
  m_commentCatalogue = current.comments;
  const auto found = std::find_if(
      current.comments.cbegin(), current.comments.cend(),
      [&](const QVariant &value) {
        return value.toMap().value("id").toString() == id;
      });
  if (found == current.comments.cend()) {
    reject("The selected comment is no longer available");
    return;
  }
  const auto arguments = commentDeletionArguments(id);
  if (arguments.isEmpty()) {
    reject("Comment identity is unavailable or malformed");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Comment deletion requires observable native edit history");
    return;
  }
  m_commentDeletionIntent = intent;
  m_commentDeletionId = id;
  m_commentDeletionGeneration = catalogueGeneration;
  m_commentDeletionCallbackAction.clear();
  m_commentDeletionCallbackId.clear();
  m_commentDeletionReceiptObserved = false;
  m_commentDeletionUndoBefore = undoBefore;
  m_commentDeletionRedoBefore = redoBefore;
  m_commentDeletionCatalogueBefore = current.comments;
  invalidateTableTextContext();
  m_commentDeletionDeadline->start(10000);
  document->pClass->postUnoCommand(document, ".uno:DeleteComment",
                                   arguments.constData(), true);
}
void LibreOfficeWorker::finishCommentDeletion(const QString &failure) {
  if (!m_commentDeletionIntent) return;
  m_commentDeletionDeadline->stop();
  const auto epoch = m_epoch;
  const auto intent = m_commentDeletionIntent;
  const auto id = m_commentDeletionId;
  const auto generation = m_commentDeletionGeneration;
  QString error = failure;
  bool deleted = false;
  int undoAfter = -1, redoAfter = -1;
  CommentCatalogue current;
  bool targetGone = false;
  const bool callbackObserved =
      m_commentDeletionCallbackAction == "Remove" &&
      m_commentDeletionCallbackId == id;
  if (m_document) {
    current = parseCommentCatalogue(
        commentCatalogueJson(m_document.get()),
        reportedDocumentSize(m_document.get()));
    undoAfter = historyCount(false);
    redoAfter = historyCount(true);
    targetGone = current.error.isEmpty() &&
        std::none_of(current.comments.cbegin(), current.comments.cend(),
                     [&](const QVariant &value) {
                       return value.toMap().value("id").toString() == id;
                     });
    // The pinned runtime reports success=false even after deleting. Treat the
    // exact receipt only as a trailing command boundary; authoritative target
    // disappearance and the expected history transition remain mandatory.
    deleted = (callbackObserved || m_commentDeletionReceiptObserved) &&
        targetGone &&
        m_commentDeletionUndoBefore >= 0 &&
        undoAfter == m_commentDeletionUndoBefore + 1 &&
        redoAfter == 0;
  }
  if (!deleted) {
    const bool unchanged = m_document &&
        current.error.isEmpty() &&
        sameCommentCatalogueContent(current.comments,
                                    m_commentDeletionCatalogueBefore) &&
        undoAfter == m_commentDeletionUndoBefore &&
        redoAfter == m_commentDeletionRedoBefore;
    if (unchanged) {
      if (error.isEmpty() || error.contains("timed out"))
        error = "LibreOffice rejected comment deletion without changing the document";
      emit editUnchanged(epoch, intent, error);
    } else if (error.isEmpty() || error.contains("timed out")) {
      error = QString(
          "LibreOffice did not confirm comment deletion; unsaved state remains protected "
          "(callback=%1 receipt=%2 action=%3 callbackId=%4 expectedId=%5 "
          "targetGone=%6 undo=%7->%8 redo=%9->%10 catalogue=%11)")
          .arg(callbackObserved)
          .arg(m_commentDeletionReceiptObserved)
          .arg(m_commentDeletionCallbackAction)
          .arg(m_commentDeletionCallbackId)
          .arg(id).arg(targetGone)
          .arg(m_commentDeletionUndoBefore).arg(undoAfter)
          .arg(m_commentDeletionRedoBefore).arg(redoAfter)
          .arg(current.error.isEmpty() ? QStringLiteral("valid")
                                       : current.error);
    }
  }
  if (deleted)
    refreshCommentCatalogue();
  m_commentDeletionIntent = m_commentDeletionGeneration = 0;
  m_commentDeletionId.clear();
  m_commentDeletionCallbackAction.clear();
  m_commentDeletionCallbackId.clear();
  m_commentDeletionReceiptObserved = false;
  m_commentDeletionUndoBefore = m_commentDeletionRedoBefore = -1;
  m_commentDeletionCatalogueBefore.clear();
  emit commentDeletionResult(epoch, intent, id, generation, deleted, error);
}
void LibreOfficeWorker::refreshRedlineCatalogue() {
  if (!m_document) return;
  long width = 0, height = 0;
  m_document->pClass->getDocumentSize(m_document.get(), &width, &height);
  const auto parsed = parseRedlineCatalogue(
      redlineCatalogueJson(m_document.get()), QSize(int(width), int(height)));
  m_redlineCatalogue = parsed.error.isEmpty() ? parsed.redlines : QVariantList();
  ++m_redlineCatalogueGeneration;
  emit redlineCatalogue(m_epoch, m_redlineCatalogueGeneration,
                        m_redlineCatalogue, parsed.error);
}
void LibreOfficeWorker::scheduleRedlineCatalogueRefresh() {
  if (m_redlineCatalogueRefreshPending) {
    m_redlineCatalogueRefreshAgain = true;
    return;
  }
  const auto epoch = m_epoch;
  m_redlineCatalogueRefreshPending = true;
  QMetaObject::invokeMethod(this, [this, epoch] {
    enqueue([this, epoch] {
      m_redlineCatalogueRefreshPending = false;
      if (m_epoch == epoch) refreshRedlineCatalogue();
      if (!m_redlineCatalogueRefreshAgain) return;
      m_redlineCatalogueRefreshAgain = false;
      if (m_epoch == epoch) scheduleRedlineCatalogueRefresh();
    });
  });
}
void LibreOfficeWorker::goToRedline(const QString &id,
                                    quint64 catalogueGeneration,
                                    quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit redlineNavigationResult(epoch, ticket, id, catalogueGeneration, {},
                                 error);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !ticket ||
      !redlineIdentityError(id).isEmpty() || !catalogueGeneration ||
      catalogueGeneration != m_redlineCatalogueGeneration ||
      m_redlineNavigationTicket || m_redlineDecisionState->pending() ||
      m_commentIntent || m_commentNavigationTicket || m_commentDeletionIntent ||
      m_pageTicket || m_searchTicket || m_tableSelectionTicket) {
    reject("Tracked-change navigation requires the current revision list");
    return;
  }
  long width = 0, height = 0;
  document->pClass->getDocumentSize(document, &width, &height);
  const auto current = parseRedlineCatalogue(
      redlineCatalogueJson(document), QSize(int(width), int(height)));
  if (!current.error.isEmpty() || current.redlines != m_redlineCatalogue) {
    refreshRedlineCatalogue();
    reject("The revision list changed; choose the change again");
    return;
  }
  const auto found = std::find_if(
      current.redlines.cbegin(), current.redlines.cend(),
      [&](const QVariant &value) {
        return value.toMap().value("id").toString() == id;
      });
  if (found == current.redlines.cend()) {
    reject("The selected tracked change is no longer available");
    return;
  }
  const auto target = redlineNavigationTarget(found->toMap());
  if (target.height() <= 0 || target.x() < 0 || target.y() < 0) {
    reject("The selected tracked change has no usable Writer position");
    return;
  }
  const auto arguments = redlineArguments("NextTrackedChange", id);
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (arguments.isEmpty() || undoBefore < 0 || redoBefore < 0) {
    reject("Tracked-change navigation requires observable native identity and history");
    return;
  }
  m_redlineNavigationTicket = ticket;
  m_redlineNavigationId = id;
  m_redlineNavigationGeneration = catalogueGeneration;
  m_redlineNavigationTarget = target;
  m_redlineNavigationUndoBefore = undoBefore;
  m_redlineNavigationRedoBefore = redoBefore;
  m_redlineNavigationDeadline->start(10000);
  document->pClass->postUnoCommand(document, ".uno:NextTrackedChange",
                                   arguments.constData(), true);
  const auto selectionBounds = target.adjusted(-1, -1, 1, 1);
  if (m_currentRedlineId == id && m_nativeTextSelection.height() > 0 &&
      selectionBounds.contains(m_nativeTextSelection.topLeft()) &&
      selectionBounds.contains(m_nativeTextSelection.bottomRight()))
    QMetaObject::invokeMethod(this, [this, epoch, ticket] {
      enqueue([this, epoch, ticket] {
        if (m_epoch == epoch && m_redlineNavigationTicket == ticket)
          finishRedlineNavigation();
      });
    });
}
void LibreOfficeWorker::finishRedlineNavigation(const QString &failure) {
  if (!m_redlineNavigationTicket) return;
  m_redlineNavigationDeadline->stop();
  const auto epoch = m_epoch;
  const auto ticket = m_redlineNavigationTicket;
  const auto id = m_redlineNavigationId;
  const auto generation = m_redlineNavigationGeneration;
  const auto target = m_redlineNavigationTarget;
  QString error = failure;
  if (error.isEmpty()) {
    const auto selectionBounds = target.adjusted(-1, -1, 1, 1);
    if (!m_document || generation != m_redlineCatalogueGeneration ||
        m_redlineNavigationUndoBefore < 0 ||
        m_redlineNavigationRedoBefore < 0 ||
        historyCount(false) != m_redlineNavigationUndoBefore ||
        historyCount(true) != m_redlineNavigationRedoBefore)
      error = "Tracked-change navigation changed document history unexpectedly";
    else if (m_currentRedlineId != id || m_nativeTextSelection.height() <= 0 ||
             !selectionBounds.contains(m_nativeTextSelection.topLeft()) ||
             !selectionBounds.contains(m_nativeTextSelection.bottomRight()))
      error = "LibreOffice did not select the requested tracked change";
  }
  m_redlineNavigationTicket = m_redlineNavigationGeneration = 0;
  m_redlineNavigationId.clear();
  m_redlineNavigationTarget = {};
  m_redlineNavigationUndoBefore = m_redlineNavigationRedoBefore = -1;
  emit redlineNavigationResult(epoch, ticket, id, generation,
                               error.isEmpty() ? target : QRectF(), error);
}
void LibreOfficeWorker::decideRedline(const QString &id,
                                      quint64 catalogueGeneration,
                                      RedlineDecisionAction action, bool bulk,
                                      bool moveToNext, quint64 epoch,
                                      quint64 intent) {
  const auto rejectAction = isValidRedlineDecisionAction(int(action))
      ? action
      : RedlineDecisionAction::Reject;
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent,
                       "Tracked-change decision rejected before mutation");
    emit redlineDecisionResult(epoch, intent, id, catalogueGeneration,
                               rejectAction, false, error, {}, {});
  };
  auto *document = m_document.get();
  if (!isValidRedlineDecisionAction(int(action)))
    return reject("Tracked-change decision action is unsupported");
  if (!document || epoch != m_epoch || !intent)
    return reject("Tracked-change decision requires the current document epoch and intent");
  if (!m_imageViewWritable)
    return reject("Tracked-change decision requires a writable native document");
  if (action == RedlineDecisionAction::Reinstate && (bulk || moveToNext))
    return reject("Reject but Track operates on one selected tracked change");
  if (bulk && moveToNext)
    return reject("Bulk tracked-change decisions cannot move to one next revision");
  if (m_redlineNavigationTicket || m_redlineDecisionState->pending() ||
      m_commentIntent || m_commentNavigationTicket || m_commentDeletionIntent ||
      m_pageTicket || m_searchTicket || m_tableSelectionTicket ||
      m_trackedChangesVisibilityTicket)
    return reject("Tracked-change decision conflicts with another native operation");
  if (!catalogueGeneration ||
      catalogueGeneration != m_redlineCatalogueGeneration)
    return reject(QString("Tracked-change decision requires the current revision list (%1 != %2)")
                      .arg(catalogueGeneration)
                      .arg(m_redlineCatalogueGeneration));
  if (!bulk && !redlineIdentityError(id).isEmpty())
    return reject("Tracked-change identity is unavailable or malformed");
  long width = 0, height = 0;
  document->pClass->getDocumentSize(document, &width, &height);
  const auto current = parseRedlineCatalogue(
      redlineCatalogueJson(document), QSize(int(width), int(height)));
  if (!current.error.isEmpty() || current.redlines != m_redlineCatalogue) {
    refreshRedlineCatalogue();
    reject("The revision list changed; choose the change again");
    return;
  }
  if (current.redlines.isEmpty())
    return reject("No tracked changes are available for this decision");
  auto found = current.redlines.cend();
  QString targetTypeBefore;
  if (!bulk) {
    found = std::find_if(
        current.redlines.cbegin(), current.redlines.cend(),
        [&](const QVariant &value) {
          return value.toMap().value("id").toString() == id;
        });
    if (found == current.redlines.cend())
      return reject("The selected tracked change is no longer available");
    targetTypeBefore = found->toMap().value("type").toString();
    if (action == RedlineDecisionAction::Reinstate &&
        !RedlineDecisionWorkerState::isReinstateSupportedType(targetTypeBefore))
      return reject("Reject but Track supports only tracked insertions and deletions");
    if (moveToNext) {
      const auto target = redlineNavigationTarget(found->toMap());
      const auto selectionBounds = target.adjusted(-1, -1, 1, 1);
      if (target.height() <= 0 || m_currentRedlineId != id ||
          m_nativeTextSelection.height() <= 0 ||
          !selectionBounds.contains(m_nativeTextSelection.topLeft()) ||
          !selectionBounds.contains(m_nativeTextSelection.bottomRight()))
        return reject("Accept or reject and move requires the current native revision selection");
    }
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0)
    return reject("Tracked-change decision requires observable native identity and history");
  m_redlineDecisionState->reset();
  m_redlineDecisionState->intent = intent;
  m_redlineDecisionState->id = id;
  m_redlineDecisionState->generation = catalogueGeneration;
  m_redlineDecisionState->action = action;
  m_redlineDecisionState->bulk = bulk;
  m_redlineDecisionState->moveToNext = moveToNext;
  m_redlineDecisionState->targetTypeBefore = targetTypeBefore;
  if (moveToNext && current.redlines.size() > 1) {
    const auto index = std::distance(current.redlines.cbegin(), found);
    const auto next = (index + 1) % current.redlines.size();
    m_redlineDecisionState->nextId =
        current.redlines.at(next).toMap().value("id").toString();
  }
  m_redlineDecisionState->undoBefore = undoBefore;
  m_redlineDecisionState->redoBefore = redoBefore;
  m_redlineDecisionState->catalogueBefore = current.redlines;
  const auto command = m_redlineDecisionState->unoCommand();
  const auto argumentName = m_redlineDecisionState->unoArgumentName();
  const auto arguments = bulk ? QByteArray() : redlineArguments(argumentName, id);
  if (command.isEmpty() || (!bulk && arguments.isEmpty())) {
    m_redlineDecisionState->reset();
    return reject("Tracked-change decision requires observable native identity and history");
  }
  invalidateTableTextContext();
  m_redlineDecisionState->deadline->start(10000);
  document->pClass->postUnoCommand(
      document, command.toUtf8().constData(),
      arguments.isEmpty() ? nullptr : arguments.constData(), true);
}
void LibreOfficeWorker::finishRedlineDecision(const QString &failure) {
  if (!m_redlineDecisionState->pending())
    return;
  const auto epoch = m_epoch;
  const auto intent = m_redlineDecisionState->intent;
  const auto id = m_redlineDecisionState->id;
  const auto generation = m_redlineDecisionState->generation;
  const auto action = m_redlineDecisionState->action;
  const bool moveToNext = m_redlineDecisionState->moveToNext;
  int undoAfter = -1, redoAfter = -1;
  RedlineCatalogue current;
  if (m_document) {
    long width = 0, height = 0;
    m_document->pClass->getDocumentSize(m_document.get(), &width, &height);
    current = parseRedlineCatalogue(
        redlineCatalogueJson(m_document.get()), QSize(int(width), int(height)));
    undoAfter = historyCount(false);
    redoAfter = historyCount(true);
  }
  const auto outcome = m_redlineDecisionState->evaluateOutcome(
      bool(m_document), current, m_currentRedlineId, m_nativeTextSelection,
      undoAfter, redoAfter, failure);
  // The ToNext command posts its navigation asynchronously after the edit
  // receipt. Keep the bounded intent alive until both the changed catalogue
  // and the real next selection geometry have arrived.
  if (moveToNext && failure.isEmpty() &&
      (!m_redlineDecisionState->receiptObserved ||
       (m_redlineDecisionState->receiptSucceeded && !outcome.decided)))
    return;
  if (!outcome.decided && outcome.unchanged)
    emit editUnchanged(epoch, intent, outcome.error);
  m_redlineDecisionState->reset();
  if (outcome.decided)
    refreshRedlineCatalogue();
  emit redlineDecisionResult(epoch, intent, id, generation, action,
                             outcome.decided, outcome.error,
                             outcome.decided ? outcome.nextId : QString(),
                             outcome.decided ? outcome.nextTarget : QRectF());
}
void LibreOfficeWorker::setTrackedChangesVisible(bool visible, quint64 epoch,
                                                 quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit trackedChangesVisibilityResult(epoch, ticket, visible, error);
  };
  if (!m_document || epoch != m_epoch || !ticket ||
      !m_trackedChangesVisibilityKnown ||
      m_trackedChangesVisibilityTicket || m_redlineNavigationTicket ||
      m_redlineDecisionState->pending()) {
    reject("Tracked-change visibility requires a current native view state");
    return;
  }
  if (visible == m_trackedChangesVisible) {
    emit trackedChangesVisibilityResult(epoch, ticket, visible, {});
    return;
  }
  long width = 0, height = 0;
  m_document->pClass->getDocumentSize(m_document.get(), &width, &height);
  const auto catalogue = parseRedlineCatalogue(
      redlineCatalogueJson(m_document.get()), QSize(int(width), int(height)));
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (!catalogue.error.isEmpty() || undoBefore < 0 || redoBefore < 0) {
    reject("Tracked-change visibility requires observable catalogue and history state");
    return;
  }
  m_trackedChangesVisibilityTicket = ticket;
  m_trackedChangesVisibilityTarget = visible;
  m_trackedChangesVisibilityUndoBefore = undoBefore;
  m_trackedChangesVisibilityRedoBefore = redoBefore;
  m_trackedChangesVisibilityCatalogueBefore = catalogue.redlines;
  const auto arguments = QJsonDocument(QJsonObject{
      {"ShowTrackedChanges",
       QJsonObject{{"type", "boolean"}, {"value", visible}}}})
                             .toJson(QJsonDocument::Compact);
  m_trackedChangesVisibilityDeadline->start(10000);
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:ShowTrackedChanges", arguments.constData(),
      true);
}
void LibreOfficeWorker::finishTrackedChangesVisibility(
    const QString &failure) {
  if (!m_trackedChangesVisibilityTicket)
    return;
  const auto epoch = m_epoch;
  const auto ticket = m_trackedChangesVisibilityTicket;
  const bool target = m_trackedChangesVisibilityTarget;
  QString error = failure;
  if (error.isEmpty()) {
    long width = 0, height = 0;
    m_document->pClass->getDocumentSize(m_document.get(), &width, &height);
    const auto catalogue = parseRedlineCatalogue(
        redlineCatalogueJson(m_document.get()), QSize(int(width), int(height)));
    if (!m_trackedChangesVisibilityKnown ||
        m_trackedChangesVisible != target)
      error = "LibreOffice did not confirm tracked-change visibility state";
    else if (!catalogue.error.isEmpty() ||
             catalogue.redlines !=
                 m_trackedChangesVisibilityCatalogueBefore)
      error = "Tracked-change visibility unexpectedly changed the revision catalogue";
    else if (historyCount(false) !=
                 m_trackedChangesVisibilityUndoBefore ||
             historyCount(true) !=
                 m_trackedChangesVisibilityRedoBefore)
      error = "Tracked-change visibility unexpectedly changed document history";
  }
  m_trackedChangesVisibilityDeadline->stop();
  m_trackedChangesVisibilityTicket = 0;
  m_trackedChangesVisibilityTarget = false;
  m_trackedChangesVisibilityUndoBefore =
      m_trackedChangesVisibilityRedoBefore = -1;
  m_trackedChangesVisibilityCatalogueBefore.clear();
  emit trackedChangesVisibilityResult(epoch, ticket, target, error);
}
void LibreOfficeWorker::setFormattingMarks(bool visible, quint64 epoch,
                                           quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit formattingMarksResult(epoch, ticket, visible, error);
  };
  if (!m_document || epoch != m_epoch || !ticket || !m_formattingMarksKnown ||
      m_formattingMarksTicket) {
    reject("Formatting marks require a current native view state");
    return;
  }
  if (visible == m_formattingMarksVisible) {
    emit formattingMarksResult(epoch, ticket, visible, {});
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Formatting marks require observable document history");
    return;
  }
  m_formattingMarksTicket = ticket;
  m_formattingMarksTarget = visible;
  m_formattingMarksUndoBefore = undoBefore;
  m_formattingMarksRedoBefore = redoBefore;
  const auto arguments = QJsonDocument(QJsonObject{
      {"ControlCodes",
       QJsonObject{{"type", "boolean"}, {"value", visible}}}})
                             .toJson(QJsonDocument::Compact);
  m_formattingMarksDeadline->start(10000);
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:ControlCodes", arguments.constData(), true);
}
void LibreOfficeWorker::finishFormattingMarks(const QString &failure) {
  if (!m_formattingMarksTicket)
    return;
  const auto epoch = m_epoch;
  const auto ticket = m_formattingMarksTicket;
  const bool target = m_formattingMarksTarget;
  QString error = failure;
  if (error.isEmpty()) {
    if (!m_formattingMarksKnown || m_formattingMarksVisible != target)
      error = "LibreOffice did not confirm formatting-marks state";
    else if (historyCount(false) != m_formattingMarksUndoBefore ||
             historyCount(true) != m_formattingMarksRedoBefore)
      error = "Formatting marks unexpectedly changed document history";
  }
  m_formattingMarksDeadline->stop();
  m_formattingMarksTicket = 0;
  m_formattingMarksTarget = false;
  m_formattingMarksUndoBefore = m_formattingMarksRedoBefore = -1;
  emit formattingMarksResult(epoch, ticket, target, error);
}
void LibreOfficeWorker::setViewLayout(const QString &mode, quint64 epoch,
                                      quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit viewLayoutResult(epoch, ticket, mode, {}, error);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !ticket ||
      !validViewLayoutMode(mode) || m_viewLayoutState->ticket ||
      bookmarkNavigationConflictPending() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getPartPageRectangles)) {
    reject("Page view layout requires the current Writer view");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Page view layout requires observable document history");
    return;
  }
  const auto arguments = viewLayoutArguments(mode);
  if (arguments.isEmpty()) {
    reject("Page view layout mode is unavailable");
    return;
  }
  m_viewLayoutState->begin(ticket, mode, undoBefore, redoBefore);
  m_viewLayoutState->deadline->start(10000);
  document->pClass->postUnoCommand(document, ".uno:ViewLayout",
                                   arguments.constData(), true);
}
void LibreOfficeWorker::finishViewLayout(const QString &failure) {
  if (!m_viewLayoutState->ticket)
    return;
  auto *document = m_document.get();
  const auto epoch = m_epoch;
  const auto ticket = m_viewLayoutState->ticket;
  const auto mode = m_viewLayoutState->target;
  QSize documentSize;
  QString error = failure;
  if (error.isEmpty()) {
    if (!document || !m_viewLayoutState->receiptObserved ||
        m_viewLayoutState->receiptModified ||
        historyCount(false) != m_viewLayoutState->undoBefore ||
        historyCount(true) != m_viewLayoutState->redoBefore) {
      error =
          "Page view layout changed history or lost its native confirmation";
    } else {
      const int count = document->pClass->getParts(document);
      char *raw = document->pClass->getPartPageRectangles(document);
      const auto pages = viewLayoutPageRectangles(
          QByteArray(raw ? raw : ""), count);
      free(raw);
      long width = 0, height = 0;
      document->pClass->getDocumentSize(document, &width, &height);
      if (width <= 0 || height <= 0 || width > 1000000000L ||
          height > 1000000000L ||
          !viewLayoutGeometryMatches(mode, pages)) {
        error = "LibreOffice did not expose the requested page view geometry";
      } else {
        documentSize = QSize(int(width), int(height));
      }
    }
  }
  m_viewLayoutState->reset();
  emit viewLayoutResult(epoch, ticket, mode, documentSize, error);
}
void LibreOfficeWorker::setSelectionMode(int mode, quint64 epoch,
                                         quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit selectionModeResult(epoch, ticket, mode, error);
  };
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !ticket ||
      !validSelectionMode(mode) || !m_selectionModeState->known ||
      m_selectionModeState->ticket || bookmarkNavigationConflictPending()) {
    reject("Selection mode requires the current Writer view state");
    return;
  }
  if (mode == m_selectionModeState->mode) {
    emit selectionModeResult(epoch, ticket, mode, {});
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  const auto arguments = selectionModeArguments(mode);
  if (undoBefore < 0 || redoBefore < 0 || arguments.isEmpty()) {
    reject("Selection mode requires observable document history");
    return;
  }
  m_selectionModeState->begin(ticket, mode, undoBefore, redoBefore);
  m_selectionModeState->deadline->start(10000);
  document->pClass->postUnoCommand(document, ".uno:SelectionMode",
                                   arguments.constData(), true);
}
void LibreOfficeWorker::finishSelectionMode(const QString &failure) {
  if (!m_selectionModeState->ticket)
    return;
  const auto epoch = m_epoch;
  const auto ticket = m_selectionModeState->ticket;
  const int mode = m_selectionModeState->target;
  QString error = failure;
  if (error.isEmpty() &&
      (!m_document || !m_selectionModeState->known ||
       m_selectionModeState->mode != mode ||
       !m_selectionModeState->targetObserved ||
       !m_selectionModeState->receiptObserved ||
       m_selectionModeState->receiptModified ||
       historyCount(false) != m_selectionModeState->undoBefore ||
       historyCount(true) != m_selectionModeState->redoBefore)) {
    error =
        "Selection mode changed history or lost its native confirmation";
  }
  m_selectionModeState->clearTransaction();
  emit selectionModeResult(epoch, ticket, mode, error);
}
void LibreOfficeWorker::setSpellOnline(bool enabled, quint64 epoch,
                                       quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit spellOnlineResult(epoch, ticket, enabled, error);
  };
  if (!m_document || epoch != m_epoch || !ticket || !m_dictionaryAvailable ||
      !m_spellOnlineKnown || m_spellOnlineTicket) {
    reject("Automatic spellcheck requires a current native state and an isolated dictionary");
    return;
  }
  if (enabled == m_spellOnlineEnabled) {
    emit spellOnlineResult(epoch, ticket, enabled, {});
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Automatic spellcheck requires observable document history");
    return;
  }
  m_spellOnlineTicket = ticket;
  m_spellOnlineTarget = enabled;
  m_spellOnlineUndoBefore = undoBefore;
  m_spellOnlineRedoBefore = redoBefore;
  const auto arguments = QJsonDocument(QJsonObject{
      {"Enable", QJsonObject{{"type", "boolean"}, {"value", enabled}}}})
                             .toJson(QJsonDocument::Compact);
  m_spellOnlineDeadline->start(10000);
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:SpellOnline", arguments.constData(), true);
}
void LibreOfficeWorker::finishSpellOnline(const QString &failure) {
  if (!m_spellOnlineTicket)
    return;
  const auto epoch = m_epoch;
  const auto ticket = m_spellOnlineTicket;
  const bool target = m_spellOnlineTarget;
  QString error = failure;
  if (error.isEmpty()) {
    if (!m_spellOnlineKnown || m_spellOnlineEnabled != target)
      error = "LibreOffice did not confirm automatic spellcheck state";
    else if (historyCount(false) != m_spellOnlineUndoBefore ||
             historyCount(true) != m_spellOnlineRedoBefore)
      error = "Automatic spellcheck unexpectedly changed document history";
  }
  m_spellOnlineDeadline->stop();
  m_spellOnlineTicket = 0;
  m_spellOnlineTarget = false;
  m_spellOnlineUndoBefore = m_spellOnlineRedoBefore = -1;
  emit spellOnlineResult(epoch, ticket, target, error);
}
void LibreOfficeWorker::setOnlineAutoFormat(bool enabled, quint64 epoch,
                                            quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit onlineAutoFormatResult(epoch, ticket, enabled, error);
  };
  auto *document = m_document.get();
  const int selectionType =
      document && LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType)
          ? document->pClass->getSelectionType(document)
          : LOK_SELTYPE_COMPLEX;
  if (!document || epoch != m_epoch || !ticket ||
      m_documentReadOnly || !m_imageViewWritableKnown ||
      !m_imageViewWritable || !m_textContextKnown ||
      m_nonTextContext || m_graphicSelectionActive ||
      (selectionType != LOK_SELTYPE_NONE &&
       selectionType != LOK_SELTYPE_TEXT) ||
      !m_onlineAutoFormatState->known ||
      m_onlineAutoFormatState->ticket ||
      bookmarkNavigationConflictPending()) {
    reject("Automatic formatting while typing requires an editable Writer text view");
    return;
  }
  if (enabled == m_onlineAutoFormatState->enabled) {
    emit onlineAutoFormatResult(epoch, ticket, enabled, {});
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  const auto arguments = onlineAutoFormatArguments(enabled);
  if (undoBefore < 0 || redoBefore < 0 || arguments.isEmpty()) {
    reject("Automatic formatting while typing requires observable document history");
    return;
  }
  m_onlineAutoFormatState->begin(ticket, enabled, undoBefore, redoBefore);
  m_onlineAutoFormatState->deadline->start(10000);
  document->pClass->postUnoCommand(document, ".uno:OnlineAutoFormat",
                                   arguments.constData(), true);
}
void LibreOfficeWorker::finishOnlineAutoFormat(const QString &failure) {
  if (!m_onlineAutoFormatState->ticket)
    return;
  const auto epoch = m_epoch;
  const auto ticket = m_onlineAutoFormatState->ticket;
  const bool target = m_onlineAutoFormatState->target;
  QString error = failure;
  if (error.isEmpty() &&
      (!m_document || !m_onlineAutoFormatState->known ||
       m_onlineAutoFormatState->enabled != target ||
       !m_onlineAutoFormatState->targetObserved ||
       !m_onlineAutoFormatState->receiptObserved ||
       m_onlineAutoFormatState->receiptModified ||
       historyCount(false) != m_onlineAutoFormatState->undoBefore ||
       historyCount(true) != m_onlineAutoFormatState->redoBefore)) {
    error =
        "Automatic formatting while typing changed history or lost its native confirmation";
  }
  m_onlineAutoFormatState->clearTransaction();
  emit onlineAutoFormatResult(epoch, ticket, target, error);
}
void LibreOfficeWorker::setFormatPaintbrush(bool active, bool persistent,
                                             quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit formatPaintbrushStateResult(epoch, ticket, active, error);
  };
  if (!m_document || epoch != m_epoch || !ticket ||
      !m_formatPaintbrushKnown || m_formatPaintbrushTicket ||
      m_formatPaintbrushIntent || !m_imageViewWritable) {
    reject("Clone Formatting requires an available writable native state");
    return;
  }
  if (active == m_formatPaintbrushActive) {
    reject({});
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Clone Formatting requires observable document history");
    return;
  }
  m_formatPaintbrushTicket = ticket;
  m_formatPaintbrushTarget = active;
  m_formatPaintbrushUndoBefore = undoBefore;
  m_formatPaintbrushRedoBefore = redoBefore;
  const auto arguments = QJsonDocument(QJsonObject{
      {"PersistentCopy",
       QJsonObject{{"type", "boolean"}, {"value", active && persistent}}}})
                             .toJson(QJsonDocument::Compact);
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:FormatPaintbrush", arguments.constData(), true);
  m_formatPaintbrushStateDeadline->start(10000);
}
void LibreOfficeWorker::finishFormatPaintbrushState(const QString &failure) {
  if (!m_formatPaintbrushTicket)
    return;
  QString error = failure;
  if (error.isEmpty()) {
    if (!m_document || !m_formatPaintbrushKnown ||
        m_formatPaintbrushActive != m_formatPaintbrushTarget)
      return;
    if (historyCount(false) != m_formatPaintbrushUndoBefore ||
        historyCount(true) != m_formatPaintbrushRedoBefore)
      error = "Clone Formatting activation unexpectedly changed document history";
  }
  const auto epoch = m_epoch;
  const auto ticket = m_formatPaintbrushTicket;
  const bool target = m_formatPaintbrushTarget;
  m_formatPaintbrushStateDeadline->stop();
  m_formatPaintbrushTicket = 0;
  m_formatPaintbrushTarget = false;
  m_formatPaintbrushUndoBefore = m_formatPaintbrushRedoBefore = -1;
  emit formatPaintbrushStateResult(epoch, ticket, target, error);
}
void LibreOfficeWorker::finishFormatPaintbrushApply(const QString &failure,
                                                     bool deadline) {
  if (!m_formatPaintbrushIntent || !m_formatPaintbrushMouseReleased)
    return;
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const bool applied = m_document && m_formatPaintbrushUndoBefore >= 0 &&
      undoAfter == m_formatPaintbrushUndoBefore + 1 && redoAfter == 0;
  const bool unchanged = m_document && !applied &&
      m_formatPaintbrushUndoBefore >= 0 && m_formatPaintbrushRedoBefore >= 0 &&
      undoAfter == m_formatPaintbrushUndoBefore &&
      redoAfter == m_formatPaintbrushRedoBefore &&
      (deadline || (m_formatPaintbrushKnown && !m_formatPaintbrushActive));
  if (!applied && !unchanged && failure.isEmpty())
    return;
  QString error = failure;
  if (applied)
    error.clear();
  else if (unchanged && error.isEmpty())
    error = "Clone Formatting did not change the selected target";
  const auto epoch = m_epoch;
  const auto intent = m_formatPaintbrushIntent;
  m_formatPaintbrushApplyDeadline->stop();
  m_formatPaintbrushIntent = 0;
  m_formatPaintbrushMouseReleased = false;
  m_formatPaintbrushUndoBefore = m_formatPaintbrushRedoBefore = -1;
  emit formatPaintbrushApplyResult(epoch, intent, applied, unchanged, error);
}
void LibreOfficeWorker::goToPage(int page, const QString &text, int cursor,
                                 QRectF caret, quint64 epoch, quint64 ticket, int anchor) {
  auto *d = m_document.get();
  const auto reject = [&](const QString &error) {
    emit pageNavigationResult(epoch, ticket, page, 0, {}, {}, error);
  };
  if (!d || epoch != m_epoch || !ticket || m_pageTicket || m_pageBlocked ||
      m_searchTicket || m_literalReplaceIntent ||
      m_listStructureState->pending() ||
      m_tableDistributeRowsState->pending() ||
      m_composing || m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive || text.size() > 65536 ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getPartPageRectangles) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition)) {
    reject("Page navigation requires a current native text cursor"); return;
  }
  char *raw = d->pClass->getA11yFocusedParagraph(d);
  const auto paragraph = QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object(); free(raw);
  bool startOk = false, endOk = false;
  const int start = paragraph.value("start").toVariant().toInt(&startOk);
  const int end = paragraph.value("end").toVariant().toInt(&endOk);
  const int selectionType = LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
      ? d->pClass->getSelectionType(d) : LOK_SELTYPE_COMPLEX;
  const bool collapsed = selectionType == LOK_SELTYPE_NONE && startOk && endOk && (anchor == -1 || anchor == cursor) &&
      ((start == -1 && end == -1) || (start == cursor && end == cursor));
  const bool selection = selectionType == LOK_SELTYPE_TEXT && startOk && endOk && anchor != cursor && anchor >= 0 && anchor <= text.size() &&
      start == anchor && end == cursor;
  if (!paragraph.contains("content") || paragraph.value("content").toString() != text ||
      cursor < 0 || cursor > text.size() || d->pClass->getA11yCaretPosition(d) != cursor ||
      (!collapsed && !selection) || caret != m_nativeCaret || m_nativeCaret.height() <= 0) {
    reject("The native cursor changed before page navigation"); return;
  }
  const int count = d->pClass->getParts(d);
  raw = d->pClass->getPartPageRectangles(d);
  const auto extent = physicalPageRectangle(QByteArray(raw ? raw : ""), page, count); free(raw);
  if (extent.isEmpty()) { reject("Choose a physical page within the current document bounds"); return; }
  m_pageTicket = ticket; m_targetPage = page; m_targetExtent = extent;
  m_physicalPages = count;
  m_pageDeadline->start(10000);
  invalidateGraphicContext(); invalidateTableTextContext();
  // Pinned Writer implementation calls GotoPage(page + 1, true); no UNO dialog or guessed args.
  d->pClass->setPart(d, page - 1);
  QMetaObject::invokeMethod(this, [this, epoch, ticket] { enqueue([this, epoch, ticket] {
    if (m_epoch == epoch && m_pageTicket == ticket) finishPageNavigation();
  }); });
}
void LibreOfficeWorker::finishPageNavigation(const QString &error) {
  if (!m_pageTicket) return;
  if (error.isEmpty() && m_document) {
    // Pagination can change between dispatch and callback delivery. Verify
    // against the current native extent, rather than an obsolete cached page.
    auto *d = m_document.get();
    m_physicalPages = d->pClass->getParts(d);
    char *raw = d->pClass->getPartPageRectangles(d);
    m_targetExtent = physicalPageRectangle(QByteArray(raw ? raw : ""), m_targetPage, m_physicalPages);
    free(raw);
  }
  if (error.isEmpty() && (!m_document || !caretInsidePage(m_nativeCaret, m_targetExtent))) return;
  const auto ticket = m_pageTicket; const auto page = m_targetPage;
  const auto caret = m_nativeCaret, extent = m_targetExtent;
  m_pageDeadline->stop(); m_pageTicket = 0; m_targetPage = 0; m_targetExtent = {};
  refreshTextContext();
  emit pageNavigationResult(m_epoch, ticket, page, m_physicalPages,
                            error.isEmpty() ? caret : QRectF(), error.isEmpty() ? extent : QRectF(), error);
}
void LibreOfficeWorker::findLiteral(const QString &text, bool backward,
                                     bool matchCase, quint64 epoch,
                                     quint64 ticket, bool wholeWords,
                                     bool matchDiacritics, bool regularExpression) {
  if (!m_document || epoch != m_epoch || !ticket || !validLiteralSearch(text) ||
      (regularExpression && wholeWords) ||
      m_searchTicket || m_searchBlocked || m_literalReplaceIntent ||
      m_listStructureState->pending() ||
      m_tableDistributeRowsState->pending() ||
      m_pageTicket || m_composing || m_nonTextContext ||
      (m_contextNeedsParagraph && currentSearchCaretPosition() < 0)) {
    emit literalSearchResult(epoch, ticket, false, {}, {}, "Find is unavailable for this request or native context"); return;
  }
  m_searchTicket = ticket; m_searchText = text; m_searchSelected.clear(); m_searchPayload.clear();
  m_searchAll = false;
  m_searchReceipt = m_searchNotFound = false;
  // Bare LOK callbacks have no request id. One outstanding operation is
  // allowed; after a timeout, reopening is required before accepting another.
  m_searchDeadline->start(10000);
  invalidateGraphicContext();
  // A miss may return without any caret callback. Retain the native text
  // caret for another query while withholding paragraph-based operations.
  invalidateTableTextContext(currentSearchCaretPosition());
  const auto arguments = literalSearchArguments(text, backward, matchCase,
                                               wholeWords, matchDiacritics,
                                               regularExpression);
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:ExecuteSearch", arguments.constData(), true);
}
void LibreOfficeWorker::findAllLiteral(
    const QString &text, bool matchCase, quint64 epoch, quint64 ticket,
    bool wholeWords, std::optional<LiteralSearchRange> range, bool matchDiacritics,
    bool regularExpression) {
  if (!m_document || epoch != m_epoch || !ticket ||
      !validLiteralSearch(text) || (regularExpression && wholeWords) ||
      m_searchTicket || m_searchBlocked ||
      m_listStructureState->pending() ||
      m_tableDistributeRowsState->pending() ||
      m_literalReplaceIntent || m_pageTicket || m_composing ||
      m_nonTextContext ||
      (m_contextNeedsParagraph && !range && currentSearchCaretPosition() < 0)) {
    emit literalFindAllResult(
        epoch, ticket, 0, {},
        "Find All is unavailable for this request or native context");
    return;
  }
  if (range && !literalSearchRangeCurrent(*range, epoch)) {
    emit literalFindAllResult(epoch, ticket, 0, {},
                              QStringLiteral("Selection scope verification failed"),
                              true);
    return;
  }
  m_searchTicket = ticket;
  m_searchText = text;
  m_searchSelected.clear();
  m_searchPayload.clear();
  m_searchAll = true;
  m_searchReceipt = m_searchNotFound = false;
  // Bare LOK callbacks have no request id. One outstanding operation is
  // allowed; after a timeout, reopening is required before accepting another.
  m_searchDeadline->start(10000);
  invalidateGraphicContext();
  invalidateTableTextContext(currentSearchCaretPosition());
  const auto arguments = literalFindAllArguments(text, matchCase, wholeWords,
                                                 range.has_value(), matchDiacritics,
                                                 regularExpression);
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:ExecuteSearch", arguments.constData(), true);
}
void LibreOfficeWorker::finishLiteralSearch(const QString &error) {
  if (!m_searchTicket) return;
  const auto ticket = m_searchTicket;
  const bool findAll = m_searchAll;
  const auto findAllSelection = findAll
      ? literalFindAllSelection(m_searchPayload, m_searchText)
      : LiteralFindAllSelection{};
  const auto rectangle = findAll ? findAllSelection.bounds
                                 : literalSearchRectangle(m_searchPayload,
                                                          m_searchText);
  const bool found = !m_searchNotFound &&
      (findAll ? findAllSelection.valid : !rectangle.isEmpty());
  const auto reason = !error.isEmpty() ? error :
      (m_searchNotFound && !m_searchPayload.isEmpty()) ||
              (!findAll && found && m_searchSelected.isEmpty())
          ? QString(findAll ? "Inconsistent Find All selection evidence"
                            : "Inconsistent Find selection evidence")
          : QString();
  const auto selected = m_searchSelected;
  m_searchDeadline->stop();
  m_searchTicket = 0; m_searchText.clear(); m_searchSelected.clear(); m_searchPayload.clear();
  m_searchAll = false;
  m_searchReceipt = m_searchNotFound = false;
  if (!reason.isEmpty()) m_searchBlocked = true;
  if (reason.isEmpty() && (m_contextNeedsParagraph || (!findAll && found)))
    refreshTextContext();
  if (findAll) {
    emit literalFindAllResult(
        m_epoch, ticket,
        reason.isEmpty() && found ? findAllSelection.count : 0,
        reason.isEmpty() && found ? rectangle : QRectF(), reason);
  } else {
    emit literalSearchResult(m_epoch, ticket, reason.isEmpty() && found,
                             reason.isEmpty() && found ? selected : QString(),
                             reason.isEmpty() && found ? rectangle : QRectF(),
                             reason);
  }
}
QString LibreOfficeWorker::literalSelectionContextError(
    const QString &expected, int cursor, int anchor,
    const QString &expectedSelection, quint64 epoch) const {
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || m_composing || m_nonTextContext ||
      m_contextNeedsParagraph || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || expected.size() > 65536 ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      d->pClass->getSelectionType(d) != LOK_SELTYPE_TEXT ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition))
    return "Literal replacement requires the current native text selection";
  char *raw = d->pClass->getA11yFocusedParagraph(d);
  const auto context =
      QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  if (!context.contains("content") ||
      context.value("content").toString() != expected || !startOk || !endOk ||
      start != anchor || end != cursor || start == end || cursor < 0 ||
      anchor < 0 || cursor > expected.size() || anchor > expected.size() ||
      d->pClass->getA11yCaretPosition(d) != cursor)
    return "The matched text changed before replacement; run Find again";
  char *mime = nullptr;
  char *selected = d->pClass->getTextSelection(
      d, "text/plain;charset=utf-8", &mime);
  int length = 0;
  if (selected)
    while (length <= 8192 && selected[length]) ++length;
  const QString nativeSelection = selected && length <= 8192
      ? QString::fromUtf8(selected, length)
      : QString();
  free(selected);
  free(mime);
  if (nativeSelection.isEmpty() || nativeSelection != expectedSelection)
    return "The native selection no longer matches the completed Find result";
  return {};
}
QString LibreOfficeWorker::literalReplaceContextError(
    const QString &expected, int cursor, int anchor,
    const QString &expectedSelection, quint64 epoch) const {
  const auto error =
      literalSelectionContextError(expected, cursor, anchor, expectedSelection, epoch);
  if (!error.isEmpty()) return error;
  auto *d = m_document.get();
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object()
                            .value("success");
  free(raw);
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false")))
    return "Literal replacement requires a native document that was not loaded read-only";
  if (!m_imageViewWritable)
    return "Literal replacement requires a verified editable view";
  return {};
}
bool LibreOfficeWorker::literalSearchRangeCurrent(
    const LiteralSearchRange &range, quint64 epoch) const {
  const int start = std::min(range.cursor, range.anchor);
  const int end = std::max(range.cursor, range.anchor);
  return range.caret.height() > 0 && range.caret == m_nativeCaret &&
         start >= 0 && start != end && end <= range.paragraph.size() &&
         literalSelectionContextError(
             range.paragraph, range.cursor, range.anchor,
             range.paragraph.mid(start, end - start), epoch).isEmpty();
}
QString LibreOfficeWorker::literalReplaceAllContextError(
    const QString &expected, int cursor, int anchor, quint64 epoch) const {
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || m_composing || m_nonTextContext ||
      m_contextNeedsParagraph || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || expected.size() > 65536 || cursor < 0 ||
      anchor < 0 || cursor > expected.size() || anchor > expected.size() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition))
    return "Replace All requires the current native text context";
  const int selectionType = d->pClass->getSelectionType(d);
  if (selectionType != LOK_SELTYPE_NONE && selectionType != LOK_SELTYPE_TEXT)
    return "Replace All requires text rather than an object selection";
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object()
                            .value("success");
  free(raw);
  // The pinned Core accepts raw REPLACE_ALL even for a LoadReadonly document;
  // this native check is a required safety boundary, not redundant UI state.
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false")))
    return "Replace All requires a native document that was not loaded read-only";
  if (!m_imageViewWritable)
    return "Replace All requires a verified editable view";
  raw = d->pClass->getA11yFocusedParagraph(d);
  const auto context =
      QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const bool collapsed = selectionType == LOK_SELTYPE_NONE && startOk &&
      endOk && anchor == cursor &&
      ((start == -1 && end == -1) || (start == cursor && end == cursor));
  const bool selection = selectionType == LOK_SELTYPE_TEXT && startOk &&
      endOk && anchor != cursor && start == anchor && end == cursor;
  if (!context.contains("content") ||
      context.value("content").toString() != expected ||
      d->pClass->getA11yCaretPosition(d) != cursor ||
      (!collapsed && !selection))
    return "The native text context changed before Replace All";
  return {};
}
void LibreOfficeWorker::replaceCurrentLiteral(
    const QString &text, const QString &replacement, bool backward,
    bool matchCase, const QString &expectedText, int cursor, int anchor,
    const QString &expectedSelection, quint64 epoch, quint64 intent,
    quint64 matchTicket, bool wholeWords, bool matchDiacritics,
    bool regularExpression) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Literal replacement rejected before mutation");
    emit literalReplaceResult(epoch, intent, matchTicket, false, false, {}, {},
                              reason);
  };
  const bool selectionValid = regularExpression
      ? (!expectedSelection.isEmpty() && expectedSelection.size() <= 8192)
      : literalSelectionMatches(expectedSelection, text, matchCase, matchDiacritics);
  if (!intent || !matchTicket || !validLiteralSearch(text) ||
      !validLiteralReplacement(replacement) ||
      (regularExpression && wholeWords) || !selectionValid ||
      (!regularExpression && replacement == expectedSelection) ||
      m_literalReplaceIntent || m_literalReplaceBlocked || m_searchTicket ||
      m_pageTicket || m_listStructureState->pending() ||
      m_tableDistributeRowsState->pending()) {
    reject("Literal replacement is unavailable for this request");
    return;
  }
  if (const auto error = literalReplaceContextError(
          expectedText, cursor, anchor, expectedSelection, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  const auto arguments =
      literalReplaceArguments(text, replacement, backward, matchCase, wholeWords,
                              matchDiacritics, regularExpression);
  if (undoBefore < 0 || redoBefore < 0 || arguments.isEmpty()) {
    reject("Literal replacement could not establish native history state");
    return;
  }
  m_literalReplaceIntent = intent;
  m_literalReplaceMatchTicket = matchTicket;
  m_literalReplaceText = text;
  m_literalReplaceExpectedSelection = expectedSelection;
  m_literalReplaceSelected.clear();
  m_literalReplaceRectangle = {};
  m_literalReplaceParagraphBefore = paragraphSnapshot();
  m_literalReplaceUndoBefore = undoBefore;
  m_literalReplaceRedoBefore = redoBefore;
  m_literalReplaceReceipt = m_literalReplaceReceiptSuccess = false;
  m_literalReplaceNotFound = false;
  m_literalReplaceMatchCase = matchCase;
  m_literalReplaceMatchDiacritics = matchDiacritics;
  m_literalReplaceRegularExpression = regularExpression;
  m_literalReplaceAll = m_literalReplaceFinishQueued = false;
  m_literalReplaceDeadline->start(10000);
  invalidateGraphicContext();
  invalidateTableTextContext();
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:ExecuteSearch", arguments.constData(), true);
}
void LibreOfficeWorker::replaceAllLiteral(
    const QString &text, const QString &replacement, bool matchCase,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent, bool wholeWords,
    bool selectionOnly, QRectF scopeCaret, bool matchDiacritics,
    bool regularExpression) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Literal Replace All rejected before mutation");
    emit literalReplaceResult(epoch, intent, 0, false, false, {}, {}, reason);
  };
  if (!intent || !contextGeneration || !validLiteralSearch(text) ||
      !validLiteralReplacement(replacement) ||
      (regularExpression && wholeWords) ||
      (!regularExpression && matchCase && replacement == text) ||
      m_literalReplaceIntent || m_literalReplaceBlocked || m_searchTicket ||
      m_pageTicket || m_listStructureState->pending() ||
      m_tableDistributeRowsState->pending()) {
    reject("Replace All is unavailable for this request");
    return;
  }
  if (selectionOnly) {
    const int start = std::min(cursor, anchor), end = std::max(cursor, anchor);
    // Identical paragraphs can have matching local text and offsets. The
    // retained document-space caret must still identify the same location.
    if (scopeCaret.height() <= 0 || scopeCaret != m_nativeCaret ||
        start < 0 || start == end || end > expectedText.size() ||
        !literalReplaceContextError(
             expectedText, cursor, anchor, expectedText.mid(start, end - start),
             epoch).isEmpty()) {
      reject(tr("The selected range changed or cannot be verified"));
      return;
    }
  } else if (const auto error =
                 literalReplaceAllContextError(expectedText, cursor, anchor, epoch);
             !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  const auto arguments =
      literalReplaceAllArguments(text, replacement, matchCase, wholeWords,
                                 selectionOnly, matchDiacritics,
                                 regularExpression);
  if (undoBefore < 0 || redoBefore < 0 || arguments.isEmpty()) {
    reject("Replace All could not establish native history state");
    return;
  }
  m_literalReplaceIntent = intent;
  m_literalReplaceMatchTicket = 0;
  m_literalReplaceText = text;
  m_literalReplaceExpectedSelection.clear();
  m_literalReplaceSelected.clear();
  m_literalReplaceRectangle = {};
  m_literalReplaceParagraphBefore = paragraphSnapshot();
  m_literalReplaceUndoBefore = undoBefore;
  m_literalReplaceRedoBefore = redoBefore;
  m_literalReplaceReceipt = m_literalReplaceReceiptSuccess = false;
  m_literalReplaceNotFound = false;
  m_literalReplaceMatchCase = matchCase;
  m_literalReplaceMatchDiacritics = matchDiacritics;
  m_literalReplaceRegularExpression = regularExpression;
  m_literalReplaceAll = true;
  m_literalReplaceFinishQueued = false;
  m_literalReplaceDeadline->start(30000);
  invalidateGraphicContext();
  invalidateTableTextContext();
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:ExecuteSearch", arguments.constData(), true);
}
void LibreOfficeWorker::finishLiteralReplace(const QString &failure) {
  if (!m_literalReplaceIntent) return;
  const auto epoch = m_epoch;
  const auto intent = m_literalReplaceIntent;
  const auto matchTicket = m_literalReplaceMatchTicket;
  if (m_literalReplaceAll) {
    const int undoAfter = historyCount(false);
    const int redoAfter = historyCount(true);
    const bool replaced = failure.isEmpty() && m_literalReplaceReceipt &&
        m_literalReplaceReceiptSuccess && m_literalReplaceUndoBefore >= 0 &&
        undoAfter == m_literalReplaceUndoBefore + 1 && redoAfter == 0;
    const bool unchanged = failure.isEmpty() && m_literalReplaceReceipt &&
        !m_literalReplaceReceiptSuccess &&
        undoAfter == m_literalReplaceUndoBefore &&
        redoAfter == m_literalReplaceRedoBefore &&
        paragraphSnapshot() == m_literalReplaceParagraphBefore;
    QString error = failure;
    if (error.isEmpty() && !replaced && !unchanged)
      error = "LibreOffice did not confirm a bounded Replace All result; unsaved state remains protected";
    if (unchanged)
      emit editUnchanged(epoch, intent, "Replace All found no matching text");
    m_literalReplaceDeadline->stop();
    m_literalReplaceIntent = m_literalReplaceMatchTicket = 0;
    m_literalReplaceText.clear();
    m_literalReplaceSelected.clear();
    m_literalReplaceExpectedSelection.clear();
    m_literalReplaceParagraphBefore.clear();
    m_literalReplaceRectangle = {};
    m_literalReplaceUndoBefore = m_literalReplaceRedoBefore = -1;
    m_literalReplaceReceipt = m_literalReplaceReceiptSuccess =
        m_literalReplaceNotFound = false;
    m_literalReplaceMatchCase = false;
    m_literalReplaceMatchDiacritics = false;
    m_literalReplaceRegularExpression = false;
    m_literalReplaceAll = m_literalReplaceFinishQueued = false;
    if (!error.isEmpty() &&
        (error.contains("timed out") || error.contains("did not confirm")))
      m_literalReplaceBlocked = true;
    if (error.isEmpty() && !m_contextNeedsParagraph)
      refreshTextContext();
    emit literalReplaceResult(epoch, intent, 0, replaced, false, {}, {},
                              error);
    return;
  }
  const auto rectangle = m_literalReplaceRectangle;
  const bool foundNext = !m_literalReplaceNotFound && !rectangle.isEmpty();
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const bool paragraphChanged =
      paragraphSnapshot() != m_literalReplaceParagraphBefore;
  // Core25.8 reports success=false when Command=2 replaced the current match
  // but found no next match. SEARCH_NOT_FOUND plus one exact Undo entry and a
  // changed paragraph is the replacement receipt for that terminal case.
  // When Command=2 reports success=true and selects a next match, it can advance
  // into a consecutive identical paragraph whose getA11yFocusedParagraph() JSON
  // equals the pre-replace paragraph; one exact Undo entry (Redo=0) plus the
  // verified continuation selection confirms that single replacement.
  const bool continuationConfirmed =
      (m_literalReplaceNotFound && rectangle.isEmpty() && paragraphChanged) ||
      (m_literalReplaceReceiptSuccess && foundNext &&
       !m_literalReplaceSelected.isEmpty());
  const bool replaced = failure.isEmpty() && m_literalReplaceReceipt &&
      m_literalReplaceUndoBefore >= 0 &&
      undoAfter == m_literalReplaceUndoBefore + 1 && redoAfter == 0 &&
      continuationConfirmed;
  QString error = failure;
  if (error.isEmpty() && !replaced)
    error = "LibreOffice did not confirm exactly one literal replacement; unsaved state remains protected";
  if (!replaced && undoAfter == m_literalReplaceUndoBefore &&
      redoAfter == m_literalReplaceRedoBefore &&
      paragraphSnapshot() == m_literalReplaceParagraphBefore) {
    char *mime = nullptr;
    char *raw = m_document ? m_document->pClass->getTextSelection(
        m_document.get(), "text/plain;charset=utf-8", &mime) : nullptr;
    int length = 0;
    if (raw)
      while (length <= 8192 && raw[length]) ++length;
    const QString selected = raw && length <= 8192
        ? QString::fromUtf8(raw, length)
        : QString();
    free(raw);
    free(mime);
    if (selected == m_literalReplaceExpectedSelection)
      emit editUnchanged(epoch, intent, error);
  }
  const auto selected = m_literalReplaceSelected;
  m_literalReplaceDeadline->stop();
  m_literalReplaceIntent = m_literalReplaceMatchTicket = 0;
  m_literalReplaceText.clear();
  m_literalReplaceSelected.clear(); m_literalReplaceExpectedSelection.clear();
  m_literalReplaceParagraphBefore.clear();
  m_literalReplaceRectangle = {};
  m_literalReplaceUndoBefore = m_literalReplaceRedoBefore = -1;
  m_literalReplaceReceipt = m_literalReplaceReceiptSuccess =
      m_literalReplaceNotFound = false;
  m_literalReplaceMatchCase = false;
  m_literalReplaceMatchDiacritics = false;
  m_literalReplaceRegularExpression = false;
  m_literalReplaceAll = m_literalReplaceFinishQueued = false;
  if (!error.isEmpty() && error.contains("timed out"))
    m_literalReplaceBlocked = true;
  if (error.isEmpty() && !m_contextNeedsParagraph)
    refreshTextContext();
  emit literalReplaceResult(epoch, intent, matchTicket, replaced,
                            replaced && foundNext,
                            replaced && foundNext ? selected : QString(),
                            replaced && foundNext ? rectangle : QRectF(), error);
}
QString LibreOfficeWorker::insertionContextError(const QString &expected, int cursor, quint64 epoch) const {
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || m_composing || m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive || expected.size() > 65536 ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      d->pClass->getSelectionType(d) != LOK_SELTYPE_NONE ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition)) {
    return "Insertion requires an available text cursor without an object selection";
  }
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object().value("success");
  free(raw);
  if (state != QJsonValue(false) && state != QJsonValue(QStringLiteral("false"))) {
    return "Insertion requires a verified writable document";
  }
  raw = d->pClass->getA11yFocusedParagraph(d);
  const auto context = QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object(); free(raw);
  bool startOk = false, endOk = false;
  const auto start = context.value("start").toVariant().toInt(&startOk);
  const auto end = context.value("end").toVariant().toInt(&endOk);
  const bool collapsed = startOk && endOk &&
      ((start == -1 && end == -1) || (start == cursor && end == cursor));
  if (!context.contains("content") || context.value("content").toString() != expected ||
      cursor < 0 || cursor > expected.size() || d->pClass->getA11yCaretPosition(d) != cursor || !collapsed) {
    return "The text cursor changed before insertion; choose the action again";
  }
  return {};
}
void LibreOfficeWorker::tableStructure(const QString &uno, const QString &expected,
                                      int cursor, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent, "Table structure rejected before mutation");
    emit tableStructureRejected(epoch, intent, reason);
  };
  if (!isTableStructureCommand(uno) || !m_tableCommandsEnabled.contains(uno) ||
      m_tableDistributeRowsState->pending()) {
    reject("The native table action is unavailable"); return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch); !error.isEmpty()) {
    reject(error); return;
  }
  // Invalidate before dispatch: structural edits can move the real cell even
  // if Core's cached paragraph/caret still equals the preceding snapshot.
  invalidateTableTextContext();
  m_document->pClass->postUnoCommand(m_document.get(), uno.toUtf8().constData(), nullptr, true);
  // Void/result false never proves unchanged; native modified/save owns dirty.
}
void LibreOfficeWorker::splitTableCell(
    int amount, bool horizontal, bool proportional, const QString &expected,
    int cursor, int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Split Cells rejected before mutation");
    emit splitTableCellResult(epoch, intent, contextGeneration, amount,
                              horizontal, proportional, false, reason);
  };
  auto *d = m_document.get();
  if (amount < 2 || amount > 20 || (!horizontal && proportional)) {
    reject("Split Cells accepts 2–20 cells; equal proportions apply only horizontally");
    return;
  }
  if (!d || !intent || !contextGeneration || m_splitCellIntent ||
      m_tableDistributeRowsState->pending() ||
      contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn || rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 0 || column < 0 ||
      rows < 1 || columns < 1 || row >= rows || column >= columns ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell")) {
    reject("Split Cells requires the current single-level table cell");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Split Cells could not establish native history state");
    return;
  }
  m_splitCellAmount = amount;
  m_splitCellHorizontal = horizontal;
  m_splitCellProportional = proportional;
  m_splitCellIntent = intent;
  m_splitCellContextGeneration = contextGeneration;
  m_splitCellUndoBefore = undoBefore;
  m_splitCellRedoBefore = redoBefore;
  m_splitCellParagraphBefore = paragraphSnapshot();
  m_splitCellCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_splitCellSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
          ? d->pClass->getSelectionType(d)
          : -1;
  m_splitCellDeadline->start(15000);
  const auto args = QJsonDocument(QJsonObject{
      {"Amount", QJsonObject{{"type", "long"}, {"value", amount}}},
      {"Horizontal",
       QJsonObject{{"type", "boolean"}, {"value", horizontal}}},
      {"Proportional",
       QJsonObject{{"type", "boolean"}, {"value", proportional}}}})
                        .toJson(QJsonDocument::Compact);
  invalidateTableTextContext();
  d->pClass->postUnoCommand(d, ".uno:SplitCell", args.constData(), true);
}
void LibreOfficeWorker::finishSplitTableCell(const QString &failure) {
  if (!m_splitCellIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_splitCellIntent;
  const auto generation = m_splitCellContextGeneration;
  const int amount = m_splitCellAmount;
  const bool horizontal = m_splitCellHorizontal;
  const bool proportional = m_splitCellProportional;
  QString error = failure;
  bool applied = false;
  if (m_document && m_splitCellUndoBefore >= 0 && m_splitCellRedoBefore >= 0)
    applied = historyCount(false) == m_splitCellUndoBefore + 1 &&
        historyCount(true) == 0;
  if (!m_document && error.isEmpty())
    error =
        "Split Cells document context disappeared; unsaved state remains protected";
  if (!applied && m_document) {
    const bool unchanged = historyCount(false) == m_splitCellUndoBefore &&
        historyCount(true) == m_splitCellRedoBefore &&
        paragraphSnapshot() == m_splitCellParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_splitCellCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_splitCellSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the table cell unchanged");
      if (error.isEmpty())
        error = "The requested cell split is unavailable in this table";
    } else if (error.isEmpty()) {
      error =
          "LibreOffice did not confirm Split Cells; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_splitCellDeadline->stop();
  m_splitCellAmount = 0;
  m_splitCellHorizontal = true;
  m_splitCellProportional = false;
  m_splitCellIntent = m_splitCellContextGeneration = 0;
  m_splitCellUndoBefore = m_splitCellRedoBefore = m_splitCellCursorBefore =
      m_splitCellSelectionBefore = -1;
  m_splitCellParagraphBefore.clear();
  emit splitTableCellResult(epoch, intent, generation, amount, horizontal,
                            proportional, applied, error);
  refreshTextContext();
}
void LibreOfficeWorker::splitTable(
    int mode, const QString &expected, int cursor, int row, int column,
    int rows, int columns, quint64 contextGeneration, quint64 epoch,
    quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Split Table rejected before mutation");
    emit splitTableResult(epoch, intent, contextGeneration, mode, false,
                          false, reason);
  };
  auto *d = m_document.get();
  if (!isValidSplitTableMode(mode)) {
    reject("Split Table requires a valid split mode");
    return;
  }
  if (!d || !intent || !contextGeneration ||
      m_tableSplitState->pending() || bookmarkNavigationConflictPending() ||
      m_tableToTextIntent || m_searchTicket || m_splitCellIntent ||
      m_tableBorderIntent || m_tableCellBackgroundIntent ||
      m_tableCellVerticalAlignmentIntent || m_tableSelectionTicket ||
      m_documentReadOnly || !m_imageViewWritable ||
      contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn ||
      rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 1 || column < 0 ||
      rows < 2 || columns < 1 || row >= rows || column >= columns ||
      !m_tableCommandsEnabled.contains(".uno:SplitTable")) {
    reject(
        "Split Table requires the current writable ordinary single-level table cell at row 2 or below");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Split Table could not establish native history state");
    return;
  }
  m_tableSplitState->intent = intent;
  m_tableSplitState->contextGeneration = contextGeneration;
  m_tableSplitState->mode = mode;
  m_tableSplitState->undoBefore = undoBefore;
  m_tableSplitState->redoBefore = redoBefore;
  m_tableSplitState->contextNeedsParagraphBefore = m_contextNeedsParagraph;
  m_tableSplitState->paragraphBefore = paragraphSnapshot();
  m_tableSplitState->cursorBefore = d->pClass->getA11yCaretPosition(d);
  m_tableSplitState->selectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
          ? d->pClass->getSelectionType(d)
          : -1;
  m_tableSplitState->receiptObserved = false;
  m_tableSplitState->receiptWasModified = false;
  m_tableSplitState->deadline->start(15000);
  const auto arguments = splitTableArguments(mode);
  invalidateTableTextContext();
  d->pClass->postUnoCommand(d, ".uno:SplitTable",
                            arguments.constData(), true);
}
void LibreOfficeWorker::finishSplitTable(const QString &failure) {
  if (!m_tableSplitState->pending())
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableSplitState->intent;
  const auto generation = m_tableSplitState->contextGeneration;
  const int mode = m_tableSplitState->mode;
  const bool contextNeedsParagraphBefore =
      m_tableSplitState->contextNeedsParagraphBefore;
  auto *d = m_document.get();
  const int undoAfter = d ? historyCount(false) : -1;
  const int redoAfter = d ? historyCount(true) : -1;
  const QByteArray paragraphAfter = d ? paragraphSnapshot() : QByteArray();
  const int cursorAfter = d ? d->pClass->getA11yCaretPosition(d) : -1;
  const int selectionAfter =
      (d && LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType))
          ? d->pClass->getSelectionType(d)
          : -1;
  const auto decision = m_tableSplitState->resolve(
      d != nullptr, undoAfter, redoAfter, paragraphAfter, cursorAfter,
      selectionAfter, m_tableStack.size(), m_tableContextGeneration, failure);
  if (decision.applied) {
    scheduleUndoRedoHistoryRefresh();
  } else if (decision.unchanged) {
    m_contextNeedsParagraph = contextNeedsParagraphBefore;
    emit editUnchanged(epoch, intent,
                       "LibreOffice left the table unchanged");
  }
  emit splitTableResult(epoch, intent, generation, mode, decision.applied,
                        decision.mutationStarted, decision.error);
  refreshTextContext();
}
void LibreOfficeWorker::distributeTableRows(
    const QString &expected, int cursor, int row, int column, int rows,
    int columns, quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Distribute Rows Evenly rejected before mutation");
    emit tableDistributeRowsResult(epoch, intent, contextGeneration, false,
                                   true, false, reason);
  };
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || !intent || !contextGeneration ||
      m_tableDistributeRowsState->pending() ||
      bookmarkNavigationConflictPending() || m_tableToTextIntent ||
      m_searchTicket || m_splitCellIntent || m_tableBorderIntent ||
      m_tableCellBackgroundIntent || m_tableCellVerticalAlignmentIntent ||
      m_tableSelectionTicket || m_documentReadOnly ||
      !m_imageViewWritableKnown || !m_imageViewWritable || m_composing ||
      m_nonTextContext || m_contextNeedsParagraph || !m_graphicSelectionKnown ||
      m_graphicSelectionActive ||
      contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn ||
      rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 0 || column < 0 ||
      rows < 2 || columns < 1 || row >= rows || column >= columns ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell") ||
      expected.size() > 65536 || cursor < 0 || cursor > expected.size() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      d->pClass->getSelectionType(d) != LOK_SELTYPE_TEXT ||
      !m_tableDistributeRowsState->multiRowSelectionActive(
          LOK_SELTYPE_TEXT, m_tableStack, m_tableRow) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getCommandValues) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition)) {
    reject(
        "Distribute Rows Evenly requires a writable single-level table with at least two selected rows");
    return;
  }
  char *rawReadOnly = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto readOnly =
      QJsonDocument::fromJson(QByteArray(rawReadOnly ? rawReadOnly : ""))
          .object()
          .value("success");
  free(rawReadOnly);
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false"))) {
    reject(
        "Distribute Rows Evenly requires a writable single-level table with at least two selected rows");
    return;
  }
  char *rawParagraph = d->pClass->getA11yFocusedParagraph(d);
  const auto paragraph =
      QJsonDocument::fromJson(QByteArray(rawParagraph ? rawParagraph : ""))
          .object();
  free(rawParagraph);
  if (!paragraph.contains("content") ||
      paragraph.value("content").toString() != expected ||
      d->pClass->getA11yCaretPosition(d) != cursor) {
    reject("The table context changed before Distribute Rows Evenly was sent");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Distribute Rows Evenly could not establish native history state");
    return;
  }
  m_tableDistributeRowsState->begin(
      intent, epoch, contextGeneration, undoBefore, redoBefore,
      d->pClass->getA11yCaretPosition(d), LOK_SELTYPE_TEXT, m_tableRow,
      m_tableColumn, rows, columns, paragraphSnapshot());
  m_tableDistributeRowsState->deadline->start(15000);
  // Row-height distribution does not split or destroy the table; preserve
  // focused-cell context and selection tracking across completion.
  d->pClass->postUnoCommand(d, ".uno:DistributeRows", nullptr, true);
}
void LibreOfficeWorker::finishTableDistributeRows(const QString &failure) {
  if (!m_tableDistributeRowsState->pending())
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableDistributeRowsState->intent;
  const auto generation = m_tableDistributeRowsState->contextGeneration;
  auto *d = m_document.get();
  const int undoAfter = d ? historyCount(false) : -1;
  const int redoAfter = d ? historyCount(true) : -1;
  const QByteArray paragraphAfter = d ? paragraphSnapshot() : QByteArray();
  const int cursorAfter = d ? d->pClass->getA11yCaretPosition(d) : -1;
  const int selectionAfter =
      (d && LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType))
          ? d->pClass->getSelectionType(d)
          : -1;
  const int tableRowsAfter =
      m_tableStack.size() == 1 ? m_tableStack.constFirst().height() : 0;
  const int tableColumnsAfter =
      m_tableStack.size() == 1 ? m_tableStack.constFirst().width() : 0;
  const auto decision = m_tableDistributeRowsState->resolve(
      d != nullptr, undoAfter, redoAfter, paragraphAfter, cursorAfter,
      selectionAfter, m_tableStack.size(), m_tableRow, m_tableColumn,
      tableRowsAfter, tableColumnsAfter, m_tableContextGeneration, failure);
  if (decision.applied) {
    scheduleUndoRedoHistoryRefresh();
  } else if (decision.unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice left the table row heights unchanged");
  }
  emit tableDistributeRowsResult(epoch, intent, generation, decision.applied,
                                 decision.unchanged, decision.mutationStarted,
                                 decision.error);
  refreshTextContext();
}
void LibreOfficeWorker::setTableBorder(
    const QString &preset, const QString &expected, int cursor, int row,
    int column, int rows, int columns, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Table Borders rejected before mutation");
    emit tableBorderResult(epoch, intent, contextGeneration, preset, false,
                           reason);
  };
  auto *d = m_document.get();
  const auto arguments = tableBorderArguments(preset);
  if (!d || !intent || !contextGeneration || arguments.isEmpty() ||
      m_tableBorderIntent || m_tableCellBackgroundIntent ||
      m_tableCellVerticalAlignmentIntent ||
      m_tableDistributeRowsState->pending() ||
      contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn || rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 0 || column < 0 ||
      rows < 1 || columns < 1 || row >= rows || column >= columns ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell")) {
    reject("Table Borders requires the current ordinary single-level table cell");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Table Borders could not establish native history state");
    return;
  }
  m_tableBorderPreset = preset;
  m_tableBorderIntent = intent;
  m_tableBorderContextGeneration = contextGeneration;
  m_tableBorderUndoBefore = undoBefore;
  m_tableBorderRedoBefore = redoBefore;
  m_tableBorderParagraphBefore = paragraphSnapshot();
  m_tableBorderCursorBefore = d->pClass->getA11yCaretPosition(d);
  m_tableBorderSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
          ? d->pClass->getSelectionType(d)
          : -1;
  m_tableBorderDeadline->start(15000);
  // Unlike Split Cells, a border preset does not change table geometry or
  // move the caret. Preserve the revalidated focused-cell context so the user
  // can make a second border choice without leaving and re-entering the cell.
  d->pClass->postUnoCommand(d, ".uno:SetBorderStyle",
                            arguments.constData(), true);
}
void LibreOfficeWorker::finishTableBorder(const QString &failure) {
  if (!m_tableBorderIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableBorderIntent;
  const auto generation = m_tableBorderContextGeneration;
  const auto preset = m_tableBorderPreset;
  QString error = failure;
  bool applied = false;
  if (m_document && m_tableBorderUndoBefore >= 0 &&
      m_tableBorderRedoBefore >= 0)
    applied = historyCount(false) == m_tableBorderUndoBefore + 1 &&
        historyCount(true) == 0;
  if (!m_document && error.isEmpty())
    error =
        "Table Borders document context disappeared; unsaved state remains protected";
  if (!applied && m_document) {
    const bool unchanged = historyCount(false) == m_tableBorderUndoBefore &&
        historyCount(true) == m_tableBorderRedoBefore &&
        paragraphSnapshot() == m_tableBorderParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableBorderCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableBorderSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the table border unchanged");
      if (error.isEmpty())
        error = "The requested border arrangement is already present or unavailable";
    } else if (error.isEmpty()) {
      error =
          "LibreOffice did not confirm Table Borders; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_tableBorderDeadline->stop();
  m_tableBorderPreset.clear();
  m_tableBorderIntent = m_tableBorderContextGeneration = 0;
  m_tableBorderUndoBefore = m_tableBorderRedoBefore =
      m_tableBorderCursorBefore = m_tableBorderSelectionBefore = -1;
  m_tableBorderParagraphBefore.clear();
  emit tableBorderResult(epoch, intent, generation, preset, applied, error);
  refreshTextContext();
}
void LibreOfficeWorker::setTableCellBackground(
    const QString &requestedColor, const QString &expected, int cursor,
    int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto color = canonicalTableCellBackground(requestedColor);
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Cell Background rejected before mutation");
    emit tableCellBackgroundResult(epoch, intent, contextGeneration, color,
                                  false, reason);
  };
  auto *d = m_document.get();
  const auto arguments = tableCellBackgroundArguments(color);
  if (!d || !intent || !contextGeneration || arguments.isEmpty() ||
      m_tableBorderIntent || m_tableCellBackgroundIntent ||
      m_tableCellVerticalAlignmentIntent ||
      m_tableDistributeRowsState->pending() ||
      contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn || rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 0 || column < 0 ||
      rows < 1 || columns < 1 || row >= rows || column >= columns ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell")) {
    reject(
        "Cell Background requires the current ordinary single-level table cell");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Cell Background could not establish native history state");
    return;
  }
  m_tableCellBackgroundColor = color;
  m_tableCellBackgroundIntent = intent;
  m_tableCellBackgroundContextGeneration = contextGeneration;
  m_tableCellBackgroundUndoBefore = undoBefore;
  m_tableCellBackgroundRedoBefore = redoBefore;
  m_tableCellBackgroundParagraphBefore = paragraphSnapshot();
  m_tableCellBackgroundCursorBefore =
      d->pClass->getA11yCaretPosition(d);
  m_tableCellBackgroundSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
          ? d->pClass->getSelectionType(d)
          : -1;
  m_tableCellBackgroundDeadline->start(15000);
  d->pClass->postUnoCommand(d, ".uno:TableCellBackgroundColor",
                            arguments.constData(), true);
}
void LibreOfficeWorker::finishTableCellBackground(const QString &failure) {
  if (!m_tableCellBackgroundIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableCellBackgroundIntent;
  const auto generation = m_tableCellBackgroundContextGeneration;
  const auto color = m_tableCellBackgroundColor;
  QString error = failure;
  bool applied = false;
  if (m_document && m_tableCellBackgroundUndoBefore >= 0 &&
      m_tableCellBackgroundRedoBefore >= 0)
    applied = historyCount(false) == m_tableCellBackgroundUndoBefore + 1 &&
        historyCount(true) == 0;
  if (!m_document && error.isEmpty())
    error =
        "Cell Background document context disappeared; unsaved state remains protected";
  if (!applied && m_document) {
    const bool unchanged =
        historyCount(false) == m_tableCellBackgroundUndoBefore &&
        historyCount(true) == m_tableCellBackgroundRedoBefore &&
        paragraphSnapshot() == m_tableCellBackgroundParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableCellBackgroundCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableCellBackgroundSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the cell background unchanged");
      if (error.isEmpty())
        error = "The requested cell background is already present or unavailable";
    } else if (error.isEmpty()) {
      error =
          "LibreOffice did not confirm Cell Background; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_tableCellBackgroundDeadline->stop();
  m_tableCellBackgroundColor.clear();
  m_tableCellBackgroundIntent = m_tableCellBackgroundContextGeneration = 0;
  m_tableCellBackgroundUndoBefore = m_tableCellBackgroundRedoBefore =
      m_tableCellBackgroundCursorBefore =
          m_tableCellBackgroundSelectionBefore = -1;
  m_tableCellBackgroundParagraphBefore.clear();
  emit tableCellBackgroundResult(epoch, intent, generation, color, applied,
                                 error);
  refreshTextContext();
}
void LibreOfficeWorker::setTableCellVerticalAlignment(
    const QString &alignment, const QString &expected, int cursor, int row,
    int column, int rows, int columns, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  const auto uno = tableCellVerticalAlignmentUno(alignment);
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Cell vertical alignment rejected before mutation");
    emit tableCellVerticalAlignmentResult(
        epoch, intent, contextGeneration, alignment, false, reason);
  };
  auto *d = m_document.get();
  if (!d || !intent || !contextGeneration || uno.isEmpty() ||
      m_tableBorderIntent || m_tableCellBackgroundIntent ||
      m_tableCellVerticalAlignmentIntent ||
      m_tableDistributeRowsState->pending() ||
      contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn || rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 0 || column < 0 ||
      rows < 1 || columns < 1 || row >= rows || column >= columns ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell")) {
    reject(
        "Cell vertical alignment requires the current ordinary single-level table cell");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Cell vertical alignment could not establish native history state");
    return;
  }
  m_tableCellVerticalAlignment = alignment;
  m_tableCellVerticalAlignmentIntent = intent;
  m_tableCellVerticalAlignmentContextGeneration = contextGeneration;
  m_tableCellVerticalAlignmentUndoBefore = undoBefore;
  m_tableCellVerticalAlignmentRedoBefore = redoBefore;
  m_tableCellVerticalAlignmentParagraphBefore = paragraphSnapshot();
  m_tableCellVerticalAlignmentCursorBefore =
      d->pClass->getA11yCaretPosition(d);
  m_tableCellVerticalAlignmentSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
          ? d->pClass->getSelectionType(d)
          : -1;
  m_tableCellVerticalAlignmentDeadline->start(15000);
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::finishTableCellVerticalAlignment(
    const QString &failure) {
  if (!m_tableCellVerticalAlignmentIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableCellVerticalAlignmentIntent;
  const auto generation = m_tableCellVerticalAlignmentContextGeneration;
  const auto alignment = m_tableCellVerticalAlignment;
  QString error = failure;
  bool applied = false;
  if (m_document && m_tableCellVerticalAlignmentUndoBefore >= 0 &&
      m_tableCellVerticalAlignmentRedoBefore >= 0)
    applied = historyCount(false) ==
                  m_tableCellVerticalAlignmentUndoBefore + 1 &&
        historyCount(true) == 0;
  if (!m_document && error.isEmpty())
    error =
        "Cell vertical-alignment document context disappeared; unsaved state remains protected";
  if (!applied && m_document) {
    const bool unchanged =
        historyCount(false) == m_tableCellVerticalAlignmentUndoBefore &&
        historyCount(true) == m_tableCellVerticalAlignmentRedoBefore &&
        paragraphSnapshot() == m_tableCellVerticalAlignmentParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_tableCellVerticalAlignmentCursorBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_tableCellVerticalAlignmentSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice left the cell vertical alignment unchanged");
      if (error.isEmpty())
        error =
            "The requested cell vertical alignment is already present or unavailable";
    } else if (error.isEmpty()) {
      error =
          "LibreOffice did not confirm cell vertical alignment; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_tableCellVerticalAlignmentDeadline->stop();
  m_tableCellVerticalAlignment.clear();
  m_tableCellVerticalAlignmentIntent =
      m_tableCellVerticalAlignmentContextGeneration = 0;
  m_tableCellVerticalAlignmentUndoBefore =
      m_tableCellVerticalAlignmentRedoBefore =
          m_tableCellVerticalAlignmentCursorBefore =
              m_tableCellVerticalAlignmentSelectionBefore = -1;
  m_tableCellVerticalAlignmentParagraphBefore.clear();
  emit tableCellVerticalAlignmentResult(epoch, intent, generation, alignment,
                                        applied, error);
  refreshTextContext();
}
void LibreOfficeWorker::convertTableToText(
    const QString &delimiter, const QString &expected, int cursor, int row,
    int column, int rows, int columns, quint64 contextGeneration,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Table to Text rejected before mutation");
    emit tableToTextResult(epoch, intent, contextGeneration, delimiter, false,
                           false, reason);
  };
  auto *d = m_document.get();
  if (delimiter != QStringLiteral("\t")) {
    reject("Table to Text v1 accepts only the tab delimiter");
    return;
  }
  if (!d || !intent || !contextGeneration || m_tableToTextIntent ||
      m_splitCellIntent || m_tableBorderIntent ||
      m_tableCellBackgroundIntent || m_tableCellVerticalAlignmentIntent ||
      m_tableDistributeRowsState->pending() ||
      m_tableSelectionTicket || contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow ||
      column != m_tableColumn || rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() || row < 0 || column < 0 ||
      rows < 1 || columns < 1 || row >= rows || column >= columns ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell")) {
    reject(
        "Table to Text requires the current ordinary single-level table cell");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Table to Text could not establish native history state");
    return;
  }

  m_tableToTextDelimiter = delimiter;
  m_tableToTextIntent = intent;
  m_tableToTextContextGeneration = contextGeneration;
  m_tableToTextUndoBefore = undoBefore;
  m_tableToTextRedoBefore = redoBefore;
  m_tableToTextReceiptObserved = false;
  m_tableToTextDeadline->start(15000);
  const auto arguments = QJsonDocument(QJsonObject{
      {"Delimiter", QJsonObject{{"type", "string"}, {"value", delimiter}}}})
                             .toJson(QJsonDocument::Compact);
  invalidateTableTextContext();
  d->pClass->postUnoCommand(d, ".uno:ConvertTableToText",
                            arguments.constData(), true);
}
void LibreOfficeWorker::finishTableToText(const QString &failure) {
  if (!m_tableToTextIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_tableToTextIntent;
  const auto generation = m_tableToTextContextGeneration;
  const auto delimiter = m_tableToTextDelimiter;
  QString error = failure;
  const bool converted = error.isEmpty() && m_document &&
      m_tableToTextReceiptObserved && m_tableToTextUndoBefore >= 0 &&
      m_tableToTextRedoBefore >= 0 &&
      historyCount(false) == m_tableToTextUndoBefore + 1 &&
      historyCount(true) == 0;
  if (!m_document && error.isEmpty())
    error =
        "Table to Text document context disappeared; unsaved state remains protected";
  if (!converted && error.isEmpty())
    error =
        "LibreOffice did not confirm Table to Text in native history; unsaved state remains protected";

  m_tableToTextDeadline->stop();
  m_tableToTextDelimiter.clear();
  m_tableToTextIntent = m_tableToTextContextGeneration = 0;
  m_tableToTextUndoBefore = m_tableToTextRedoBefore = -1;
  m_tableToTextReceiptObserved = false;
  if (converted) {
    // Core25.8 omits a reliable focused-cell exit notification here. Retire
    // the helper-owned identity explicitly so a stale cell can never authorize
    // another table mutation.
    m_tableStack.clear();
    m_tableRow = m_tableColumn = -1;
    if (++m_tableContextGeneration == 0)
      ++m_tableContextGeneration;
    m_tableFocusObserved = false;
    // Core25.8 can keep returning the removed cell's paragraph immediately
    // after conversion. Remain fail-closed until a later real native focus or
    // text-selection callback proves that its A11y paragraph has advanced.
    m_contextNeedsParagraph = true;
    m_searchCaretPosition = -1;
    error.clear();
  }
  emit tableToTextResult(epoch, intent, generation, delimiter, converted,
                         true, error);
  refreshTextContext();
}
QString LibreOfficeWorker::textToTableSelectionIdentity(
    const QString &expected, int cursor, int anchor, quint64 epoch,
    QByteArray *sha256, int *utf8Bytes) const {
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || m_composing || m_nonTextContext ||
      m_contextNeedsParagraph || !m_graphicSelectionKnown ||
      m_graphicSelectionActive || !m_tableStack.isEmpty() ||
      expected.size() > 65536 || cursor < 0 || cursor > expected.size() ||
      anchor < -1 || anchor > expected.size() ||
      (anchor >= 0 && anchor == cursor) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      d->pClass->getSelectionType(d) != LOK_SELTYPE_TEXT ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition))
    return "Text to Table requires the current ordinary native text selection outside a table";
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object()
                            .value("success");
  free(raw);
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false")))
    return "Text to Table requires a native document that was not loaded read-only";
  if (!m_imageViewWritable)
    return "Text to Table requires a verified editable view";

  // Writer 25.8.3.2 SwDoc::TextToTable() accepts redlines in the selected
  // range before changing the structure (sw/source/core/docnode/ndtbl.cxx).
  // Until a selection-local public query exists, bounded v1 must prove that
  // the authoritative live native catalogue is both valid and empty.
  const auto redlines = parseRedlineCatalogue(redlineCatalogueJson(d));
  if (!redlines.error.isEmpty())
    return "Text to Table could not prove that the document has no tracked changes";
  if (!redlines.redlines.isEmpty())
    return "Text to Table is unavailable while tracked changes exist";

  raw = d->pClass->getA11yFocusedParagraph(d);
  const auto context =
      QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  if (!context.contains("content") ||
      context.value("content").toString() != expected ||
      d->pClass->getA11yCaretPosition(d) != cursor ||
      (anchor >= 0 &&
       (!startOk || !endOk || start != anchor || end != cursor)))
    return "The native text selection changed before Text to Table";

  return boundedTextSelectionIdentity(d, sha256, utf8Bytes);
}
void LibreOfficeWorker::captureTextSelectionIdentity(
    const QString &expected, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  QByteArray sha256;
  int utf8Bytes = 0;
  QString error;
  if (!ticket || !contextGeneration || textToTableConflictPending())
    error = "Text-to-Table selection capture is unavailable for this request";
  else
    error = textToTableSelectionIdentity(expected, cursor, anchor, epoch,
                                         &sha256, &utf8Bytes);
  emit textSelectionIdentityResult(epoch, ticket, contextGeneration, sha256,
                                   utf8Bytes, error);
}
void LibreOfficeWorker::convertTextToTable(
    const QByteArray &selectionSha256, int selectionUtf8Bytes,
    const QString &expected, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Text to Table rejected before mutation");
    emit textToTableResult(epoch, intent, contextGeneration, false, true,
                           false, reason);
  };
  if (!intent || !contextGeneration ||
      selectionSha256.size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      selectionUtf8Bytes < 1 ||
      selectionUtf8Bytes > MaximumTextToTableSelectionBytes ||
      textToTableConflictPending()) {
    reject("Text to Table is unavailable for this request");
    return;
  }
  QByteArray currentSha256;
  int currentUtf8Bytes = 0;
  if (const auto error = textToTableSelectionIdentity(
          expected, cursor, anchor, epoch, &currentSha256,
          &currentUtf8Bytes);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  if (currentUtf8Bytes != selectionUtf8Bytes ||
      currentSha256 != selectionSha256) {
    reject("The native text selection changed after identity capture");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Text to Table could not establish native history state");
    return;
  }

  m_textToTableSelectionSha256 = selectionSha256;
  m_textToTableSelectionUtf8Bytes = selectionUtf8Bytes;
  m_textToTableIntent = intent;
  m_textToTableContextGeneration = contextGeneration;
  m_textToTableUndoBefore = undoBefore;
  m_textToTableRedoBefore = redoBefore;
  m_textToTableParagraphBefore = paragraphSnapshot();
  m_textToTableReceiptObserved = false;
  m_textToTableDeadline->start(15000);
  const auto arguments = QJsonDocument(QJsonObject{
      {"Delimiter", QJsonObject{{"type", "string"}, {"value", "\t"}}},
      {"WithHeader", QJsonObject{{"type", "boolean"}, {"value", false}}},
      {"RepeatHeaderLines", QJsonObject{{"type", "short"}, {"value", 0}}},
      {"WithBorder", QJsonObject{{"type", "boolean"}, {"value", true}}},
      {"DontSplitTable", QJsonObject{{"type", "boolean"}, {"value", false}}}})
                             .toJson(QJsonDocument::Compact);
  m_document->pClass->postUnoCommand(m_document.get(),
                                     ".uno:ConvertTextToTable",
                                     arguments.constData(), true);
}
void LibreOfficeWorker::finishTextToTable(const QString &failure) {
  if (!m_textToTableIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_textToTableIntent;
  const auto generation = m_textToTableContextGeneration;
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const bool converted = failure.isEmpty() && m_document &&
      m_textToTableReceiptObserved && m_textToTableUndoBefore >= 0 &&
      m_textToTableRedoBefore >= 0 &&
      undoAfter == m_textToTableUndoBefore + 1 && redoAfter == 0;

  QByteArray currentSha256;
  int currentUtf8Bytes = 0;
  const bool selectionUnchanged = m_document &&
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
      m_document->pClass->getSelectionType(m_document.get()) ==
          LOK_SELTYPE_TEXT &&
      boundedTextSelectionIdentity(m_document.get(), &currentSha256,
                                   &currentUtf8Bytes)
          .isEmpty() &&
      currentUtf8Bytes == m_textToTableSelectionUtf8Bytes &&
      currentSha256 == m_textToTableSelectionSha256;
  const bool unchanged = failure.isEmpty() && !converted && m_document &&
      m_textToTableReceiptObserved &&
      undoAfter == m_textToTableUndoBefore &&
      redoAfter == m_textToTableRedoBefore &&
      paragraphSnapshot() == m_textToTableParagraphBefore &&
      m_tableStack.isEmpty() && selectionUnchanged;

  QString error = failure;
  if (!m_document && error.isEmpty())
    error =
        "Text to Table document context disappeared; unsaved state remains protected";
  else if (unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice left Text to Table unchanged");
    error = "LibreOffice did not convert the selected text";
  } else if (!converted && error.isEmpty())
    error =
        "LibreOffice did not confirm Text to Table in native history; unsaved state remains protected";

  m_textToTableDeadline->stop();
  m_textToTableSelectionSha256.clear();
  m_textToTableSelectionUtf8Bytes = -1;
  m_textToTableIntent = m_textToTableContextGeneration = 0;
  m_textToTableUndoBefore = m_textToTableRedoBefore = -1;
  m_textToTableParagraphBefore.clear();
  m_textToTableReceiptObserved = false;
  emit textToTableResult(epoch, intent, generation, converted, unchanged,
                         converted || !unchanged, error);
  if (converted && m_tableStack.isEmpty()) {
    // If Core has not yet delivered the focused-cell callback, retire the
    // obsolete text identity. The later real callback restores context.
    m_contextNeedsParagraph = true;
    m_searchCaretPosition = -1;
    emit textContext(epoch, {}, -1);
  } else {
    refreshTextContext();
  }
}
QString LibreOfficeWorker::sortSelectionIdentity(
    const QString &mode, const QString &expected, int cursor, int anchor,
    int row, int column, int rows, int columns,
    quint64 tableContextGeneration, quint64 epoch,
    QByteArray *sha256, int *utf8Bytes) const {
  auto *document = m_document.get();
  const bool table = mode == QStringLiteral("table");
  if (!document || epoch != m_epoch ||
      (mode != QStringLiteral("text") && !table) || m_composing ||
      m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      expected.size() > 65536 || cursor < 0 || cursor > expected.size() ||
      anchor < -1 || anchor > expected.size() ||
      (anchor >= 0 && anchor == cursor) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType) ||
      document->pClass->getSelectionType(document) != LOK_SELTYPE_TEXT ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yCaretPosition))
    return "Sort requires the current bounded native selection";
  if (table) {
    if (!tableContextGeneration ||
        tableContextGeneration != m_tableContextGeneration ||
        m_tableStack.size() != 1 || row != m_tableRow ||
        column != m_tableColumn || rows != m_tableStack.constFirst().height() ||
        columns != m_tableStack.constFirst().width() || row < 0 ||
        column < 0 || rows < 1 || columns < 1 || row >= rows ||
        column >= columns)
      return "Table Sort requires the current single-level table selection";
  } else if (!m_tableStack.isEmpty() || tableContextGeneration || row != -1 ||
             column != -1 || rows != 0 || columns != 0) {
    return "Paragraph Sort requires a text selection outside a table";
  }
  char *raw = document->pClass->getCommandValues(document, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object()
                            .value("success");
  free(raw);
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false")))
    return "Sort requires a native document that was not loaded read-only";
  if (!m_imageViewWritable)
    return "Sort requires a verified editable view";

  const auto redlines = parseRedlineCatalogue(redlineCatalogueJson(document));
  if (!redlines.error.isEmpty())
    return "Sort could not prove that the document has no tracked changes";
  if (!redlines.redlines.isEmpty())
    return "Sort is unavailable while tracked changes exist";

  raw = document->pClass->getA11yFocusedParagraph(document);
  const auto context =
      QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  if (!context.contains("content") ||
      context.value("content").toString() != expected ||
      document->pClass->getA11yCaretPosition(document) != cursor ||
      (anchor >= 0 &&
       (!startOk || !endOk || start != anchor || end != cursor)))
    return "The native selection changed before Sort";
  const auto identity = boundedTextSelectionIdentity(
      document, sha256, utf8Bytes);
  return identity.isEmpty() ? QString() :
      QStringLiteral("Sort selection identity failed: %1").arg(identity);
}
void LibreOfficeWorker::captureSortSelectionIdentity(
    const QString &mode, const QString &expected, int cursor, int anchor,
    int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 tableContextGeneration,
    quint64 epoch, quint64 ticket) {
  QByteArray sha256;
  int utf8Bytes = 0;
  QString error;
  if (!ticket || !contextGeneration || sortConflictPending())
    error = "Sort selection capture is unavailable for this request";
  else
    error = sortSelectionIdentity(
        mode, expected, cursor, anchor, row, column, rows, columns,
        tableContextGeneration, epoch, &sha256, &utf8Bytes);
  emit sortSelectionIdentityResult(epoch, ticket, contextGeneration, mode,
                                   sha256, utf8Bytes, error);
}
void LibreOfficeWorker::sortSelection(
    const QString &mode, bool descending,
    const QByteArray &selectionSha256, int selectionUtf8Bytes,
    const QString &expected, int cursor, int anchor,
    int row, int column, int rows, int columns,
    quint64 contextGeneration, quint64 tableContextGeneration,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent, "Sort rejected before mutation");
    emit sortSelectionResult(epoch, intent, contextGeneration, mode,
                             descending, false, true, false, reason);
  };
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  if (!intent || !contextGeneration ||
      selectionSha256.size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      selectionUtf8Bytes < 1 ||
      selectionUtf8Bytes > MaximumTextToTableSelectionBytes ||
      sortConflictPending()) {
    reject("Sort is unavailable for this request");
    return;
  }
  QByteArray currentSha256;
  int currentUtf8Bytes = 0;
  if (const auto error = sortSelectionIdentity(
          mode, expected, cursor, anchor, row, column, rows, columns,
          tableContextGeneration, epoch, &currentSha256, &currentUtf8Bytes);
      !error.isEmpty()) {
    reject(error);
    return;
  }
  if (currentUtf8Bytes != selectionUtf8Bytes ||
      currentSha256 != selectionSha256) {
    reject("The native selection changed after Sort identity capture");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Sort could not establish native history state");
    return;
  }

  m_sortMode = mode;
  m_sortDescending = descending;
  m_sortSelectionSha256 = selectionSha256;
  m_sortSelectionUtf8Bytes = selectionUtf8Bytes;
  m_sortIntent = intent;
  m_sortContextGeneration = contextGeneration;
  m_sortUndoBefore = undoBefore;
  m_sortRedoBefore = redoBefore;
  m_sortParagraphBefore = paragraphSnapshot();
  m_sortWindowId = 0;
  m_sortResponseSent = m_sortDialogClosed =
      m_sortConfigurationSent = m_sortDirectionObserved =
          m_sortFinishQueued = false;
  m_sortDeadline->start(20000);
  const auto command = mode == QStringLiteral("table")
      ? QByteArray(".uno:TableSort") : QByteArray(".uno:SortDialog");
  m_document->pClass->postUnoCommand(m_document.get(), command.constData(),
                                     nullptr, true);
}
void LibreOfficeWorker::cancelSortDialog() {
  if (!m_sortWindowId || m_sortResponseSent || !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray cancel =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(m_document.get(), m_sortWindowId,
                                      cancel.constData());
}
void LibreOfficeWorker::finishSortSelection(const QString &failure) {
  if (!m_sortIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_sortIntent;
  const auto generation = m_sortContextGeneration;
  const auto mode = m_sortMode;
  const bool descending = m_sortDescending;
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const bool sorted = failure.isEmpty() && m_document &&
      m_sortResponseSent && m_sortDialogClosed &&
      m_sortDirectionObserved && m_sortUndoBefore >= 0 &&
      m_sortRedoBefore >= 0 && undoAfter == m_sortUndoBefore + 1 &&
      redoAfter == 0;
  QByteArray currentSha256;
  int currentUtf8Bytes = 0;
  const bool selectionUnchanged = m_document &&
      LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
      m_document->pClass->getSelectionType(m_document.get()) ==
          LOK_SELTYPE_TEXT &&
      boundedTextSelectionIdentity(m_document.get(), &currentSha256,
                                   &currentUtf8Bytes).isEmpty() &&
      currentUtf8Bytes == m_sortSelectionUtf8Bytes &&
      currentSha256 == m_sortSelectionSha256;
  const bool unchanged = !m_sortResponseSent && m_document &&
      m_sortUndoBefore >= 0 && m_sortRedoBefore >= 0 &&
      undoAfter == m_sortUndoBefore && redoAfter == m_sortRedoBefore &&
      paragraphSnapshot() == m_sortParagraphBefore && selectionUnchanged;
  QString error = failure;
  if (!m_document && error.isEmpty())
    error =
        "Sort document context disappeared; unsaved state remains protected";
  else if (unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice left Sort unchanged");
    if (error.isEmpty())
      error = "LibreOffice did not sort the native selection";
  } else if (!sorted && error.isEmpty()) {
    error =
        "LibreOffice did not confirm Sort in native history; unsaved state remains protected";
  }

  m_sortDeadline->stop();
  m_sortMode.clear();
  m_sortDescending = false;
  m_sortSelectionSha256.clear();
  m_sortSelectionUtf8Bytes = -1;
  m_sortIntent = m_sortContextGeneration = 0;
  m_sortUndoBefore = m_sortRedoBefore = -1;
  m_sortParagraphBefore.clear();
  m_sortWindowId = 0;
  m_sortResponseSent = m_sortDialogClosed =
      m_sortConfigurationSent = m_sortDirectionObserved =
          m_sortFinishQueued = false;
  emit sortSelectionResult(epoch, intent, generation, mode, descending,
                           sorted, unchanged, sorted || !unchanged, error);
  refreshTextContext();
}
void LibreOfficeWorker::scheduleCountSnapshot() {
  auto &state = *m_wordCount;
  if (!state.ticket || state.phase != WordCountWorkerState::Phase::Live ||
      state.snapshotView < 0 || state.finishQueued)
    return;
  state.finishQueued = true;
  enqueue([this, ticket = state.ticket, epoch = m_epoch] {
    auto &live = *m_wordCount;
    if (epoch != m_epoch || live.ticket != ticket ||
        live.phase != WordCountWorkerState::Phase::Live)
      return;
    const int undo = historyCount(false);
    const int redo = historyCount(true);
    const auto next = kitCountSnapshot(m_document.get(), live.snapshotView);
    if (epoch != m_epoch || live.ticket != ticket ||
        live.phase != WordCountWorkerState::Phase::Live)
      return;
    live.finishQueued = false;
    if (undo < 0 || redo < 0 || undo != historyCount(false) || redo != historyCount(true)) {
      emit failed(epoch, "Writer statistics lost the read-only history boundary");
      return;
    }
    if (next.isEmpty()) {
      finishLiveWordCount("Writer count snapshot lost its view");
      return;
    }
    if (live.data != next) {
      live.data = next;
      emit wordCountLiveResult(epoch, ticket, next, {});
    }
  });
}
void LibreOfficeWorker::requestWordCount(quint64 contextGeneration,
                                         quint64 epoch, quint64 ticket,
                                         bool live) {
  const auto reject = [&](const QString &error) {
    emit wordCountResult(epoch, ticket, contextGeneration, {}, false, false,
                         error);
  };
  if (!m_document || epoch != m_epoch || !ticket ||
      m_wordCount->ticket || bookmarkNavigationConflictPending()) {
    reject("Word Count is unavailable for this document context");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Word Count could not establish native history state");
    return;
  }
  auto &state = *m_wordCount;
  state.ticket = ticket;
  state.contextGeneration = contextGeneration;
  state.undoBefore = undoBefore;
  state.redoBefore = redoBefore;
  state.wantLive = live;
  if (!lokSupportsJsDialog(m_document.get())) {
    state.snapshotView = m_document->pClass->getView(m_document.get());
    const auto snapshot = kitCountSnapshot(m_document.get(), state.snapshotView);
    if (epoch != m_epoch || ticket != state.ticket)
      return;
    state.data = snapshot;
    finishWordCount(snapshot.isEmpty() ? QStringLiteral("Invalid Writer count snapshot") : QString());
    return;
  }
  state.deadline->start(20000);
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:WordCountDialog", nullptr, true);
}
void LibreOfficeWorker::receiveWordCountDialog(const QByteArray &payload) {
  if (payload.size() > 64 * 1024)
    return;
  const auto event = QJsonDocument::fromJson(payload).object();
  if (event.value("jsontype") != "dialog")
    return;
  auto &state = *m_wordCount;
  const auto epoch = m_epoch;
  const auto ticket = state.ticket;
  const auto window = event.value("id").toInteger();
  const auto action = event.value("action").toString();
  const auto queueFinish = [this, epoch, ticket](const QString &error,
                                                 int settleMs) {
    if (m_wordCount->finishQueued)
      return;
    m_wordCount->finishQueued = true;
    QTimer::singleShot(settleMs, this, [this, epoch, ticket, error] {
      enqueue([this, epoch, ticket, error] {
        if (m_epoch != epoch || m_wordCount->ticket != ticket)
          return;
        if (m_wordCount->phase != WordCountWorkerState::Phase::Opening) {
          finishLiveWordCount(error);
          return;
        }
        if (!error.isEmpty())
          cancelWordCountDialog();
        finishWordCount(error);
      });
    });
  };

  if (!state.windowId && action.isEmpty()) {
    if (event.value("dialogid") != "WordCountDialog") {
      queueFinish("LibreOffice opened an unexpected dialog for Word Count", 0);
      return;
    }
    if (window > 0)
      state.windowId = quint64(window);
    QString error;
    state.data = wordCountDialogData(event, &error);
    if (!state.windowId || !error.isEmpty()) {
      queueFinish(error.isEmpty()
                      ? QStringLiteral("LibreOffice omitted the Word Count window")
                      : error,
                  0);
      return;
    }
    // The standardized-pages row is optional. Keep the existing snapshot
    // behavior for that configuration until its live updates are verified.
    state.wantLive = state.wantLive &&
        !state.data.value("standardizedPagesVisible").toBool();
    if (state.wantLive) {
      state.updates.emplace(state.windowId, state.data);
      queueFinish({}, 200);
    } else {
      QMetaObject::invokeMethod(this, [this, epoch, ticket] {
        enqueue([this, epoch, ticket] {
          if (m_epoch == epoch && m_wordCount->ticket == ticket)
            cancelWordCountDialog();
        });
      });
    }
    return;
  }
  if (window <= 0 || quint64(window) != state.windowId)
    return;
  if (action == "close") {
    state.dialogClosed = true;
    if (state.phase == WordCountWorkerState::Phase::Opening &&
        (!state.responseSent || state.data.isEmpty())) {
      queueFinish("LibreOffice closed Word Count before returning its values", 0);
    } else {
      queueFinish({}, 200);
    }
    return;
  }
  if (!state.updates || state.dialogClosed ||
      state.phase == WordCountWorkerState::Phase::Closing)
    return;
  if (auto update = state.updates->update(event)) {
    state.data = std::move(*update);
    if (state.phase == WordCountWorkerState::Phase::Live)
      emit wordCountLiveResult(epoch, ticket, state.data, {});
  }
}
void LibreOfficeWorker::cancelWordCountDialog() {
  auto &state = *m_wordCount;
  if (!state.windowId || state.responseSent || state.dialogClosed ||
      !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  state.responseSent = true;
  const QByteArray close =
      R"({"id":"close","type":"responsebutton","cmd":"click","data":"7"})";
  lokSendDialogEvent(m_document.get(), state.windowId,
                                      close.constData());
}
void LibreOfficeWorker::closeLiveWordCount(quint64 epoch, quint64 ticket) {
  auto &state = *m_wordCount;
  if (epoch != m_epoch || !ticket || ticket != state.ticket ||
      state.phase != WordCountWorkerState::Phase::Live || state.dialogClosed)
    return;
  if (state.snapshotView >= 0) {
    finishLiveWordCount({});
    return;
  }
  state.phase = WordCountWorkerState::Phase::Closing;
  state.deadline->start(5000);
  cancelWordCountDialog();
}
void LibreOfficeWorker::finishLiveWordCount(const QString &error) {
  const auto ticket = m_wordCount->ticket;
  m_wordCount->reset();
  emit wordCountLiveResult(m_epoch, ticket, {}, error);
}
void LibreOfficeWorker::finishWordCount(const QString &failure) {
  auto &state = *m_wordCount;
  if (!state.ticket)
    return;
  const auto epoch = m_epoch;
  const auto ticket = state.ticket;
  const auto generation = state.contextGeneration;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool mutationObserved = state.undoBefore >= 0 && state.redoBefore >= 0 &&
      undoAfter >= 0 && redoAfter >= 0 &&
      (undoAfter != state.undoBefore || redoAfter != state.redoBefore);
  const bool live = state.wantLive && !state.dialogClosed && !state.responseSent;
  const bool complete = failure.isEmpty() && m_document &&
      (state.snapshotView >= 0 || live || (state.responseSent && state.dialogClosed)) &&
      !state.data.isEmpty() && !mutationObserved &&
      undoAfter == state.undoBefore && redoAfter == state.redoBefore;
  if (complete && live) {
    state.deadline->stop();
    state.phase = WordCountWorkerState::Phase::Live;
    state.finishQueued = false;
    auto data = state.data;
    data.insert("live", true);
    emit wordCountResult(epoch, ticket, generation, data, true, false, {});
    return;
  }
  QString error = failure;
  if (mutationObserved)
    error = "Word Count changed native history; unsaved state remains protected";
  else if (!complete && error.isEmpty())
    error = "LibreOffice did not confirm the Word Count dialog lifecycle";
  const auto data = complete ? state.data : QVariantMap();
  if (!complete)
    cancelWordCountDialog();
  state.reset();
  emit wordCountResult(epoch, ticket, generation, data, complete,
                       mutationObserved, error);
}
void LibreOfficeWorker::requestSpellingDialog(
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit spellingDialogResult(epoch, ticket, contextGeneration, {}, false,
                              false, error);
  };
  if (!m_document || epoch != m_epoch || !ticket || !contextGeneration ||
      !m_dictionaryAvailable || m_spellingState->ticket || m_spellingState->intent ||
      bookmarkNavigationConflictPending() ||
      !lokSupportsJsDialog(m_document.get())) {
    reject("Spelling is unavailable for this document context");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Spelling could not establish native history state");
    return;
  }
  m_spellingState->ticket = ticket;
  m_spellingState->contextGeneration = contextGeneration;
  m_spellingState->undoBefore = undoBefore;
  m_spellingState->redoBefore = redoBefore;
  m_spellingState->mutationStarted = false;
  m_spellingState->deadline->start(20000);
  beginSpellingDialog();
}
void LibreOfficeWorker::applySpellingSuggestion(
    const QByteArray &identity, const QString &suggestion, int suggestionIndex,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent, "Spelling rejected before mutation");
    emit spellingSuggestionResult(epoch, intent, contextGeneration, {}, false,
                                  true, false, error);
  };
  if (!m_document || epoch != m_epoch || !intent || !contextGeneration ||
      !m_dictionaryAvailable || m_documentReadOnly || m_spellingState->ticket ||
      m_spellingState->intent || identity.size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      suggestion.isEmpty() || suggestion.size() > 512 ||
      suggestionIndex < 0 || suggestionIndex >= 256 ||
      bookmarkNavigationConflictPending() ||
      !lokSupportsJsDialog(m_document.get())) {
    reject("Spelling requires a current prepared writable document");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Spelling could not establish native history state");
    return;
  }
  m_spellingState->intent = intent;
  m_spellingState->contextGeneration = contextGeneration;
  m_spellingState->undoBefore = undoBefore;
  m_spellingState->redoBefore = redoBefore;
  m_spellingState->expectedIdentity = identity;
  m_spellingState->expectedSuggestion = suggestion;
  m_spellingState->expectedSuggestionIndex = suggestionIndex;
  m_spellingState->mutationStarted = false;
  m_spellingState->deadline->start(20000);
  beginSpellingDialog();
}
void LibreOfficeWorker::beginSpellingDialog() {
  if ((!m_spellingState->ticket && !m_spellingState->intent) || !m_document)
    return;
  m_spellingState->beginDialogAttempt();
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:SpellingAndGrammarDialog", nullptr, true);
}
bool LibreOfficeWorker::spellingDialogReady() const {
  return m_spellingState->dialogReady();
}
void LibreOfficeWorker::cancelSpellingDialog() {
  if (!m_spellingState->windowId || !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray close =
      R"({"id":"close","type":"responsebutton","cmd":"click","data":"7"})";
  lokSendDialogEvent(m_document.get(), m_spellingState->windowId,
                                      close.constData());
}
void LibreOfficeWorker::finishSpellingDialog(const QString &failure) {
  if (!m_spellingState->ticket && !m_spellingState->intent)
    return;
  const auto epoch = m_epoch;
  const auto ticket = m_spellingState->ticket;
  const auto intent = m_spellingState->intent;
  const auto generation = m_spellingState->contextGeneration;
  const auto data = m_spellingState->data;
  const bool mutationStarted = m_spellingState->mutationStarted;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool historyUnchanged = m_spellingState->undoBefore >= 0 &&
      m_spellingState->redoBefore >= 0 && undoAfter == m_spellingState->undoBefore &&
      redoAfter == m_spellingState->redoBefore;
  const bool readComplete = ticket && failure.isEmpty() &&
      m_spellingState->responseSent && m_spellingState->dialogClosed &&
      !data.isEmpty() && historyUnchanged;
  const bool changed = intent && failure.isEmpty() &&
      m_spellingState->responseSent && m_spellingState->dialogClosed &&
      mutationStarted && m_spellingState->undoBefore >= 0 &&
      undoAfter == m_spellingState->undoBefore + 1 && redoAfter == 0;
  const bool unchanged = intent && historyUnchanged && !mutationStarted;
  QString error = failure;
  if (!m_document && error.isEmpty())
    error = "Spelling context disappeared; unsaved state remains protected";
  else if (ticket && !readComplete && error.isEmpty())
    error = "LibreOffice did not confirm the Spelling dialog lifecycle";
  else if (intent && !changed && !unchanged && error.isEmpty())
    error = "LibreOffice did not confirm the spelling correction; unsaved state remains protected";
  else if (unchanged && error.isEmpty())
    error = "LibreOffice left the spelling correction unchanged";

  m_spellingState->reset();

  if (ticket) {
    emit spellingDialogResult(epoch, ticket, generation,
                              readComplete ? data : QVariantMap(),
                              readComplete, !historyUnchanged, error);
  } else {
    if (unchanged)
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the spelling correction unchanged");
    emit spellingSuggestionResult(
        epoch, intent, generation, changed ? data : QVariantMap(), changed,
        unchanged, mutationStarted && !unchanged, error);
  }
}
void LibreOfficeWorker::requestThesaurusDialog(
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit thesaurusDialogResult(epoch, ticket, contextGeneration, {}, false,
                               false, error);
  };
  auto *state = m_thesaurusState;
  if (!m_document || epoch != m_epoch || !ticket || !contextGeneration ||
      !m_dictionaryAvailable || m_documentReadOnly || state->ticket ||
      state->intent || bookmarkNavigationConflictPending() ||
      !lokSupportsJsDialog(m_document.get())) {
    reject("Thesaurus is unavailable for this document context");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Thesaurus could not establish native history state");
    return;
  }
  state->ticket = ticket;
  state->contextGeneration = contextGeneration;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->deadline->start(20000);
  beginThesaurusDialog();
}
void LibreOfficeWorker::applyThesaurusAlternative(
    const QByteArray &identity, const QString &alternative, int nativeRow,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent, "Thesaurus rejected before mutation");
    emit thesaurusAlternativeResult(epoch, intent, contextGeneration, {},
                                    false, true, false, error);
  };
  auto *state = m_thesaurusState;
  if (!m_document || epoch != m_epoch || !intent || !contextGeneration ||
      !m_dictionaryAvailable || m_documentReadOnly || state->ticket ||
      state->intent || identity.size() !=
          QCryptographicHash::hashLength(QCryptographicHash::Sha256) ||
      alternative.isEmpty() || alternative.size() > 512 || nativeRow < 0 ||
      nativeRow >= 512 || bookmarkNavigationConflictPending() ||
      !lokSupportsJsDialog(m_document.get())) {
    reject("Thesaurus requires a current prepared writable document");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Thesaurus could not establish native history state");
    return;
  }
  state->intent = intent;
  state->contextGeneration = contextGeneration;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->expectedIdentity = identity;
  state->expectedAlternative = alternative;
  state->expectedNativeRow = nativeRow;
  state->deadline->start(20000);
  beginThesaurusDialog();
}
void LibreOfficeWorker::beginThesaurusDialog() {
  auto *state = m_thesaurusState;
  if ((!state->ticket && !state->intent) || !m_document)
    return;
  state->windowId = 0;
  state->data.clear();
  state->responseSent = state->dialogClosed = state->mutationStarted =
      state->finishQueued = false;
  m_document->pClass->postUnoCommand(m_document.get(),
                                     ".uno:ThesaurusDialog", nullptr, true);
}
void LibreOfficeWorker::cancelThesaurusDialog() {
  auto *state = m_thesaurusState;
  if (!state->windowId || !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray cancel =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(m_document.get(), state->windowId,
                                      cancel.constData());
}
void LibreOfficeWorker::finishThesaurusDialog(const QString &failure) {
  auto *state = m_thesaurusState;
  if (!state->ticket && !state->intent)
    return;
  const auto epoch = m_epoch;
  const auto ticket = state->ticket;
  const auto intent = state->intent;
  const auto generation = state->contextGeneration;
  const auto data = state->data;
  const bool mutationStarted = state->mutationStarted;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool historyUnchanged = state->undoBefore >= 0 &&
      state->redoBefore >= 0 && undoAfter == state->undoBefore &&
      redoAfter == state->redoBefore;
  const bool readComplete = ticket && failure.isEmpty() &&
      state->responseSent && state->dialogClosed && !data.isEmpty() &&
      historyUnchanged;
  const bool changed = intent && failure.isEmpty() && state->responseSent &&
      state->dialogClosed && mutationStarted && state->undoBefore >= 0 &&
      undoAfter == state->undoBefore + 1 && redoAfter == 0;
  const bool unchanged = intent && historyUnchanged && !mutationStarted;
  QString error = failure;
  if (!m_document && error.isEmpty())
    error = "Thesaurus context disappeared; unsaved state remains protected";
  else if (ticket && !readComplete && error.isEmpty())
    error = "LibreOffice did not confirm the Thesaurus dialog lifecycle";
  else if (intent && !changed && !unchanged && error.isEmpty())
    error = "LibreOffice did not confirm the Thesaurus replacement; unsaved state remains protected";
  else if (unchanged && error.isEmpty())
    error = "LibreOffice left the Thesaurus replacement unchanged";

  state->reset();
  if (ticket) {
    emit thesaurusDialogResult(epoch, ticket, generation,
                               readComplete ? data : QVariantMap(),
                               readComplete, !historyUnchanged, error);
  } else {
    if (unchanged)
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the Thesaurus replacement unchanged");
    emit thesaurusAlternativeResult(
        epoch, intent, generation, changed ? data : QVariantMap(), changed,
        unchanged, mutationStarted && !unchanged, error);
  }
}
void LibreOfficeWorker::requestDocumentProperties(
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit documentPropertiesResult(epoch, ticket, contextGeneration, {}, false,
                                  false, error);
  };
  if (!m_document || epoch != m_epoch || !ticket || !contextGeneration ||
      bookmarkNavigationConflictPending()) {
    reject("Document Properties is unavailable for this document context");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Document Properties could not establish native history state");
    return;
  }
  m_documentPropertiesTicket = ticket;
  m_documentPropertiesContextGeneration = contextGeneration;
  m_documentPropertiesUndoBefore = undoBefore;
  m_documentPropertiesRedoBefore = redoBefore;
  m_documentPropertiesMutationStarted = false;
  m_documentPropertiesDeadline->start(20000);
  beginDocumentPropertiesReadback();
}
void LibreOfficeWorker::updateDocumentProperties(
    const QVariantMap &expected, const QVariantMap &values,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent,
                       "Document Properties rejected before mutation");
    emit documentPropertiesUpdateResult(
        epoch, intent, contextGeneration, {}, false, true, false, error);
  };
  if (!m_document || epoch != m_epoch || !intent || !contextGeneration ||
      !validDocumentPropertiesUpdate(expected, values) ||
      bookmarkNavigationConflictPending()) {
    reject("Document Properties requires the current bounded document context");
    return;
  }
  char *raw =
      m_document->pClass->getCommandValues(m_document.get(), ".uno:ReadOnly");
  const auto access = initialReadOnly(
      QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object());
  free(raw);
  if (!access || *access) {
    reject("Document Properties requires a verified writable document");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Document Properties could not establish native history state");
    return;
  }

  m_documentPropertiesIntent = intent;
  m_documentPropertiesContextGeneration = contextGeneration;
  m_documentPropertiesUndoBefore = undoBefore;
  m_documentPropertiesRedoBefore = redoBefore;
  m_documentPropertiesExpected = expected;
  m_documentPropertiesValues = values;
  m_documentPropertiesMutationStarted = false;
  m_documentPropertiesReadingBack = false;
  m_documentPropertiesDeadline->start(20000);
  beginDocumentPropertiesReadback();
}
void LibreOfficeWorker::sendDocumentPropertiesResponse(const QList<QByteArray> &edits) {
  auto *document = m_document.get();
  const auto windowId = m_documentPropertiesWindowId;
  if (!document || !windowId)
    return;
  if (edits.isEmpty()) {
    m_documentPropertiesResponseSent = true;
    cancelDocumentPropertiesDialog();
    return;
  }
  for (const auto &action : edits) {
    lokSendDialogEvent(document, windowId, action.constData());
    if (m_document.get() != document || m_documentPropertiesWindowId != windowId ||
        m_documentPropertiesFinishQueued)
      return;
  }
  m_documentPropertiesMutationStarted = true;
  m_documentPropertiesResponseSent = true;
  const QByteArray accept =
      R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
  lokSendDialogEvent(document, windowId, accept.constData());
}
void LibreOfficeWorker::beginDocumentPropertiesReadback() {
  if ((!m_documentPropertiesTicket && !m_documentPropertiesIntent) ||
      !m_document)
    return;
  auto *doc = m_document.get();
  const auto view = doc->pClass->getView(doc);
  const auto before = kitPropertySnapshot(doc, view);
  if (before.isEmpty() || (m_documentPropertiesIntent &&
      before != m_documentPropertiesExpected)) {
    finishDocumentProperties("Document Properties snapshot unavailable or stale");
    return;
  }
  m_documentPropertiesData = before;
  if (m_documentPropertiesIntent) {
    const auto args = kitPropertyEdits(before, m_documentPropertiesValues);
    if (args.isEmpty()) {
      finishDocumentProperties("Document Properties cannot round-trip the proposed values");
      return;
    }
    const auto intent = m_documentPropertiesIntent;
    const auto epoch = m_epoch;
    m_documentPropertiesMutationStarted = true;
    // Single-writer unipoll only. This void command reports false even
    // after writing. Require the exact postcondition in the same view.
    doc->pClass->postUnoCommand(doc, ".uno:TransformDocumentStructure",
                                args.constData(), false);
    if (epoch != m_epoch || m_document.get() != doc || m_documentPropertiesIntent != intent)
      return;
    m_documentPropertiesReadingBack = true;
    m_documentPropertiesData = kitPropertySnapshot(doc, view);
    if (m_documentPropertiesData != m_documentPropertiesValues) {
      finishDocumentProperties("Document Properties write could not be verified");
      return;
    }
  }
  finishDocumentProperties();
}
void LibreOfficeWorker::cancelDocumentPropertiesDialog() {
  if (!m_documentPropertiesWindowId || !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray cancel =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(m_document.get(),
                                      m_documentPropertiesWindowId,
                                      cancel.constData());
}
void LibreOfficeWorker::finishDocumentProperties(const QString &failure) {
  if (!m_documentPropertiesTicket && !m_documentPropertiesIntent)
    return;
  const auto epoch = m_epoch;
  const auto ticket = m_documentPropertiesTicket;
  const auto intent = m_documentPropertiesIntent;
  const auto generation = m_documentPropertiesContextGeneration;
  const auto data = m_documentPropertiesData;
  const bool mutationStarted = m_documentPropertiesMutationStarted;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool historyUnchanged =
      m_documentPropertiesUndoBefore >= 0 &&
      m_documentPropertiesRedoBefore >= 0 &&
      undoAfter == m_documentPropertiesUndoBefore &&
      redoAfter == m_documentPropertiesRedoBefore;
  const bool snapshotComplete = m_document && validDocumentProperties(data);
  const bool updated = intent && mutationStarted && m_documentPropertiesReadingBack &&
      failure.isEmpty() && snapshotComplete && historyUnchanged &&
      data == m_documentPropertiesValues;
  const bool unchanged = intent && historyUnchanged &&
      (!mutationStarted || (failure.isEmpty() && snapshotComplete &&
        m_documentPropertiesReadingBack && data == m_documentPropertiesExpected));
  const bool readComplete = ticket && failure.isEmpty() && snapshotComplete &&
      historyUnchanged;
  QString error = failure;
  if (!m_document && error.isEmpty())
    error =
        "Document Properties context disappeared; unsaved state remains protected";
  else if (!historyUnchanged && error.isEmpty())
    error =
        "Document Properties changed native Undo/Redo history; unsaved state remains protected";
  else if (ticket && !readComplete && error.isEmpty())
    error =
        "LibreOffice did not confirm the Document Properties snapshot";
  else if (intent && !updated && !unchanged && error.isEmpty())
    error =
        "LibreOffice did not confirm Document Properties values; unsaved state remains protected";
  else if (unchanged && error.isEmpty())
    error = "LibreOffice left Document Properties unchanged";

  m_documentPropertiesDeadline->stop();
  m_documentPropertiesTicket = m_documentPropertiesIntent =
      m_documentPropertiesContextGeneration = 0;
  m_documentPropertiesUndoBefore = m_documentPropertiesRedoBefore = -1;
  m_documentPropertiesWindowId = 0;
  m_documentPropertiesData.clear();
  m_documentPropertiesExpected.clear();
  m_documentPropertiesValues.clear();
  m_documentPropertiesReadingBack = false;
  m_documentPropertiesMutationStarted =
      m_documentPropertiesResponseSent = m_documentPropertiesDialogClosed =
          m_documentPropertiesFinishQueued = false;

  if (ticket) {
    emit documentPropertiesResult(epoch, ticket, generation,
                                  readComplete ? data : QVariantMap(),
                                  readComplete, !historyUnchanged, error);
  } else {
    if (unchanged)
      emit editUnchanged(epoch, intent,
                         "LibreOffice left Document Properties unchanged");
    emit documentPropertiesUpdateResult(
        epoch, intent, generation,
        (updated || unchanged) ? data : QVariantMap(), updated, unchanged,
        mutationStarted && !unchanged, error);
  }
}
QString LibreOfficeWorker::paragraphIndentContextError(
    const QString &expectedText, int cursor, int anchor, quint64 epoch) const {
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !m_imageViewWritable || m_composing ||
      m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yCaretPosition))
    return "Paragraph indents require the current writable native text context";
  char *raw = document->pClass->getCommandValues(document, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object().value("success");
  free(raw);
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false")))
    return "Paragraph indents require a verified writable document";
  raw = document->pClass->getA11yFocusedParagraph(document);
  const auto context = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                           .object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const int selection = document->pClass->getSelectionType(document);
  const bool collapsed = selection == LOK_SELTYPE_NONE && startOk && endOk &&
      anchor == cursor && ((start == -1 && end == -1) ||
                           (start == cursor && end == cursor));
  if (!context.contains("content") ||
      context.value("content").toString() != expectedText ||
      document->pClass->getA11yCaretPosition(document) != cursor ||
      !collapsed)
    return "The native text selection changed before Paragraph indents";
  return {};
}

void LibreOfficeWorker::requestParagraphIndents(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit paragraphIndentsResult(epoch, ticket, contextGeneration, {}, false,
                                false, error);
  };
  if (!ticket || !contextGeneration || m_paragraphIndentState->ticket ||
      m_paragraphIndentState->intent || bookmarkNavigationConflictPending() ||
      !m_document ||
      !lokSupportsJsDialog(m_document.get())) {
    reject("Paragraph indents are unavailable for this document context");
    return;
  }
  if (const auto error = paragraphIndentContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Paragraph indents could not establish native history state");
    return;
  }
  auto *state = m_paragraphIndentState;
  state->ticket = ticket;
  state->contextGeneration = contextGeneration;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->paragraphBefore = paragraphSnapshot();
  state->cursorBefore = m_document->pClass->getA11yCaretPosition(m_document.get());
  state->selectionBefore = m_document->pClass->getSelectionType(m_document.get());
  state->phase = ParagraphIndentWorkerState::Phase::Prepare;
  state->deadline->start(20000);
  beginParagraphIndentDialog();
}

void LibreOfficeWorker::updateParagraphIndents(
    const QVariantMap &expected, const QVariantMap &target,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent, "Paragraph indents rejected before mutation");
    emit paragraphIndentsUpdateResult(epoch, intent, contextGeneration, {},
                                      false, true, false, error);
  };
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  if (!intent || !contextGeneration || m_paragraphIndentState->ticket ||
      m_paragraphIndentState->intent || !paragraphIndentDataValid(expected) ||
      paragraphIndentDialogActions(expected, target).isEmpty() ||
      bookmarkNavigationConflictPending()) {
    reject("Paragraph indents require current prepared values");
    return;
  }
  if (const auto error = paragraphIndentContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Paragraph indents could not establish native mutation state");
    return;
  }
  auto *state = m_paragraphIndentState;
  state->intent = intent;
  state->contextGeneration = contextGeneration;
  state->expected = expected;
  state->target = target;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->paragraphBefore = paragraphSnapshot();
  state->cursorBefore = m_document->pClass->getA11yCaretPosition(m_document.get());
  state->selectionBefore = m_document->pClass->getSelectionType(m_document.get());
  state->phase = ParagraphIndentWorkerState::Phase::Mutate;
  state->deadline->start(30000);
  beginParagraphIndentDialog();
}

void LibreOfficeWorker::beginParagraphIndentDialog() {
  auto *state = m_paragraphIndentState;
  if ((!state->ticket && !state->intent) || !m_document)
    return;
  state->windowId = 0;
  state->data.clear();
  state->actions.clear();
  state->actionIndex = 0;
  state->tabDeletionConfirmed = false;
  state->responseSent = state->dialogClosed = state->finishQueued = false;
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:ParagraphDialog", nullptr, true);
}

void LibreOfficeWorker::cancelParagraphIndentDialog() {
  auto *state = m_paragraphIndentState;
  if (!state->windowId || !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray cancel =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(m_document.get(), state->windowId,
                                      cancel.constData());
}

void LibreOfficeWorker::sendNextParagraphIndentAction() {
  auto *state = m_paragraphIndentState;
  if (!state->intent ||
      state->phase != ParagraphIndentWorkerState::Phase::Mutate ||
      !state->windowId || !m_document || state->responseSent ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const auto epoch = m_epoch;
  const auto intent = state->intent;
  const auto windowId = state->windowId;
  if (state->actionIndex < state->actions.size()) {
    const auto action = state->actions.at(state->actionIndex++);
    lokSendDialogEvent(m_document.get(), windowId,
                                        action.constData());
    QTimer::singleShot(250, this, [this, state, epoch, intent, windowId] {
      if (m_epoch == epoch && state->intent == intent &&
          state->windowId == windowId)
        sendNextParagraphIndentAction();
    });
    return;
  }
  // A Delete changes the native dialog's draft. Delay the document's OK
  // until that same window reports exactly the requested surviving positions.
  if (state->removesTabStop() && !state->tabDeletionConfirmed)
    return;
  state->mutationStarted = true;
  state->responseSent = true;
  const QByteArray accept =
      R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
  lokSendDialogEvent(m_document.get(), windowId,
                                      accept.constData());
}

void LibreOfficeWorker::finishParagraphIndents(const QString &failure) {
  auto *state = m_paragraphIndentState;
  if (!state->ticket && !state->intent)
    return;
  const auto epoch = m_epoch;
  const auto ticket = state->ticket;
  const auto intent = state->intent;
  const auto generation = state->contextGeneration;
  const auto data = state->data;
  const auto target = state->target;
  const bool mutationStarted = state->mutationStarted;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool historyUnchanged = m_document && state->undoBefore >= 0 &&
      state->redoBefore >= 0 && undoAfter == state->undoBefore &&
      redoAfter == state->redoBefore;
  const bool dialogComplete = m_document && state->responseSent &&
      state->dialogClosed && paragraphIndentDataValid(data);
  const bool readComplete = ticket && failure.isEmpty() && dialogComplete &&
      state->phase == ParagraphIndentWorkerState::Phase::Prepare &&
      historyUnchanged;
  const bool updated = intent && failure.isEmpty() && dialogComplete &&
      state->phase == ParagraphIndentWorkerState::Phase::Readback &&
      paragraphIndentValuesEqual(data, target, state->tabStopUpdate()) &&
      undoAfter == state->undoBefore + 1 && redoAfter == 0;
  const bool unchanged = intent && failure.isEmpty() && dialogComplete &&
      state->phase == ParagraphIndentWorkerState::Phase::Readback &&
      paragraphIndentValuesEqual(data, state->expected,
                                 state->tabStopUpdate()) &&
      historyUnchanged &&
      paragraphSnapshot() == state->paragraphBefore &&
      m_document->pClass->getA11yCaretPosition(m_document.get()) ==
          state->cursorBefore &&
      m_document->pClass->getSelectionType(m_document.get()) ==
          state->selectionBefore;
  QString error = failure;
  if (!m_document && error.isEmpty())
    error = "Paragraph indent context disappeared; unsaved state remains protected";
  else if (ticket && !readComplete && error.isEmpty())
    error = "LibreOffice did not confirm Paragraph indent values";
  else if (intent && !updated && !unchanged && error.isEmpty())
    error = "LibreOffice did not confirm Paragraph indent changes; unsaved state remains protected";
  else if (unchanged && error.isEmpty())
    error = "LibreOffice left Paragraph indents unchanged";
  state->reset();
  if (ticket) {
    emit paragraphIndentsResult(epoch, ticket, generation,
                                readComplete ? data : QVariantMap(),
                                readComplete, !historyUnchanged, error);
  } else {
    if (unchanged)
      emit editUnchanged(epoch, intent,
                         "LibreOffice left Paragraph indents unchanged");
    emit paragraphIndentsUpdateResult(
        epoch, intent, generation, updated ? data : QVariantMap(), updated,
        unchanged, mutationStarted && !unchanged, error);
  }
  refreshTextContext();
}
QString LibreOfficeWorker::tableLayoutContextError(
    const TableLayoutCellContext &cell, quint64 epoch) const {
  if (m_tableStack.size() != 1 || cell.generation != m_tableContextGeneration ||
      cell.row != m_tableRow || cell.column != m_tableColumn ||
      cell.rows != m_tableStack.constFirst().height() ||
      cell.columns != m_tableStack.constFirst().width() ||
      !m_tableCommandsEnabled.contains(".uno:SplitCell") || !m_imageViewWritable)
    return tr("Table Properties needs the current ordinary writable table cell");
  return insertionContextError(cell.paragraph, cell.cursor, epoch);
}

void LibreOfficeWorker::requestTableLayout(
    const TableLayoutCellContext &cell, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit tableLayoutResult(epoch, ticket, cell.generation, {}, false, false, error);
  };
  auto *state = m_tableLayoutState;
  if (!ticket || bookmarkNavigationConflictPending() || !m_document ||
      !lokSupportsJsDialog(m_document.get())) {
    reject(tr("Table Properties is unavailable for this document"));
    return;
  }
  if (const auto error = tableLayoutContextError(cell, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undo = historyCount(false);
  const int redo = historyCount(true);
  if (undo < 0 || redo < 0 || !state->transaction.prepare(epoch, cell.generation, ticket)) {
    reject(tr("Table Properties could not establish native history"));
    return;
  }
  state->cell = cell;
  state->undoBefore = undo;
  state->redoBefore = redo;
  state->deadline->start(20000);
  beginTableLayoutDialog();
}

void LibreOfficeWorker::updateTableLayout(
    const TableLayoutCellContext &cell, const TableLayoutSnapshot &expected,
    TableHorizontalAlignment alignment, int widthHundredths,
    int column, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent, tr("Table Properties rejected before editing"));
    emit tableLayoutUpdateResult(epoch, intent, cell.generation, {}, false, true,
                                 false, error);
  };
  auto *state = m_tableLayoutState;
  if (!intent || bookmarkNavigationConflictPending() || !m_document ||
      !lokSupportsJsDialog(m_document.get())) {
    reject(tr("Table Properties is unavailable for this document"));
    return;
  }
  if (const auto error = tableLayoutContextError(cell, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undo = historyCount(false);
  const int redo = historyCount(true);
  if (undo < 0 || redo < 0 || (column != -1 && cell.columns != 2) ||
      !state->transaction.change(epoch, cell.generation, intent, expected,
                                 alignment, widthHundredths, column)) {
    reject(tr("Table Properties requires current prepared geometry and observable history"));
    return;
  }
  state->cell = cell;
  state->original = expected;
  state->alignment = alignment;
  state->width = widthHundredths;
  state->column = column;
  state->undoBefore = undo;
  state->redoBefore = redo;
  state->deadline->start(30000);
  beginTableLayoutDialog();
}

void LibreOfficeWorker::beginTableLayoutDialog() {
  const auto *state = m_tableLayoutState;
  if (state->pending() && m_document)
    m_document->pClass->postUnoCommand(m_document.get(), ".uno:TableDialog",
                                        nullptr, true);
}

void LibreOfficeWorker::handleTableLayoutDialog(const QJsonObject &event,
                                                quint64 epoch) {
  auto &transaction = m_tableLayoutState->transaction;
  if (event.value("jsontype") != "dialog" || epoch != transaction.epoch())
    return;
  if (event.value("action") == "close") {
    const auto window = event.value("id").toVariant().toULongLong();
    if (window && window == transaction.window()) {
      if (transaction.close(epoch, window))
        scheduleTableLayoutStep(true);
      else
        scheduleTableLayoutStep(true, tr("LibreOffice closed the table dialog unexpectedly"));
    }
    return;
  }
  transaction.observeDraft(epoch, event);
  using OpenResult = TableLayoutTransaction::OpenResult;
  const auto opened = transaction.open(epoch, event);
  if (opened == OpenResult::Invalid)
    scheduleTableLayoutStep(false, tr("LibreOffice did not confirm the table or its geometry controls"));
  else if (opened != OpenResult::Ignored)
    scheduleTableLayoutStep(false);
}

void LibreOfficeWorker::scheduleTableLayoutStep(bool closed, const QString &error) {
  auto *state = m_tableLayoutState;
  if (!state->pending())
    return;
  if (!error.isEmpty())
    state->failure = error;
  if (state->phaseStepPending)
    return;
  state->phaseStepPending = true;
  const auto epoch = state->transaction.epoch();
  const auto ticket = state->transaction.ticket();
  const auto intent = state->transaction.intent();
  QTimer::singleShot(350, this, [this, state, epoch, ticket, intent, closed] {
    enqueue([this, state, epoch, ticket, intent, closed] {
      auto &transaction = state->transaction;
      if (!state->pending() || m_epoch != epoch ||
          transaction.ticket() != ticket || transaction.intent() != intent)
        return;
      state->phaseStepPending = false;
      if (!state->failure.isEmpty()) {
        const auto window = transaction.window();
        if (m_document && transaction.markResponseSent(
                epoch, window, m_tableContextGeneration, false))
          lokSendDialogEvent(m_document.get(), window,
              R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})");
        finishTableLayout(state->failure);
        return;
      }
      if (!closed) {
        sendNextTableLayoutAction();
        return;
      }
      using Phase = TableLayoutTransaction::Phase;
      if (transaction.phase() == Phase::ReadingBack && !transaction.window()) {
        beginTableLayoutDialog();
        return;
      }
      finishTableLayout();
    });
  });
}

void LibreOfficeWorker::sendNextTableLayoutAction() {
  auto *state = m_tableLayoutState;
  auto &transaction = state->transaction;
  if (!m_document || !state->cell)
    return;
  const auto epoch = transaction.epoch();
  const auto window = transaction.window();
  const auto generation = m_tableContextGeneration;
  const bool applying = transaction.phase() == TableLayoutTransaction::Phase::Applying;
  if (applying) {
    if (const auto error = tableLayoutContextError(*state->cell, epoch);
        !error.isEmpty()) {
      scheduleTableLayoutStep(false, error);
      return;
    }
    if (const auto action = transaction.nextAction(epoch, window, generation)) {
      lokSendDialogEvent(m_document.get(), window, action->constData());
      scheduleTableLayoutStep(false);
      return;
    }
  }
  if (!transaction.markResponseSent(epoch, window, generation, applying)) {
    scheduleTableLayoutStep(false, tr("Table Properties could not confirm the current dialog"));
    return;
  }
  const char *response = applying
      ? R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})"
      : R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(m_document.get(), window, response);
}

void LibreOfficeWorker::finishTableLayout(const QString &failure) {
  auto *state = m_tableLayoutState;
  auto &transaction = state->transaction;
  if (!state->pending() || !state->cell)
    return;
  const auto epoch = transaction.epoch();
  const auto ticket = transaction.ticket();
  const auto intent = transaction.intent();
  const auto generation = transaction.cellGeneration();
  const auto actual = transaction.observed();
  const int undo = m_document ? historyCount(false) : -1;
  const int redo = m_document ? historyCount(true) : -1;
  const bool same = tableLayoutContextError(*state->cell, epoch).isEmpty();
  const bool historyPreserved = undo >= 0 && redo >= 0 &&
      undo == state->undoBefore && redo == state->redoBefore;
  const bool prep = ticket && failure.isEmpty() && actual &&
      transaction.dialogClosed() && same && historyPreserved;
  using Outcome = TableLayoutUpdateOutcome;
  const auto outcome = intent && failure.isEmpty() && actual && state->original
      ? classifyTableLayoutUpdate(*state->original, *actual, state->alignment,
            state->width, state->undoBefore, state->redoBefore, undo, redo,
            same, transaction.dialogClosed(), state->column)
      : Outcome::Unconfirmed;
  const bool applied = outcome == Outcome::Applied;
  const bool unknown = outcome == Outcome::Unconfirmed &&
      (transaction.mutationStarted() || !historyPreserved);
  auto error = failure;
  if (error.isEmpty() && !prep && !applied)
    error = unknown || ticket ? tr("LibreOffice did not confirm Table Properties")
                              : tr("The table's layout was unchanged");
  state->reset();
  if (ticket)
    emit tableLayoutResult(epoch, ticket, generation,
                           prep ? actual->payload() : QVariantMap(), prep,
                           !historyPreserved, error);
  else {
    if (!applied && !unknown)
      emit editUnchanged(epoch, intent, error);
    emit tableLayoutUpdateResult(epoch, intent, generation,
        applied ? actual->payload() : QVariantMap(), applied,
        !applied && !unknown, applied || unknown, error);
  }
  refreshTextContext();
}

QString LibreOfficeWorker::pageColumnsContextError(
    const QString &expectedText, int cursor, int anchor, quint64 epoch) const {
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !m_imageViewWritable || m_composing ||
      m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yCaretPosition))
    return "Page columns require the current writable native text context";
  char *raw = document->pClass->getCommandValues(document, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object().value("success");
  free(raw);
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false")))
    return "Page columns require a verified writable document";
  raw = document->pClass->getA11yFocusedParagraph(document);
  const auto context = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                           .object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const int selection = document->pClass->getSelectionType(document);
  const bool collapsed = selection == LOK_SELTYPE_NONE && startOk && endOk &&
      anchor == cursor && ((start == -1 && end == -1) ||
                           (start == cursor && end == cursor));
  if (!context.contains("content") ||
      context.value("content").toString() != expectedText ||
      document->pClass->getA11yCaretPosition(document) != cursor ||
      !collapsed)
    return "The native text context changed before Page columns";
  return {};
}

void LibreOfficeWorker::requestPageColumns(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit pageColumnsResult(epoch, ticket, contextGeneration, {}, false, false,
                           error);
  };
  auto *state = m_pageColumnsState;
  if (!ticket || !contextGeneration || state->ticket || state->intent ||
      bookmarkNavigationConflictPending() || !m_document ||
      !lokSupportsJsDialog(m_document.get())) {
    reject("Page columns are unavailable for this document context");
    return;
  }
  if (const auto error = pageColumnsContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Page columns could not establish native history state");
    return;
  }
  state->ticket = ticket;
  state->contextGeneration = contextGeneration;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->paragraphBefore = paragraphSnapshot();
  state->cursorBefore = m_document->pClass->getA11yCaretPosition(m_document.get());
  state->selectionBefore = m_document->pClass->getSelectionType(m_document.get());
  state->phase = PageColumnsWorkerState::Phase::Prepare;
  state->deadline->start(20000);
  beginPageColumnsDialog();
}

void LibreOfficeWorker::updatePageColumns(
    const QVariantMap &expected, int count, const QString &expectedText,
    int cursor, int anchor, quint64 contextGeneration, quint64 epoch,
    quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent, "Page columns rejected before mutation");
    emit pageColumnsUpdateResult(epoch, intent, contextGeneration, {}, false,
                                 true, false, error);
  };
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  auto *state = m_pageColumnsState;
  if (!intent || !contextGeneration || state->ticket || state->intent ||
      !pageColumnsDataValid(expected) || count < 1 || count > 3 ||
      count == expected.value("count").toInt() ||
      pageColumnsDialogAction(count).isEmpty() ||
      bookmarkNavigationConflictPending()) {
    reject("Page columns require current prepared values");
    return;
  }
  if (const auto error = pageColumnsContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Page columns could not establish native mutation state");
    return;
  }
  state->intent = intent;
  state->contextGeneration = contextGeneration;
  state->expected = expected;
  state->target = expected;
  state->target.insert("count", count);
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->paragraphBefore = paragraphSnapshot();
  state->cursorBefore = m_document->pClass->getA11yCaretPosition(m_document.get());
  state->selectionBefore = m_document->pClass->getSelectionType(m_document.get());
  state->phase = PageColumnsWorkerState::Phase::Mutate;
  state->deadline->start(30000);
  beginPageColumnsDialog();
}

void LibreOfficeWorker::beginPageColumnsDialog() {
  auto *state = m_pageColumnsState;
  if ((!state->ticket && !state->intent) || !m_document)
    return;
  state->windowId = 0;
  state->data.clear();
  state->responseSent = state->dialogClosed = state->finishQueued = false;
  m_document->pClass->postUnoCommand(
      m_document.get(), ".uno:FormatColumns", nullptr, true);
}

void LibreOfficeWorker::cancelPageColumnsDialog() {
  auto *state = m_pageColumnsState;
  if (!state->windowId || !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray cancel =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(m_document.get(), state->windowId,
                                      cancel.constData());
}

void LibreOfficeWorker::finishPageColumns(const QString &failure) {
  auto *state = m_pageColumnsState;
  if (!state->ticket && !state->intent)
    return;
  const auto epoch = m_epoch;
  const auto ticket = state->ticket;
  const auto intent = state->intent;
  const auto generation = state->contextGeneration;
  const auto data = state->data;
  const auto target = state->target;
  const bool mutationStarted = state->mutationStarted;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool historyUnchanged = m_document && state->undoBefore >= 0 &&
      state->redoBefore >= 0 && undoAfter == state->undoBefore &&
      redoAfter == state->redoBefore;
  const bool dialogComplete = m_document && state->responseSent &&
      state->dialogClosed && pageColumnsDataValid(data);
  const bool readComplete = ticket && failure.isEmpty() && dialogComplete &&
      state->phase == PageColumnsWorkerState::Phase::Prepare &&
      historyUnchanged;
  const bool contextPreserved = m_document &&
      paragraphSnapshot() == state->paragraphBefore &&
      m_document->pClass->getA11yCaretPosition(m_document.get()) ==
          state->cursorBefore &&
      m_document->pClass->getSelectionType(m_document.get()) ==
          state->selectionBefore;
  const bool updated = intent && failure.isEmpty() && dialogComplete &&
      state->phase == PageColumnsWorkerState::Phase::Readback &&
      pageColumnsValuesEqual(data, target) &&
      undoAfter == state->undoBefore + 1 && redoAfter == 0 &&
      contextPreserved;
  const bool unchanged = intent && failure.isEmpty() && dialogComplete &&
      state->phase == PageColumnsWorkerState::Phase::Readback &&
      pageColumnsValuesEqual(data, state->expected) && historyUnchanged &&
      contextPreserved;
  QString error = failure;
  if (!m_document && error.isEmpty())
    error = "Page columns context disappeared; unsaved state remains protected";
  else if (ticket && !readComplete && error.isEmpty())
    error = "LibreOffice did not confirm Page column values";
  else if (intent && !updated && !unchanged && error.isEmpty())
    error = "LibreOffice did not confirm Page column changes; unsaved state remains protected";
  else if (unchanged && error.isEmpty())
    error = "LibreOffice left Page columns unchanged";
  state->reset();
  if (ticket) {
    emit pageColumnsResult(epoch, ticket, generation,
                           readComplete ? data : QVariantMap(), readComplete,
                           !historyUnchanged, error);
  } else {
    if (unchanged)
      emit editUnchanged(epoch, intent,
                         "LibreOffice left Page columns unchanged");
    emit pageColumnsUpdateResult(
        epoch, intent, generation, updated ? data : QVariantMap(), updated,
        unchanged, mutationStarted && !unchanged, error);
  }
  refreshTextContext();
}

QString LibreOfficeWorker::characterFormatContextError(
    const QString &expectedText, int cursor, int anchor, quint64 epoch) const {
  auto *document = m_document.get();
  if (!document || epoch != m_epoch || !m_imageViewWritable || m_composing ||
      m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yCaretPosition))
    return "Character format requires the current writable native text context";
  char *raw = document->pClass->getCommandValues(document, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object().value("success");
  free(raw);
  if (readOnly != QJsonValue(false) &&
      readOnly != QJsonValue(QStringLiteral("false")))
    return "Character format requires a verified writable document";
  raw = document->pClass->getA11yFocusedParagraph(document);
  const auto context = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                           .object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const int selection = document->pClass->getSelectionType(document);
  const bool collapsed = selection == LOK_SELTYPE_NONE && startOk && endOk &&
      anchor == cursor && ((start == -1 && end == -1) ||
                           (start == cursor && end == cursor));
  const bool selected = selection == LOK_SELTYPE_TEXT && startOk && endOk &&
      start == anchor && end == cursor && anchor != cursor;
  if (!context.contains("content") ||
      context.value("content").toString() != expectedText ||
      document->pClass->getA11yCaretPosition(document) != cursor ||
      (!collapsed && !selected))
    return "The native text selection changed before Character format";
  return {};
}

void LibreOfficeWorker::requestCharacterSelectionState(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit characterSelectionStateResult(epoch, ticket, contextGeneration, {},
                                       false, error);
  };
  auto *document = m_document.get();
  if (!ticket || !contextGeneration || !document || epoch != m_epoch ||
      m_composing || m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      expectedText.size() > 65536 || cursor < 0 || anchor < 0 ||
      cursor > expectedText.size() || anchor > expectedText.size() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getA11yCaretPosition) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getView) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, getWriterCharacterState) ||
      !document->pClass->getWriterCharacterState) {
    reject("Character selection state requires the current native text context");
    return;
  }
  const int view = document->pClass->getView(document);
  char *rawContext = document->pClass->getA11yFocusedParagraph(document);
  const auto contextBytes = QByteArray(rawContext ? rawContext : "");
  free(rawContext);
  const auto context = QJsonDocument::fromJson(contextBytes).object();
  bool startOk = false;
  bool endOk = false;
  const int start = context.value("start").toVariant().toInt(&startOk);
  const int end = context.value("end").toVariant().toInt(&endOk);
  const int selection = document->pClass->getSelectionType(document);
  const bool collapsed = selection == LOK_SELTYPE_NONE && startOk && endOk &&
      anchor == cursor && ((start == -1 && end == -1) ||
                           (start == cursor && end == cursor));
  const bool selected = selection == LOK_SELTYPE_TEXT && startOk && endOk &&
      start == anchor && end == cursor && anchor != cursor;
  if (view < 0 || !context.contains("content") ||
      context.value("content").toString() != expectedText ||
      document->pClass->getA11yCaretPosition(document) != cursor ||
      (!collapsed && !selected)) {
    reject("The native text selection changed before character state capture");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Character selection state could not establish native history");
    return;
  }
  char *raw = document->pClass->getWriterCharacterState(document);
  const auto bytes = QByteArray(raw ? raw : "");
  free(raw);
  QString error;
  const auto state = KitCharacterState::fromJson(bytes, view, &error);
  rawContext = document->pClass->getA11yFocusedParagraph(document);
  const auto afterContext = QByteArray(rawContext ? rawContext : "");
  free(rawContext);
  const bool stable = m_document.get() == document && m_epoch == epoch &&
      document->pClass->getView(document) == view &&
      document->pClass->getA11yCaretPosition(document) == cursor &&
      document->pClass->getSelectionType(document) == selection &&
      afterContext == contextBytes && historyCount(false) == undoBefore &&
      historyCount(true) == redoBefore;
  if (!state || !stable) {
    reject(state ? "The native text selection changed during character state capture"
                 : error);
    return;
  }
  emit characterSelectionStateResult(epoch, ticket, contextGeneration,
                                     state->payload(), true, {});
}

void LibreOfficeWorker::requestCharacterFormat(
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 ticket) {
  const auto reject = [&](const QString &error) {
    emit characterFormatResult(epoch, ticket, contextGeneration, {}, false,
                               false, error);
  };
  auto *state = m_characterFormatState;
#ifdef LM_STOCK_LOK26
  if (!ticket || !contextGeneration || state->ticket || state->intent ||
      bookmarkNavigationConflictPending() || !m_document) {
    reject("Character format is unavailable for this document context");
    return;
  }
  if (const auto error = characterFormatContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  const auto paragraphBefore = paragraphSnapshot();
  const int selectionBefore =
      m_document->pClass->getSelectionType(m_document.get());
  auto *const documentBefore = m_document.get();
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Character format could not establish native history state");
    return;
  }
  QString error;
  const auto data = writerCharacterBasicData(documentBefore, &error);
  const bool stable = data && m_document.get() == documentBefore &&
      m_epoch == epoch && paragraphSnapshot() == paragraphBefore &&
      documentBefore->pClass->getA11yCaretPosition(documentBefore) == cursor &&
      documentBefore->pClass->getSelectionType(documentBefore) ==
          selectionBefore &&
      historyCount(false) == undoBefore && historyCount(true) == redoBefore;
  emit characterFormatResult(
      epoch, ticket, contextGeneration, stable ? *data : QVariantMap(), stable,
      historyCount(false) != undoBefore || historyCount(true) != redoBefore,
      stable ? QString() :
          (error.isEmpty()
               ? QStringLiteral(
                     "The native context changed during Character format preparation")
               : error));
  return;
#else
  if (!ticket || !contextGeneration || state->ticket || state->intent ||
      bookmarkNavigationConflictPending() || !m_document ||
      !lokSupportsJsDialog(m_document.get())) {
    reject("Character format is unavailable for this document context");
    return;
  }
  if (const auto error = characterFormatContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Character format could not establish native history state");
    return;
  }
  state->ticket = ticket;
  state->contextGeneration = contextGeneration;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->paragraphBefore = paragraphSnapshot();
  state->cursorBefore =
      m_document->pClass->getA11yCaretPosition(m_document.get());
  state->selectionBefore =
      m_document->pClass->getSelectionType(m_document.get());
  state->phase = CharacterFormatWorkerState::Phase::Prepare;
  state->deadline->start(25000);
  beginCharacterFormatDialog();
#endif
}

void LibreOfficeWorker::updateCharacterFormat(
    const QVariantMap &expected, const QVariantMap &target,
    const QString &expectedText, int cursor, int anchor,
    quint64 contextGeneration, quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &error) {
    emit editUnchanged(epoch, intent,
                       "Character format rejected before mutation");
    emit characterFormatUpdateResult(epoch, intent, contextGeneration, {},
                                     false, true, false, error);
  };
#ifdef LM_STOCK_LOK26
  auto *document = m_document.get();
  if (!intent || !contextGeneration || !document ||
      m_characterFormatState->ticket || m_characterFormatState->intent ||
      !characterFormatBasicDataValid(expected) ||
      !characterFormatBasicDataValid(target) ||
      !characterFormatBasicCataloguesEqual(expected, target) ||
      characterFormatBasicValuesEqual(expected, target) ||
      bookmarkNavigationConflictPending() ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(document, applyWriterCharacterFormat) ||
      !document->pClass->applyWriterCharacterFormat) {
    reject("Character format requires current typed Engine values");
    return;
  }
  if (const auto error = characterFormatContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const auto paragraphBefore = paragraphSnapshot();
  const int selectionBefore = document->pClass->getSelectionType(document);
  QString error;
  const auto current = writerCharacterBasicData(document, &error);
  if (!current || !characterFormatBasicValuesEqual(*current, expected) ||
      !characterFormatBasicCataloguesEqual(*current, expected) ||
      paragraphSnapshot() != paragraphBefore ||
      document->pClass->getA11yCaretPosition(document) != cursor ||
      document->pClass->getSelectionType(document) != selectionBefore) {
    reject(error.isEmpty()
               ? QStringLiteral(
                     "The native Character values changed before mutation")
               : error);
    return;
  }

  QByteArray fontName;
  const bool nameChanged =
      expected.value(QStringLiteral("fontName")) !=
      target.value(QStringLiteral("fontName"));
  if (nameChanged) {
    if (target.value(QStringLiteral("fontNameIndex")).toInt() < 0) {
      reject("Character font family requires an exact native catalogue row");
      return;
    }
    fontName = target.value(QStringLiteral("fontName")).toString().toUtf8();
  }
  int heightTwips = 0;
  const bool sizeChanged =
      expected.value(QStringLiteral("fontSize")) !=
      target.value(QStringLiteral("fontSize"));
  if (sizeChanged) {
    const auto parsed = character_transaction_detail::pointTwips(
        target.value(QStringLiteral("fontSize")).toString());
    if (!parsed) {
      reject("Character font size requires a valid point value");
      return;
    }
    heightTwips = *parsed;
  }
  int bold = -1;
  int italic = -1;
  const bool styleChanged =
      expected.value(QStringLiteral("fontStyle")) !=
      target.value(QStringLiteral("fontStyle"));
  if (styleChanged) {
    const int style = target.value(QStringLiteral("fontStyleIndex")).toInt();
    if (style < 0 || style > 3) {
      reject("Character font style requires one exact supported style");
      return;
    }
    bold = style & 1 ? 1 : 0;
    italic = style & 2 ? 1 : 0;
  }
  if (!nameChanged && !sizeChanged && !styleChanged) {
    reject("Character format values are unchanged");
    return;
  }

  char *raw = document->pClass->applyWriterCharacterFormat(
      document, nameChanged ? fontName.constData() : nullptr, heightTwips,
      bold, italic);
  const QByteArray receiptBytes(raw ? raw : "");
  free(raw);
  const auto receipt = parseKitCharacterTransactionReceipt(
      receiptBytes, document->pClass->getView(document), &error);
  const bool documentStable = m_document.get() == document &&
      m_epoch == epoch && paragraphSnapshot() == paragraphBefore &&
      document->pClass->getA11yCaretPosition(document) == cursor &&
      document->pClass->getSelectionType(document) == selectionBefore;
  bool updated = false;
  bool unchanged = false;
  bool mutationStarted = true;
  QVariantMap readback;
  if (receipt) {
    if (receipt->status == KitCharacterTransactionStatus::Applied &&
        receipt->readback) {
      readback = kitCharacterBasicData(
          *receipt->readback,
          target.value(QStringLiteral("fontNames")).toStringList(), &error);
      updated = documentStable && characterFormatBasicValuesEqual(readback, target) &&
          characterFormatBasicCataloguesEqual(readback, target) &&
          receipt->undoAfter == receipt->undoBefore + 1 &&
          receipt->redoAfter == 0;
    } else if (receipt->status == KitCharacterTransactionStatus::ReadOnly) {
      mutationStarted = false;
      unchanged = documentStable;
      if (error.isEmpty())
        error = QStringLiteral("Writer became read-only before Character format");
    } else if (receipt->status == KitCharacterTransactionStatus::Unchanged) {
      mutationStarted = false;
      const auto after = writerCharacterBasicData(document, &error);
      unchanged = documentStable && after &&
          characterFormatBasicValuesEqual(*after, target);
      if (error.isEmpty())
        error = QStringLiteral("LibreOffice left Character format unchanged");
    } else {
      mutationStarted = receipt->undoAfter != receipt->undoBefore ||
                        receipt->redoAfter != receipt->redoBefore ||
                        receipt->nativeStatus == QStringLiteral("context-changed") ||
                        receipt->nativeStatus == QStringLiteral("readback-mismatch");
      if (error.isEmpty())
        error = QStringLiteral("LibreOffice rejected Character format: %1")
                    .arg(receipt->nativeStatus);
    }
  }
  if (!updated && !unchanged && error.isEmpty())
    error = QStringLiteral(
        "LibreOffice did not confirm Character format; unsaved state remains protected");
  if (!updated && !mutationStarted)
    emit editUnchanged(epoch, intent,
                       "Writer rejected Character format before mutation");
  emit characterFormatUpdateResult(
      epoch, intent, contextGeneration, updated ? readback : QVariantMap(),
      updated, unchanged, mutationStarted, error);
  refreshTextContext();
  return;
#else
  if (!lokSupportsJsDialog(m_document.get())) {
    reject(tr("This runtime does not support native dialog events."));
    return;
  }
  auto *state = m_characterFormatState;
  if (!intent || !contextGeneration || state->ticket || state->intent ||
      !characterFormatDataValid(expected) ||
      !characterFormatDataValid(target) ||
      !characterFormatCataloguesEqual(expected, target) ||
      characterFormatValuesEqual(expected, target) ||
      characterFormatDialogActions(expected, target).isEmpty() ||
      bookmarkNavigationConflictPending()) {
    reject("Character format requires current prepared values");
    return;
  }
  if (const auto error = characterFormatContextError(
          expectedText, cursor, anchor, epoch); !error.isEmpty()) {
    reject(error);
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Character format could not establish native mutation state");
    return;
  }
  state->intent = intent;
  state->contextGeneration = contextGeneration;
  state->expected = expected;
  state->target = target;
  state->undoBefore = undoBefore;
  state->redoBefore = redoBefore;
  state->paragraphBefore = paragraphSnapshot();
  state->cursorBefore =
      m_document->pClass->getA11yCaretPosition(m_document.get());
  state->selectionBefore =
      m_document->pClass->getSelectionType(m_document.get());
  state->phase = CharacterFormatWorkerState::Phase::Mutate;
  state->deadline->start(30000);
  beginCharacterFormatDialog();
#endif
}

void LibreOfficeWorker::beginCharacterFormatDialog() {
  auto *state = m_characterFormatState;
  if ((!state->ticket && !state->intent) || !m_document)
    return;
  state->windowId = 0;
  state->data.clear();
  state->actions.clear();
  state->actionIndex = 0;
  state->responseSent = state->dialogClosed = state->finishQueued = false;
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:FontDialog",
                                     nullptr, true);
}

void LibreOfficeWorker::cancelCharacterFormatDialog() {
  auto *state = m_characterFormatState;
  if (!state->windowId || !m_document ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const QByteArray cancel =
      R"({"id":"cancel","type":"responsebutton","cmd":"click","data":"0"})";
  lokSendDialogEvent(m_document.get(), state->windowId,
                                      cancel.constData());
}

void LibreOfficeWorker::sendNextCharacterFormatAction() {
  auto *state = m_characterFormatState;
  if (!state->intent || state->phase != CharacterFormatWorkerState::Phase::Mutate ||
      !state->windowId || !m_document || state->responseSent ||
      !lokSupportsJsDialog(m_document.get()))
    return;
  const auto epoch = m_epoch;
  const auto intent = state->intent;
  const auto windowId = state->windowId;
  if (state->actionIndex < state->actions.size()) {
    const auto action = state->actions.at(state->actionIndex++);
    lokSendDialogEvent(m_document.get(), windowId,
                                        action.constData());
    QTimer::singleShot(250, this, [this, state, epoch, intent, windowId] {
      if (m_epoch == epoch && state->intent == intent &&
          state->windowId == windowId)
        sendNextCharacterFormatAction();
    });
    return;
  }
  state->mutationStarted = true;
  state->responseSent = true;
  const QByteArray accept =
      R"({"id":"ok","type":"responsebutton","cmd":"click","data":"1"})";
  lokSendDialogEvent(m_document.get(), windowId,
                                      accept.constData());
}

void LibreOfficeWorker::finishCharacterFormat(const QString &failure) {
  auto *state = m_characterFormatState;
  if (!state->ticket && !state->intent)
    return;
  const auto epoch = m_epoch;
  const auto ticket = state->ticket;
  const auto intent = state->intent;
  const auto generation = state->contextGeneration;
  const auto data = state->data;
  const auto target = state->target;
  const bool mutationStarted = state->mutationStarted;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool historyUnchanged = m_document && state->undoBefore >= 0 &&
      state->redoBefore >= 0 && undoAfter == state->undoBefore &&
      redoAfter == state->redoBefore;
  const bool dialogComplete = m_document && state->responseSent &&
      state->dialogClosed && characterFormatDataValid(data);
  const bool readComplete = ticket && failure.isEmpty() && dialogComplete &&
      state->phase == CharacterFormatWorkerState::Phase::Prepare &&
      historyUnchanged;
  const bool updated = intent && failure.isEmpty() && dialogComplete &&
      state->phase == CharacterFormatWorkerState::Phase::Readback &&
      characterFormatValuesEqual(data, target) &&
      undoAfter == state->undoBefore + 1 && redoAfter == 0;
  const bool unchanged = intent && failure.isEmpty() && dialogComplete &&
      state->phase == CharacterFormatWorkerState::Phase::Readback &&
      characterFormatValuesEqual(data, state->expected) && historyUnchanged &&
      paragraphSnapshot() == state->paragraphBefore &&
      m_document->pClass->getA11yCaretPosition(m_document.get()) ==
          state->cursorBefore &&
      m_document->pClass->getSelectionType(m_document.get()) ==
          state->selectionBefore;
  QString error = failure;
  if (!m_document && error.isEmpty())
    error = "Character format context disappeared; unsaved state remains protected";
  else if (ticket && !readComplete && error.isEmpty())
    error = "LibreOffice did not confirm Character format values";
  else if (intent && !updated && !unchanged && error.isEmpty())
    error = "LibreOffice did not confirm Character format changes; unsaved state remains protected";
  else if (unchanged && error.isEmpty())
    error = "LibreOffice left Character format unchanged";
  state->reset();
  if (ticket) {
    emit characterFormatResult(epoch, ticket, generation,
                               readComplete ? data : QVariantMap(),
                               readComplete, !historyUnchanged, error);
  } else {
    if (unchanged)
      emit editUnchanged(epoch, intent,
                         "LibreOffice left Character format unchanged");
    emit characterFormatUpdateResult(
        epoch, intent, generation, updated ? data : QVariantMap(), updated,
        unchanged, mutationStarted && !unchanged, error);
  }
  refreshTextContext();
}
void LibreOfficeWorker::selectTable(const QString &uno, const QString &expected, int cursor,
                                    int row, int column, int rows, int columns,
                                    quint64 contextGeneration, quint64 epoch,
                                    quint64 ticket) {
  const auto reject = [&](const QString &reason) {
    emit tableSelectionResult(epoch, ticket, false, reason);
  };
  auto *d = m_document.get();
  if (!isTableSelectionCommand(uno) || !d || epoch != m_epoch || !ticket || m_tableSelectionTicket ||
      m_tableDistributeRowsState->pending() ||
      m_composing || m_nonTextContext || m_contextNeedsParagraph ||
      !m_graphicSelectionKnown || m_graphicSelectionActive ||
      !contextGeneration || contextGeneration != m_tableContextGeneration ||
      m_tableStack.size() != 1 || row != m_tableRow || column != m_tableColumn ||
      rows != m_tableStack.constFirst().height() ||
      columns != m_tableStack.constFirst().width() ||
      row < 0 || column < 0 || rows < 1 || columns < 1 ||
      row >= rows || column >= columns || expected.size() > 65536 ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType) ||
      d->pClass->getSelectionType(d) != LOK_SELTYPE_NONE ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yFocusedParagraph) ||
      !LIBREOFFICEKIT_DOCUMENT_HAS(d, getA11yCaretPosition)) {
    reject("Table selection requires the current single-level cell context");
    return;
  }
  char *raw = d->pClass->getA11yFocusedParagraph(d);
  const auto paragraph = QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object();
  free(raw);
  bool startOk = false, endOk = false;
  const int start = paragraph.value("start").toVariant().toInt(&startOk);
  const int end = paragraph.value("end").toVariant().toInt(&endOk);
  const bool collapsed = startOk && endOk &&
      ((start == -1 && end == -1) || (start == cursor && end == cursor));
  if (!paragraph.contains("content") || paragraph.value("content").toString() != expected ||
      cursor < 0 || cursor > expected.size() ||
      d->pClass->getA11yCaretPosition(d) != cursor || !collapsed) {
    reject("The table cell changed before selection; choose the action again");
    return;
  }
  m_tableSelectionTicket = ticket; m_tableSelectionCommand = uno;
  m_tableSelectionReceipt = false;
  m_tableSelectionDeadline->start(10000);
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::insertTable(int rows, int columns, const QString &expected,
                                   int cursor, quint64 epoch, quint64 intent,
                                   bool heading, bool dontSplit) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent, "Table request rejected before mutation");
    emit tableInsertionRejected(epoch, reason);
  };
  // Public v1 limits bound native work and never take the zero/missing-argument
  // dialog path. The native handler deletes selected text, so recheck below.
  if (rows < 1 || rows > 32 || columns < 1 || columns > 32 || rows * columns > 256) {
    reject("Use 1–32 rows/columns and at most 256 cells"); return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch); !error.isEmpty()) {
    reject(error); return;
  }
  // Writer 25.8.3.2 swriter.sdi uses SfxUInt16Item for dimensions and
  // SfxInt32Item Flags. itabenum.hxx fixes DefaultBorder=0x01,
  // Headline=0x02 and SplitLayout=0x08. The direct handler owns exactly one
  // repeated heading row; arbitrary repeat counts are not exposed here.
  const int flags = 0x01 | (heading ? 0x02 : 0) | (dontSplit ? 0 : 0x08);
  const auto args = QJsonDocument(QJsonObject{
      {"Columns", QJsonObject{{"type", "unsigned short"}, {"value", columns}}},
      {"Rows", QJsonObject{{"type", "unsigned short"}, {"value", rows}}},
      {"Flags", QJsonObject{{"type", "long"}, {"value", flags}}}}).toJson(QJsonDocument::Compact);
  m_document->pClass->postUnoCommand(m_document.get(), ".uno:InsertTable", args.constData(), true);
  // Native Void success=false is NOT proof of failure or an unchanged document.
  // Existing ModifiedStatus and save/edit-generation protections remain authoritative.
}
void LibreOfficeWorker::insertImage(const QString &path, const QString &expected,
                                   int cursor, quint64 epoch, quint64 intent) {
  auto *d = m_document.get();
  const auto reject = [&](const QString &reason) {
    // This is positive proof of rejection before postUnoCommand, not a guess
    // based on a possibly false native command result after mutation.
    emit editUnchanged(epoch, intent, "Image request rejected before mutation");
    emit imageInsertionRejected(epoch, reason);
  };
  if (const auto error = insertionContextError(expected, cursor, epoch); !error.isEmpty()) {
    reject(error); return;
  }
  if (m_insertGraphicSnapshot || m_imageReplacementIntent) {
    reject(QString::fromLatin1(embeddedImagePending));
    return;
  }
  const auto format = embeddedImageFormat(QFileInfo(path).suffix());
  const auto bytes = readEmbeddedImage(path, format);
  if (bytes.isEmpty()) {
    reject(QString::fromLatin1(invalidEmbeddedImage));
    return;
  }
  const auto suffix = QStringLiteral(".") + QString::fromLatin1(format);
  auto snapshot = std::make_unique<QTemporaryFile>(
      QDir(m_config.profile).filePath(QStringLiteral("insert-image-XXXXXX") + suffix));
  if (!snapshot->open() || snapshot->write(bytes) != bytes.size() ||
      !snapshot->flush()) {
    reject(QString::fromLatin1(embeddedImageSnapshotFailed));
    return;
  }
  snapshot->close();
  // Keep the verified bytes until the matching native result or document
  // destruction. A second InsertGraphic cannot overtake this request.
  m_insertGraphicSnapshot = std::move(snapshot);
  // Official 25.8.3.2 InsertGraphic SDI and Writer handler; no native picker,
  // AsLink=false embeds the image. A native result is still not a Save ack.
  const auto args = QJsonDocument(QJsonObject{
      {"FileName", QJsonObject{{"type", "string"}, {"value", QUrl::fromLocalFile(m_insertGraphicSnapshot->fileName()).toString(QUrl::FullyEncoded)}}},
      {"AsLink", QJsonObject{{"type", "boolean"}, {"value", false}}}}).toJson(QJsonDocument::Compact);
  d->pClass->postUnoCommand(d, ".uno:InsertGraphic", args.constData(), true);
}
void LibreOfficeWorker::replaceImage(const QString &path,
                                     const QString &graphicId,
                                     quint64 graphicGeneration,
                                     quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Image replacement rejected before mutation");
    emit imageReplacementResult(epoch, intent, graphicGeneration, graphicId,
                                false, reason);
  };
  auto *document = m_document.get();
  if (!document || !intent || epoch != m_epoch || graphicId.isEmpty() ||
      graphicId != m_writerGraphicId || !graphicGeneration ||
      graphicGeneration != m_graphicGeneration || !m_graphicSelectionKnown ||
      !m_graphicSelectionActive || m_composing || m_imageReplacementIntent ||
      m_imageAnchorIntent || m_insertGraphicSnapshot) {
    reject("The selected image changed or image replacement is unavailable");
    return;
  }
  char *raw = document->pClass->getCommandValues(document, ".uno:ReadOnly");
  const auto readOnly = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                            .object()
                            .value("success");
  free(raw);
  if ((readOnly != QJsonValue(false) &&
       readOnly != QJsonValue(QStringLiteral("false"))) ||
      !m_imageViewWritable || m_documentReadOnly) {
    reject("Image replacement requires a verified writable document");
    return;
  }
  const auto format = embeddedImageFormat(QFileInfo(path).suffix());
  const auto bytes = readEmbeddedImage(path, format);
  if (bytes.isEmpty()) {
    reject(QString::fromLatin1(invalidEmbeddedImage));
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Image replacement could not establish native history state");
    return;
  }
  auto snapshot = std::make_unique<QTemporaryFile>(
      QDir(m_config.profile).filePath(
          QStringLiteral("replace-image-XXXXXX.") + QString::fromLatin1(format)));
  if (!snapshot->open() || snapshot->write(bytes) != bytes.size() ||
      !snapshot->flush()) {
    reject(QString::fromLatin1(embeddedImageSnapshotFailed));
    return;
  }
  snapshot->close();
  m_imageReplacementId = graphicId;
  m_imageReplacementIntent = intent;
  m_imageReplacementGeneration = graphicGeneration;
  m_imageReplacementEpoch = epoch;
  m_imageReplacementUndoBefore = undoBefore;
  m_imageReplacementRedoBefore = redoBefore;
  m_imageReplacementParagraphBefore = paragraphSnapshot();
  m_imageReplacementCaretBefore =
      document->pClass->getA11yCaretPosition(document);
  m_imageReplacementSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(document, getSelectionType)
          ? document->pClass->getSelectionType(document)
          : -1;
  m_imageReplacementReceipt = false;
  m_insertGraphicSnapshot = std::move(snapshot);
  m_imageReplacementDeadline->start(15000);
  const auto arguments = QJsonDocument(QJsonObject{
      {"FileName", QJsonObject{{"type", "string"},
                                {"value", QUrl::fromLocalFile(
                                              m_insertGraphicSnapshot->fileName())
                                              .toString(QUrl::FullyEncoded)}}},
      {"AsLink", QJsonObject{{"type", "boolean"}, {"value", false}}}})
                             .toJson(QJsonDocument::Compact);
  document->pClass->postUnoCommand(document, ".uno:InsertGraphic",
                                    arguments.constData(), true);
}
void LibreOfficeWorker::finishImageReplacement(const QString &failure) {
  if (!m_imageReplacementIntent)
    return;
  const auto epoch = m_imageReplacementEpoch;
  const auto intent = m_imageReplacementIntent;
  const auto generation = m_imageReplacementGeneration;
  const auto id = m_imageReplacementId;
  QString error = failure;
  const int undoAfter = m_document ? historyCount(false) : -1;
  const int redoAfter = m_document ? historyCount(true) : -1;
  const bool replaced = m_document && epoch == m_epoch &&
      m_imageReplacementReceipt && m_imageReplacementUndoBefore >= 0 &&
      undoAfter == m_imageReplacementUndoBefore + 1 && redoAfter == 0;
  if (replaced) {
    error.clear();
  } else if (!m_document && error.isEmpty()) {
    error =
        "Image-replacement document context disappeared; unsaved state remains protected";
  } else if (m_document && epoch == m_epoch) {
    const bool unchanged = undoAfter == m_imageReplacementUndoBefore &&
        redoAfter == m_imageReplacementRedoBefore &&
        paragraphSnapshot() == m_imageReplacementParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_imageReplacementCaretBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_imageReplacementSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the selected image unchanged");
      if (error.isEmpty())
        error = "LibreOffice did not replace the selected image";
    } else if (error.isEmpty()) {
      error =
          "LibreOffice did not confirm image replacement; unsaved state remains protected";
    }
  }
  m_imageReplacementDeadline->stop();
  m_imageReplacementId.clear();
  m_imageReplacementIntent = m_imageReplacementGeneration =
      m_imageReplacementEpoch = 0;
  m_imageReplacementUndoBefore = m_imageReplacementRedoBefore =
      m_imageReplacementCaretBefore = m_imageReplacementSelectionBefore = -1;
  m_imageReplacementParagraphBefore.clear();
  m_imageReplacementReceipt = false;
  emit imageReplacementResult(epoch, intent, generation, id, replaced, error);
  refreshTextContext();
}
void LibreOfficeWorker::insertDocument(
    const QString &path, const QString &sourceName,
    const QByteArray &expectedSha256, const QString &expected, int cursor,
    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &errorCode) {
    emit editUnchanged(epoch, intent,
                       "Document insertion rejected before mutation");
    emit documentInsertionResult(epoch, intent, sourceName, false, errorCode);
  };
  if (!intent || m_insertDocumentIntent) {
    reject("unavailable");
    return;
  }
  if (const auto error = insertionContextError(expected, cursor, epoch);
      !error.isEmpty()) {
    reject("stale-context");
    return;
  }
  QFile source(path);
  const QFileInfo info(source);
  if (!info.isAbsolute() || !info.isFile() || !info.isReadable() ||
      info.suffix().compare("odt", Qt::CaseInsensitive) ||
      info.size() < 1 || info.size() > 32 * 1024 * 1024 ||
      !source.open(QIODevice::ReadOnly)) {
    reject("invalid-source");
    return;
  }
  const QByteArray bytes = source.readAll();
  source.close();
  if (bytes.size() != info.size() || expectedSha256.size() != 32 ||
      QCryptographicHash::hash(bytes, QCryptographicHash::Sha256) !=
          expectedSha256) {
    reject("source-changed");
    return;
  }
  const auto little16 = [&](qsizetype offset) -> int {
    return offset + 1 < bytes.size()
        ? int(quint8(bytes.at(offset))) |
              (int(quint8(bytes.at(offset + 1))) << 8)
        : -1;
  };
  const int nameLength = little16(26);
  const int extraLength = little16(28);
  const int method = little16(8);
  const qsizetype payload = 30 + nameLength + extraLength;
  constexpr char Mime[] = "application/vnd.oasis.opendocument.text";
  if (bytes.size() < 30 || bytes.left(4) != QByteArray("PK\x03\x04", 4) ||
      method != 0 || nameLength != 8 || extraLength < 0 ||
      bytes.mid(30, nameLength) != "mimetype" || payload < 30 ||
      bytes.mid(payload, int(sizeof(Mime) - 1)) !=
          QByteArray(Mime, int(sizeof(Mime) - 1))) {
    reject("invalid-source");
    return;
  }
  // Writer 25.8.3.2 InsertMedium clears Undo when the number of page styles
  // with active headers or footers changes. Detect incompatible sources
  // before the native command can change the live document or its history.
  switch (inspectOdtForInsertion(bytes)) {
  case OdtImportSafety::PageHeaderOrFooter:
    reject("source-page-header-footer");
    return;
  case OdtImportSafety::Unverified:
    reject("source-package-unverified");
    return;
  case OdtImportSafety::Safe:
    break;
  }
  auto snapshot = std::make_unique<QTemporaryFile>(
      QDir(m_config.profile).filePath("insert-document-XXXXXX.odt"));
  if (!snapshot->open() || snapshot->write(bytes) != bytes.size() ||
      !snapshot->flush()) {
    reject("snapshot-failed");
    return;
  }
  snapshot->close();
  auto *document = m_document.get();
  m_insertDocumentSourceName = sourceName;
  m_insertDocumentIntent = intent;
  m_insertDocumentUndoBefore = historyCount(false);
  m_insertDocumentRedoBefore = historyCount(true);
  m_insertDocumentParagraphBefore = paragraphSnapshot();
  m_insertDocumentCursorBefore =
      document->pClass->getA11yCaretPosition(document);
  m_insertDocumentSelectionBefore =
      document->pClass->getSelectionType(document);
  m_insertDocumentFinishQueued = false;
  m_insertDocumentSnapshot = std::move(snapshot);
  m_insertDocumentDeadline->start(20000);
  invalidateTableTextContext();
  const auto arguments = QJsonDocument(QJsonObject{
      {"Name", QJsonObject{
                   {"type", "string"},
                   {"value", QUrl::fromLocalFile(
                                 m_insertDocumentSnapshot->fileName())
                                 .toString(QUrl::FullyEncoded)}}}})
                             .toJson(QJsonDocument::Compact);
  document->pClass->postUnoCommand(document, ".uno:InsertDoc",
                                   arguments.constData(), true);
}
void LibreOfficeWorker::finishDocumentInsertion(const QString &failure) {
  if (!m_insertDocumentIntent)
    return;
  const auto epoch = m_epoch;
  const auto intent = m_insertDocumentIntent;
  const auto sourceName = m_insertDocumentSourceName;
  QString errorCode = failure;
  const int undoAfter = historyCount(false);
  const int redoAfter = historyCount(true);
  const bool inserted = m_document && m_insertDocumentUndoBefore >= 0 &&
      undoAfter == m_insertDocumentUndoBefore + 1 && redoAfter == 0;
  if (inserted) {
    errorCode.clear();
  } else if (!m_document) {
    if (errorCode.isEmpty())
      errorCode = "document-lost";
  } else {
    const bool unchanged = undoAfter == m_insertDocumentUndoBefore &&
        redoAfter == m_insertDocumentRedoBefore &&
        paragraphSnapshot() == m_insertDocumentParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_insertDocumentCursorBefore &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_insertDocumentSelectionBefore;
    if (unchanged) {
      emit editUnchanged(
          epoch, intent,
          "LibreOffice rejected document insertion without changing the document");
      if (errorCode.isEmpty())
        errorCode = "native-rejected";
    } else {
      errorCode = "unconfirmed";
    }
  }
  m_insertDocumentDeadline->stop();
  m_insertDocumentSourceName.clear();
  m_insertDocumentIntent = 0;
  m_insertDocumentUndoBefore = m_insertDocumentRedoBefore =
      m_insertDocumentCursorBefore = m_insertDocumentSelectionBefore = -1;
  m_insertDocumentParagraphBefore.clear();
  m_insertDocumentFinishQueued = false;
  m_insertDocumentSnapshot.reset();
  emit documentInsertionResult(epoch, intent, sourceName, inserted,
                               errorCode);
  refreshTextContext();
}
void LibreOfficeWorker::imageWrap(const QString &uno, const QString &id, quint64 generation,
                                  quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent, "Image wrap rejected before mutation");
    emit imageWrapRejected(epoch, intent, reason);
  };
  auto *d = m_document.get();
  if (!d || epoch != m_epoch || !isImageWrapCommand(uno) || id.isEmpty() ||
      id != m_writerGraphicId || !generation || generation != m_graphicGeneration ||
      m_composing || m_imageWrapIntent) {
    reject("The selected image changed or the native wrap action is unavailable"); return;
  }
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : "")).object().value("success");
  free(raw);
  if ((state != QJsonValue(false) && state != QJsonValue(QStringLiteral("false"))) ||
      !m_imageViewWritable) {
    reject("Image wrapping requires a verified writable document"); return;
  }
  if (!m_imageWrapEnabled.contains(uno)) {
    reject("The native wrap action is unavailable"); return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Image wrapping could not establish native history state");
    return;
  }
  m_imageWrapCommand = uno;
  m_imageWrapId = id;
  m_imageWrapIntent = intent;
  m_imageWrapGeneration = generation;
  m_imageWrapEpoch = epoch;
  m_imageWrapUndoBefore = undoBefore;
  m_imageWrapRedoBefore = redoBefore;
  m_imageWrapDeadline->start(15000);
  // A prior queued input invalidates this token before returning to VCL. Its
  // callback flush then supplies the next selection; never query clipboard/SVG.
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::finishImageWrap(const QString &failure) {
  if (!m_imageWrapIntent)
    return;
  const auto epoch = m_imageWrapEpoch;
  const auto intent = m_imageWrapIntent;
  const auto uno = m_imageWrapCommand;
  const auto id = m_imageWrapId;
  QString error = failure;
  bool applied = false;
  bool unchanged = false;
  if (m_document && epoch == m_epoch && m_imageWrapUndoBefore >= 0 &&
      m_imageWrapRedoBefore >= 0) {
    const int undoAfter = historyCount(false);
    const int redoAfter = historyCount(true);
    applied = undoAfter == m_imageWrapUndoBefore + 1 && redoAfter == 0;
    unchanged = !applied && undoAfter == m_imageWrapUndoBefore &&
                redoAfter == m_imageWrapRedoBefore &&
                m_writerGraphicId == id;
  }
  if (!m_document && error.isEmpty())
    error =
        "Image-wrap document context disappeared; unsaved state remains protected";
  if (unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice left the image wrapping unchanged");
    error.clear();
  } else if (!applied && error.isEmpty()) {
    error =
        "LibreOffice did not confirm image wrapping; unsaved state remains protected";
  }
  if (applied)
    error.clear();
  m_imageWrapDeadline->stop();
  m_imageWrapCommand.clear();
  m_imageWrapId.clear();
  m_imageWrapIntent = m_imageWrapGeneration = m_imageWrapEpoch = 0;
  m_imageWrapUndoBefore = m_imageWrapRedoBefore = -1;
  emit imageWrapResult(epoch, intent, uno, applied, unchanged, error);
  refreshTextContext();
}
void LibreOfficeWorker::imageAnchor(const QString &uno, const QString &id,
                                    quint64 generation, quint64 epoch,
                                    quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Image anchor rejected before mutation");
    emit imageAnchorResult(epoch, intent, generation, id, uno, false, reason);
  };
  auto *d = m_document.get();
  if (!d || !intent || epoch != m_epoch || !isImageAnchorCommand(uno) ||
      id.isEmpty() || id != m_writerGraphicId || !generation ||
      generation != m_graphicGeneration || !m_graphicSelectionKnown ||
      !m_graphicSelectionActive || m_composing || m_imageAnchorIntent) {
    reject("The selected image changed or image anchoring is unavailable");
    return;
  }
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                         .object()
                         .value("success");
  free(raw);
  if ((state != QJsonValue(false) &&
       state != QJsonValue(QStringLiteral("false"))) ||
      !m_imageViewWritable) {
    reject("Image anchoring requires a verified writable document");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Image anchoring could not establish native history state");
    return;
  }
  m_imageAnchorCommand = uno;
  m_imageAnchorId = id;
  m_imageAnchorIntent = intent;
  m_imageAnchorGeneration = generation;
  m_imageAnchorEpoch = epoch;
  m_imageAnchorUndoBefore = undoBefore;
  m_imageAnchorRedoBefore = redoBefore;
  m_imageAnchorParagraphBefore = paragraphSnapshot();
  m_imageAnchorCaretBefore = d->pClass->getA11yCaretPosition(d);
  m_imageAnchorSelectionBefore =
      LIBREOFFICEKIT_DOCUMENT_HAS(d, getSelectionType)
          ? d->pClass->getSelectionType(d)
          : -1;
  m_imageAnchorDeadline->start(15000);
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::finishImageAnchor(const QString &failure) {
  if (!m_imageAnchorIntent)
    return;
  const auto epoch = m_imageAnchorEpoch;
  const auto intent = m_imageAnchorIntent;
  const auto generation = m_imageAnchorGeneration;
  const auto id = m_imageAnchorId;
  const auto uno = m_imageAnchorCommand;
  QString error = failure;
  bool applied = false;
  if (m_document && epoch == m_epoch && m_imageAnchorUndoBefore >= 0 &&
      m_imageAnchorRedoBefore >= 0)
    applied = historyCount(false) == m_imageAnchorUndoBefore + 1 &&
              historyCount(true) == 0;
  if (!m_document && error.isEmpty())
    error =
        "Image-anchor document context disappeared; unsaved state remains protected";
  if (!applied && m_document && epoch == m_epoch) {
    const bool unchanged =
        historyCount(false) == m_imageAnchorUndoBefore &&
        historyCount(true) == m_imageAnchorRedoBefore &&
        paragraphSnapshot() == m_imageAnchorParagraphBefore &&
        m_document->pClass->getA11yCaretPosition(m_document.get()) ==
            m_imageAnchorCaretBefore &&
        LIBREOFFICEKIT_DOCUMENT_HAS(m_document.get(), getSelectionType) &&
        m_document->pClass->getSelectionType(m_document.get()) ==
            m_imageAnchorSelectionBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the image anchor unchanged");
      if (error.isEmpty())
        error = "The requested image anchor is already present or unavailable";
    } else if (error.isEmpty()) {
      error =
          "LibreOffice did not confirm image anchoring; unsaved state remains protected";
    }
  }
  if (applied)
    error.clear();
  m_imageAnchorDeadline->stop();
  m_imageAnchorCommand.clear();
  m_imageAnchorId.clear();
  m_imageAnchorIntent = m_imageAnchorGeneration = m_imageAnchorEpoch = 0;
  m_imageAnchorUndoBefore = m_imageAnchorRedoBefore =
      m_imageAnchorCaretBefore = m_imageAnchorSelectionBefore = -1;
  m_imageAnchorParagraphBefore.clear();
  emit imageAnchorResult(epoch, intent, generation, id, uno, applied, error);
  refreshTextContext();
}
void LibreOfficeWorker::imageArrange(const QString &uno, const QString &id,
                                     quint64 generation, quint64 epoch,
                                     quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Image arrange rejected before mutation");
    emit imageArrangeResult(epoch, intent, generation, id, uno, false, false,
                            reason);
  };
  auto *d = m_document.get();
  if (!d || !intent || epoch != m_epoch || !isImageArrangeCommand(uno) ||
      id.isEmpty() || id != m_writerGraphicId || !generation ||
      generation != m_graphicGeneration || !m_graphicSelectionKnown ||
      !m_graphicSelectionActive || m_composing ||
      m_imageArrangeState->pending() || m_imageAlignState->pending() ||
      m_imageWrapIntent || m_imageAnchorIntent || m_imageResizeIntent ||
      m_imageReplacementIntent) {
    reject("The selected image changed or image arrangement is unavailable");
    return;
  }
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                         .object()
                         .value("success");
  free(raw);
  if ((state != QJsonValue(false) &&
       state != QJsonValue(QStringLiteral("false"))) ||
      m_documentReadOnly || !m_imageViewWritableKnown || !m_imageViewWritable) {
    reject("Image arrangement requires a verified writable document");
    return;
  }
  if (!m_imageArrangeState->enabledCommands.contains(uno)) {
    reject("The native image arrange action is unavailable");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Image arrangement could not establish native history state");
    return;
  }
  m_imageArrangeState->begin(intent, epoch, generation, id, uno, undoBefore,
                             redoBefore);
  m_imageArrangeState->deadline->start(15000);
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::finishImageArrange(const QString &failure) {
  if (!m_imageArrangeState->pending())
    return;
  const auto epoch = m_imageArrangeState->epoch;
  const auto intent = m_imageArrangeState->intent;
  const auto generation = m_imageArrangeState->generation;
  const auto id = m_imageArrangeState->id;
  const auto uno = m_imageArrangeState->uno;
  const int undoBefore = m_imageArrangeState->undoBefore;
  const int redoBefore = m_imageArrangeState->redoBefore;
  const bool receiptObserved = m_imageArrangeState->receiptObserved;
  QString error = failure;
  bool applied = false;
  bool unchanged = false;
  if (m_document && epoch == m_epoch && error.isEmpty() && receiptObserved &&
      undoBefore >= 0 && redoBefore >= 0) {
    const int undoAfter = historyCount(false);
    const int redoAfter = historyCount(true);
    applied = undoAfter == undoBefore + 1 && redoAfter == 0;
    unchanged = !applied && undoAfter == undoBefore &&
                redoAfter == redoBefore && m_writerGraphicId == id;
  }
  if (!m_document && error.isEmpty())
    error =
        "Image-arrange document context disappeared; unsaved state remains protected";
  if (unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice left the image stacking order unchanged");
    error.clear();
  } else if (!applied && error.isEmpty()) {
    error =
        "LibreOffice did not confirm image arrangement; unsaved state remains protected";
  }
  if (applied)
    error.clear();
  m_imageArrangeState->clearTransaction();
  emit imageArrangeResult(epoch, intent, generation, id, uno, applied,
                          unchanged, error);
  refreshTextContext();
}
void LibreOfficeWorker::imageAlign(const QString &uno, const QString &id,
                                   quint64 generation, quint64 epoch,
                                   quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Image align rejected before mutation");
    emit imageAlignResult(epoch, intent, generation, id, uno, false, false,
                          reason);
  };
  auto *d = m_document.get();
  if (!d || !intent || epoch != m_epoch || !isImageAlignCommand(uno) ||
      id.isEmpty() || id != m_writerGraphicId || !generation ||
      generation != m_graphicGeneration || !m_graphicSelectionKnown ||
      !m_graphicSelectionActive || m_composing ||
      m_imageAlignState->pending() || m_imageArrangeState->pending() ||
      m_imageWrapIntent || m_imageAnchorIntent || m_imageResizeIntent ||
      m_imageReplacementIntent) {
    reject("The selected image changed or image alignment is unavailable");
    return;
  }
  if (isImageHorizontalAlignCommand(uno) && m_writerGraphicAsChar) {
    reject("As Character images do not support horizontal alignment");
    return;
  }
  char *raw = d->pClass->getCommandValues(d, ".uno:ReadOnly");
  const auto state = QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
                         .object()
                         .value("success");
  free(raw);
  if ((state != QJsonValue(false) &&
       state != QJsonValue(QStringLiteral("false"))) ||
      m_documentReadOnly || !m_imageViewWritableKnown || !m_imageViewWritable) {
    reject("Image alignment requires a verified writable document");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Image alignment could not establish native history state");
    return;
  }
  m_imageAlignState->begin(intent, epoch, generation, id, uno, undoBefore,
                           redoBefore);
  m_imageAlignState->deadline->start(15000);
  d->pClass->postUnoCommand(d, uno.toUtf8().constData(), nullptr, true);
}
void LibreOfficeWorker::finishImageAlign(const QString &failure) {
  if (!m_imageAlignState->pending())
    return;
  const auto epoch = m_imageAlignState->epoch;
  const auto intent = m_imageAlignState->intent;
  const auto generation = m_imageAlignState->generation;
  const auto id = m_imageAlignState->id;
  const auto uno = m_imageAlignState->uno;
  const int undoBefore = m_imageAlignState->undoBefore;
  const int redoBefore = m_imageAlignState->redoBefore;
  const bool receiptObserved = m_imageAlignState->receiptObserved;
  QString error = failure;
  bool applied = false;
  bool unchanged = false;
  if (m_document && epoch == m_epoch && error.isEmpty() && receiptObserved &&
      undoBefore >= 0 && redoBefore >= 0) {
    const int undoAfter = historyCount(false);
    const int redoAfter = historyCount(true);
    applied = undoAfter == undoBefore + 1 && redoAfter == 0;
    unchanged = !applied && undoAfter == undoBefore &&
                redoAfter == redoBefore && m_writerGraphicId == id;
  }
  if (!m_document && error.isEmpty())
    error =
        "Image-align document context disappeared; unsaved state remains protected";
  if (unchanged) {
    emit editUnchanged(epoch, intent,
                       "LibreOffice left the image alignment unchanged");
    error.clear();
  } else if (!applied && error.isEmpty()) {
    error =
        "LibreOffice did not confirm image alignment; unsaved state remains protected";
  }
  if (applied)
    error.clear();
  m_imageAlignState->clearTransaction();
  emit imageAlignResult(epoch, intent, generation, id, uno, applied,
                        unchanged, error);
  refreshTextContext();
}
void LibreOfficeWorker::resizeImage(const QString &id, quint64 generation,
                                    int handle, QPoint start, QPoint end,
                                    quint64 epoch, quint64 intent) {
  const auto reject = [&](const QString &reason) {
    emit editUnchanged(epoch, intent,
                       "Image resize rejected before mutation");
    emit imageResizeResult(epoch, intent, generation, id,
                           m_writerGraphicBounds, false, reason);
  };
  auto *document = m_document.get();
  if (!document || !intent || epoch != m_epoch || id.isEmpty() ||
      id != m_writerGraphicId || !generation ||
      generation != m_graphicGeneration || handle < 1 || handle > 8 ||
      m_writerGraphicHandles.size() != 8 ||
      m_writerGraphicHandles.at(handle - 1).toPoint() != start ||
      !m_writerGraphicBounds.isValid() || m_writerGraphicRotation != 0 ||
      m_composing || m_imageResizeIntent) {
    reject("The selected image changed or its native resize handle is unavailable");
    return;
  }
  long documentWidth = 0, documentHeight = 0;
  document->pClass->getDocumentSize(document, &documentWidth, &documentHeight);
  if (end == start || end.x() < 0 || end.y() < 0 ||
      end.x() > documentWidth || end.y() > documentHeight) {
    reject("Choose a different image size inside the document canvas");
    return;
  }
  char *raw = document->pClass->getCommandValues(document, ".uno:ReadOnly");
  const auto readOnly =
      QJsonDocument::fromJson(QByteArray(raw ? raw : ""))
          .object()
          .value("success");
  free(raw);
  if ((readOnly != QJsonValue(false) &&
       readOnly != QJsonValue(QStringLiteral("false"))) ||
      !m_imageViewWritable) {
    reject("Image resizing requires a verified writable document");
    return;
  }
  const int undoBefore = historyCount(false);
  const int redoBefore = historyCount(true);
  if (undoBefore < 0 || redoBefore < 0) {
    reject("Image resizing could not establish native history state");
    return;
  }
  m_imageResizeId = id;
  m_imageResizeIntent = intent;
  m_imageResizeGeneration = generation;
  m_imageResizeEpoch = epoch;
  m_imageResizeHandle = handle;
  m_imageResizeStart = start;
  m_imageResizeEnd = end;
  m_imageResizeBoundsBefore = m_writerGraphicBounds;
  m_imageResizeUndoBefore = undoBefore;
  m_imageResizeRedoBefore = redoBefore;
  m_imageResizeDeadline->start(15000);
  document->pClass->setGraphicSelection(
      document, LOK_SETGRAPHICSELECTION_START, start.x(), start.y());
  document->pClass->setGraphicSelection(
      document, LOK_SETGRAPHICSELECTION_END, end.x(), end.y());
}
void LibreOfficeWorker::finishImageResize(const QString &failure) {
  if (!m_imageResizeIntent)
    return;
  const auto epoch = m_imageResizeEpoch;
  const auto intent = m_imageResizeIntent;
  const auto generation = m_imageResizeGeneration;
  const auto id = m_imageResizeId;
  const auto bounds = m_writerGraphicBounds;
  QString error = failure;
  bool resized = false;
  if (m_document && epoch == m_epoch && m_imageResizeUndoBefore >= 0 &&
      m_imageResizeRedoBefore >= 0) {
    resized = historyCount(false) == m_imageResizeUndoBefore + 1 &&
              historyCount(true) == 0 && m_writerGraphicId == id &&
              bounds.isValid() && bounds != m_imageResizeBoundsBefore;
  }
  if (!m_document && error.isEmpty())
    error =
        "Image-resize document context disappeared; unsaved state remains protected";
  if (!resized && m_document && epoch == m_epoch) {
    const bool unchanged =
        historyCount(false) == m_imageResizeUndoBefore &&
        historyCount(true) == m_imageResizeRedoBefore &&
        m_writerGraphicId == id &&
        m_writerGraphicBounds == m_imageResizeBoundsBefore;
    if (unchanged) {
      emit editUnchanged(epoch, intent,
                         "LibreOffice left the image size unchanged");
      if (error.isEmpty())
        error = "The selected image size did not change";
    } else if (error.isEmpty()) {
      error =
          "LibreOffice did not confirm image resizing; unsaved state remains protected";
    }
  }
  if (resized)
    error.clear();
  m_imageResizeDeadline->stop();
  m_imageResizeId.clear();
  m_imageResizeIntent = m_imageResizeGeneration = m_imageResizeEpoch = 0;
  m_imageResizeHandle = 0;
  m_imageResizeStart = m_imageResizeEnd = {};
  m_imageResizeBoundsBefore = {};
  m_imageResizeUndoBefore = m_imageResizeRedoBefore = -1;
  emit imageResizeResult(epoch, intent, generation, id, bounds, resized,
                         error);
  refreshTextContext();
}
void LibreOfficeWorker::key(int type, int character, int code, quint64 intent,
                            quint64 navigationTicket, quint64 expectedEpoch) {
  const auto historyBoundary = qScopeGuard([this, intent] { finishHistoryInput(intent); });
  if (m_bookmarkState->navigationTicket) {
    if (intent)
      emit editUnchanged(m_epoch, intent,
                         "Bookmark navigation is still pending");
    return;
  }
  if (navigationTicket && (expectedEpoch != m_epoch ||
      type != LOK_KEYEVENT_KEYINPUT || character || (code & 0x0fff) < 1024 || (code & 0x0fff) > 1031 || (code & 0xc000))) return;
  const int base = code & 0x0fff;
  if (type == LOK_KEYEVENT_KEYINPUT && (character || base))
    invalidateGraphicContext();
  if (auto *d = m_document.get()) {
    // Writer's delete/backspace accelerators otherwise enqueue a second UNO
    // dispatch, which can run after an immediately following IME commit.
    // The LOK API implements deletion synchronously specifically for this
    // order.
    if (type == LOK_KEYEVENT_KEYINPUT &&
        ((base >= 1024 && base <= 1031) || base == 1280 || base == 1282)) {
      const bool shiftNav =
          (code & 0x1000) != 0 && base >= 1024 && base <= 1031;
      invalidateTableTextContext(-1, shiftNav);
    }
    if (type == LOK_KEYEVENT_KEYINPUT && !(code & 0xf000) &&
        (base == 1283 || base == 1286) &&
        LIBREOFFICEKIT_DOCUMENT_HAS(d, removeTextContext)) {
      const auto before = paragraphSnapshot();
      const int history = historyCount();
      d->pClass->removeTextContext(d, 0, base == 1283 ? 1 : 0,
                                   base == 1286 ? 1 : 0);
      if (history == 0 && historyCount() == 0 && !before.isEmpty() &&
          before == paragraphSnapshot())
        emit editUnchanged(
            m_epoch, intent,
            "Synchronous delete left text and empty history unchanged");
    } else {
      d->pClass->postKeyEvent(d, type, character, code);
      if (type == LOK_KEYEVENT_KEYINPUT && character == 0 &&
          (code & 0x0fff) == 1281)
        m_formulaObjectEditorActive = false;
    }
    // A no-op navigation at a document boundary need not invalidate the
    // native cursor. Confirm actual key execution, without an edit intent,
    // so the initiating view can reveal its existing cursor exactly once.
    if (navigationTicket) emit navigationKeyHandled(m_epoch, navigationTicket);
  }
}
void LibreOfficeWorker::mouse(int type, int x, int y, int count, int buttons,
                              int modifiers,
                              quint64 formatPaintbrushIntent) {
  if (m_bookmarkState->navigationTicket) {
    if (formatPaintbrushIntent)
      emit formatPaintbrushApplyResult(
          m_epoch, formatPaintbrushIntent, false, true,
          "Bookmark navigation is still pending");
    return;
  }
  if (formatPaintbrushIntent && type == LOK_MOUSEEVENT_MOUSEBUTTONDOWN) {
    const int undoBefore = historyCount(false);
    const int redoBefore = historyCount(true);
    if (!m_document || !m_imageViewWritable || !m_formatPaintbrushKnown ||
        !m_formatPaintbrushActive || m_formatPaintbrushTicket ||
        m_formatPaintbrushIntent || undoBefore < 0 || redoBefore < 0) {
      emit formatPaintbrushApplyResult(
          m_epoch, formatPaintbrushIntent, false, true,
          "Clone Formatting target was rejected before mutation");
      return;
    }
    m_formatPaintbrushIntent = formatPaintbrushIntent;
    m_formatPaintbrushMouseReleased = false;
    m_formatPaintbrushUndoBefore = undoBefore;
    m_formatPaintbrushRedoBefore = redoBefore;
  } else if (formatPaintbrushIntent &&
             formatPaintbrushIntent != m_formatPaintbrushIntent) {
    emit formatPaintbrushApplyResult(
        m_epoch, formatPaintbrushIntent, false, true,
        "Clone Formatting pointer sequence is stale");
    return;
  }
  if (type == LOK_MOUSEEVENT_MOUSEBUTTONDOWN ||
      (type == LOK_MOUSEEVENT_MOUSEMOVE && buttons)) invalidateGraphicContext();
  if (type == LOK_MOUSEEVENT_MOUSEBUTTONDOWN) {
    const bool singleLeftPress = (count == 1 && buttons == 1);
    const bool plainSingleLeftPress = singleLeftPress && modifiers == 0;
    const bool shiftSingleLeftPress = singleLeftPress && modifiers == 0x1000;
    invalidateTableTextContext(-1,
                               plainSingleLeftPress || shiftSingleLeftPress);
    if (plainSingleLeftPress)
      m_tableDistributeRowsState->onPointerPress(
          m_tableStack, m_tableRow, m_tableColumn);
  }
  if (auto *d = m_document.get())
    d->pClass->postMouseEvent(d, type, x, y, count, buttons, modifiers);
  if (formatPaintbrushIntent && type == LOK_MOUSEEVENT_MOUSEBUTTONUP) {
    m_formatPaintbrushMouseReleased = true;
    m_formatPaintbrushApplyDeadline->start(10000);
    QTimer::singleShot(0, this,
                       [this, epoch = m_epoch,
                        intent = formatPaintbrushIntent] {
      enqueue([this, epoch, intent] {
        if (m_epoch == epoch && m_formatPaintbrushIntent == intent)
          finishFormatPaintbrushApply();
      });
    });
  }
}
void LibreOfficeWorker::requestPointerMenu(QPoint position, quint64 epoch,
                                           quint64 ticket) {
  if (epoch != m_epoch || !ticket)
    return;
  if (!m_document || !m_loopRunning || !m_imageViewWritable ||
      m_bookmarkState->navigationTicket || m_formulaObjectEditorActive ||
      m_formatPaintbrushActive || m_formatPaintbrushIntent || m_pointerMenu) {
    emit pointerMenuResult(epoch, ticket, 0);
    return;
  }

  invalidateGraphicContext();
  invalidateTableTextContext();
  m_pointerMenu = PointerMenu{ticket};
  constexpr int vclRightButton = 4;
  auto *document = m_document.get();
  document->pClass->postMouseEvent(document, LOK_MOUSEEVENT_MOUSEBUTTONDOWN,
                                   position.x(), position.y(), 1, vclRightButton, 0);
  document->pClass->postMouseEvent(document, LOK_MOUSEEVENT_MOUSEBUTTONUP,
                                   position.x(), position.y(), 1, vclRightButton, 0);
  // Pinned unipoll/SVP drains posted VCL callbacks before the next
  // worker poll. Read this gesture's reply before the following input.
  m_operations.push_front([this, position, epoch, ticket] {
    if (epoch != m_epoch || !m_pointerMenu || m_pointerMenu->ticket != ticket)
      return;
    const auto result = *m_pointerMenu;
    m_pointerMenu.reset();
    const bool validImage = result.callbackCount == 1 && result.graphic &&
        !m_writerGraphicId.isEmpty() && m_writerGraphicBounds.contains(position);
    emit pointerMenuResult(epoch, ticket, validImage ? m_graphicGeneration : 0);
  });
}
void LibreOfficeWorker::composition(int type, const QString &text) {
  if (m_bookmarkState->navigationTicket)
    return;
  invalidateGraphicContext();
  m_composing = type != LOK_EXT_TEXTINPUT_END;
  if (auto *d = m_document.get();
      d && LIBREOFFICEKIT_DOCUMENT_HAS(d, postWindowExtTextInputEvent))
    d->pClass->postWindowExtTextInputEvent(d, 0, type,
                                           text.toUtf8().constData());
  if (type == LOK_EXT_TEXTINPUT_END)
    scheduleUndoRedoHistoryRefresh();
}
void LibreOfficeWorker::paste(const QByteArray &bytes, const QByteArray &mime,
                              quint64 intent) {
  const auto historyBoundary = qScopeGuard([this, intent] { finishHistoryInput(intent); });
  if (m_bookmarkState->navigationTicket) {
    emit pasteResult(m_epoch, intent, false,
                     "Bookmark navigation is still pending", false);
    return;
  }
  invalidateGraphicContext();
  auto *d = m_document.get();
  const bool accepted = d &&
      d->pClass->paste(d, mime.constData(), bytes.constData(), bytes.size());
  const QString error = accepted ? QString()
      : QStringLiteral("LibreOffice rejected the clipboard content");
  if (qEnvironmentVariableIntValue("LM_TRACE_CALLBACKS"))
    qInfo() << "LOK paste result" << accepted;
  // Plain paste can also leave the accessibility callback queued.
  // Publish the actual paragraph, never synthesize it from input bytes.
  if (accepted && d == m_document.get() && mime == "text/plain;charset=utf-8")
    refreshTextContext();
  emit pasteResult(m_epoch, intent, accepted, error, false);
}
void LibreOfficeWorker::pasteImage(const QByteArray &png, const QString &paragraph,
                                  int cursor, const QRectF &caret, quint64 epoch,
                                  quint64 intent, bool useWriterDefaultAnchor) {
  if (!intent)
    return;
  // Fresh text views do not always publish EditDoc before the first edit.
  // Honor an observed denial and the native file/paragraph guard. Core still
  // applies its own view protection to the actual Paste.
  if (m_bookmarkState->navigationTicket || m_insertGraphicSnapshot ||
      m_imageReplacementIntent || m_documentReadOnly || !m_tableStack.isEmpty() ||
      caret.height() <= 0 || caret != m_nativeCaret ||
      (m_imageViewWritableKnown && !m_imageViewWritable) ||
      !insertionContextError(paragraph, cursor, epoch).isEmpty()) {
    emit pasteResult(epoch, intent, false, "image-paste-context", false);
    return;
  }
  if (png.size() > imageClipboardPngLimit || !embeddedImageBytesValid(png, "png")) {
    emit pasteResult(epoch, intent, false, "image-paste-data", false);
    return;
  }
  const int undoBefore = historyCount(false);
  if (undoBefore < 0 || historyCount(true) < 0) {
    emit pasteResult(epoch, intent, false, "image-paste-context", false);
    return;
  }
  auto *doc = m_document.get();
  const char *mime = "image/png";
  const char *bytes = png.constData();
  const size_t size = size_t(png.size());
  if (useWriterDefaultAnchor) {
    if (!LIBREOFFICEKIT_DOCUMENT_HAS(doc, setClipboard) ||
        !LIBREOFFICEKIT_DOCUMENT_HAS(doc, getClipboard) ||
        !doc->pClass->setClipboard(doc, 1, &mime, &size, &bytes) ||
        nativeClipboardBytes(doc, mime, imageClipboardPngLimit) != png) {
      emit pasteResult(epoch, intent, false, "image-paste-data", false);
      return;
    }
    if (caret != m_nativeCaret || !insertionContextError(paragraph, cursor, epoch).isEmpty()) {
      emit pasteResult(epoch, intent, false, "image-paste-context", false);
      return;
    }
  }
  invalidateGraphicContext();
  bool dispatched = true;
  if (useWriterDefaultAnchor) {
    // Public doc_paste forces AS_CHARACTER. The fixed Classic bitmap choice
    // uses Writer's default anchor and also completes one Undo action.
    doc->pClass->postUnoCommand(doc, ".uno:Paste", nullptr, true);
  } else {
    dispatched = doc->pClass->paste(doc, mime, bytes, size);
  }
  // Preserve the edit reservation if native history does not prove mutation.
  const bool confirmed = dispatched && historyCount(false) == undoBefore + 1 &&
                         historyCount(true) == 0;
  emit pasteResult(epoch, intent, confirmed, {}, !confirmed);
  scheduleUndoRedoHistoryRefresh();
}
void LibreOfficeWorker::selection() {
  if (auto *d = m_document.get()) {
    char *text =
        d->pClass->getTextSelection(d, "text/plain;charset=utf-8", nullptr);
    emit selectionReady(m_epoch, QString::fromUtf8(text ? text : ""));
    free(text);
  }
}
void LibreOfficeWorker::copy(bool cut, quint64 intent) {
  if (m_bookmarkState->navigationTicket) {
    if (cut && intent)
      emit editUnchanged(m_epoch, intent,
                         "Bookmark navigation is still pending");
    return;
  }
  if (cut) invalidateGraphicContext();
  if (auto *d = m_document.get()) {
    char *plain =
        d->pClass->getTextSelection(d, "text/plain;charset=utf-8", nullptr);
    char *html = d->pClass->getTextSelection(d, "text/html", nullptr);
    const bool hasSelection = plain && *plain;
    if (hasSelection)
      emit clipboardReady(m_epoch, QByteArray(plain),
                          QByteArray(html ? html : ""));
    free(plain);
    free(html);
    if (cut && hasSelection)
      command(".uno:Cut", {}, intent);
    else if (cut)
      emit editUnchanged(m_epoch, intent, "Cut has no native text selection");
  }
}
void LibreOfficeWorker::copyImage(const QString &id, quint64 generation,
                                 quint64 epoch, quint64 ticket) {
  if (epoch != m_epoch || !ticket)
    return;
  auto *document = m_document.get();
  QByteArray png;
  if (document && !m_documentReadOnly && m_imageViewWritable &&
      !m_formulaObjectEditorActive &&
      m_graphicSelectionKnown && m_graphicSelectionActive &&
      !m_bookmarkState->navigationTicket && !id.isEmpty() &&
      id == m_writerGraphicId && generation && generation == m_graphicGeneration &&
      LIBREOFFICEKIT_DOCUMENT_HAS(document, getClipboard) &&
      LIBREOFFICEKIT_DOCUMENT_HAS(document, setClipboard))
    png = copyNativeImagePng(document);
  emit imageClipboardReady(epoch, ticket, png);
}
void LibreOfficeWorker::cutImage(const QString &id, quint64 generation,
                                 quint64 epoch, quint64 intent) {
  if (!intent)
    return;
  auto *document = m_document.get();
  if (epoch != m_epoch || !document || m_documentReadOnly || !m_imageViewWritable ||
      m_formulaObjectEditorActive || m_composing || m_bookmarkState->navigationTicket ||
      m_insertGraphicSnapshot || m_imageReplacementIntent ||
      !m_graphicSelectionKnown || !m_graphicSelectionActive || id.isEmpty() ||
      id != m_writerGraphicId || !generation || generation != m_graphicGeneration) {
    emit imageCutResult(epoch, intent, false, false);
    return;
  }
  const int undoBefore = historyCount(false);
  if (undoBefore < 0 || historyCount(true) < 0) {
    emit imageCutResult(epoch, intent, false, false);
    return;
  }
  invalidateGraphicContext();
  document->pClass->postUnoCommand(document, ".uno:Cut", nullptr, true);
  // The pinned Writer core completes its Cut undo action before returning.
  // Selection and the UNO result notification may still be queued at this point.
  const bool confirmed = historyCount(false) == undoBefore + 1 && historyCount(true) == 0;
  emit imageCutResult(epoch, intent, confirmed, !confirmed);
  scheduleUndoRedoHistoryRefresh();
}
void LibreOfficeWorker::save(const QString &path, quint64 request) {
  if (auto *d = m_document.get()) {
    const bool ok = d->pClass->saveAs(
        d, QUrl::fromLocalFile(path).toEncoded().constData(),
        path.endsWith(".docx", Qt::CaseInsensitive) ? "docx" : "odt",
        "TakeOwnership");
    if (ok)
      m_documentPath = QFileInfo(path).absoluteFilePath();
    emit saved(m_epoch, request, ok);
  } else {
    emit saved(m_epoch, request, false);
  }
}
void LibreOfficeWorker::exportPdf(
    const QString &path, quint64 epoch, quint64 request,
    const PdfExportOptions &options) {
  auto *document = m_document.get();
  if (!request || epoch != m_epoch || !document ||
      !options.validImageCompression() || !options.validImageResolution() ||
      !safePortableExportTarget(path, m_documentPath, QStringLiteral("pdf"))) {
    emit exportedPdf(epoch, request, false);
    return;
  }

  QJsonObject filterOptions;
  if (const auto &pages = options.pages; pages) {
    const int pageCount = document->pClass->getParts(document);
    const auto range = canonicalPdfPageRange(pages->range, pageCount);
    if (pageCount != pages->observedPageCount || range.isEmpty()) {
      emit exportedPdf(epoch, request, false);
      return;
    }
    // In the pinned Writer filter, default PDF pagination omits automatically
    // inserted blank pages. Retain them so explicit ranges address the same
    // physical page numbers that Writer shows.
    filterOptions.insert("PageRange", QJsonObject{{"type", "string"}, {"value", range}});
    filterOptions.insert("IsSkipEmptyPages", QJsonObject{{"type", "boolean"}, {"value", false}});
  }
  if (options.losslessImages.has_value())
    filterOptions.insert("UseLosslessCompression",
                         QJsonObject{{"type", "boolean"}, {"value", *options.losslessImages}});
  if (options.jpegQuality)
    filterOptions.insert("Quality",
                         QJsonObject{{"type", "long"}, {"value", *options.jpegQuality}});
  if (options.imageResolutionDpi) {
    const int dpi = *options.imageResolutionDpi;
    filterOptions.insert("ReduceImageResolution",
                         QJsonObject{{"type", "boolean"}, {"value", dpi != 0}});
    if (dpi)
      filterOptions.insert("MaxImageResolution",
                           QJsonObject{{"type", "long"}, {"value", dpi}});
  }
  const auto arguments = QJsonDocument(filterOptions).toJson(QJsonDocument::Compact);
  // Store a copy. TakeOwnership would move the editable document to a PDF
  // location and incorrectly reset Core's native modified state.
  const bool ok = document->pClass->saveAs(
      document, QUrl::fromLocalFile(path).toEncoded().constData(), "pdf",
      filterOptions.isEmpty() ? nullptr : arguments.constData());
  emit exportedPdf(epoch, request, ok);
}
void LibreOfficeWorker::exportEpub(const QString &path, quint64 epoch,
                                   quint64 request) {
  const bool ok = request && epoch == m_epoch && m_document &&
      safePortableExportTarget(path, m_documentPath, QStringLiteral("epub")) &&
      m_document->pClass->saveAs(
          m_document.get(), QUrl::fromLocalFile(path).toEncoded().constData(),
          "epub", nullptr);
  emit exportedEpub(epoch, request, ok);
}
void LibreOfficeWorker::exportHtml(const QString &path, quint64 epoch,
                                   quint64 request) {
  // HTML is a non-owning storeToURL operation. Keep the editable source
  // identity under the same worker-side guard used by the other portable
  // exports. Writer may still change its native modified baseline; the
  // session therefore revokes clean-boundary trust after a dirty export.
  const bool ok = request && epoch == m_epoch && m_document &&
      safePortableExportTarget(path, m_documentPath, QStringLiteral("html")) &&
      m_document->pClass->saveAs(
          m_document.get(), QUrl::fromLocalFile(path).toEncoded().constData(),
          "html", nullptr);
  emit exportedHtml(epoch, request, ok);
}
void LibreOfficeWorker::saveCopy(const QString &path, quint64 epoch,
                                 quint64 request, const QString &format) {
  // Store a Writer copy without moving the editable document or resetting
  // Core's native modified state. TakeOwnership is reserved for Save As.
  const QFileInfo target(path);
  const QFileInfo parent(target.absolutePath());
  const QFileInfo source(m_documentPath);
  const bool sourceIdentityAvailable =
      m_documentPath.isEmpty() || (source.exists() && source.isFile());
  const bool targetExists = target.exists() || target.isSymLink();
  const bool targetKindSafe =
      !targetExists || (target.isFile() && !target.isSymLink());
  std::error_code identityError;
  bool aliasesEditableDocument = false;
  if (!m_documentPath.isEmpty() && target.isAbsolute()) {
#ifdef Q_OS_WIN
    aliasesEditableDocument = std::filesystem::equivalent(
        target.absoluteFilePath().toStdWString(),
        QFileInfo(m_documentPath).absoluteFilePath().toStdWString(),
        identityError);
#else
    aliasesEditableDocument = std::filesystem::equivalent(
        QFile::encodeName(target.absoluteFilePath()).constData(),
        QFile::encodeName(QFileInfo(m_documentPath).absoluteFilePath())
            .constData(),
        identityError);
#endif
  }
  const bool identityVerified =
      !identityError ||
      (sourceIdentityAvailable && !targetExists &&
       identityError == std::errc::no_such_file_or_directory);
  const bool sameLexicalPath =
      !m_documentPath.isEmpty() &&
      target.absoluteFilePath() == QFileInfo(m_documentPath).absoluteFilePath();
  const bool ok = request && epoch == m_epoch && m_document &&
      target.isAbsolute() && parent.exists() && parent.isDir() &&
      targetKindSafe && sourceIdentityAvailable &&
      identityVerified &&
      !sameLexicalPath && !aliasesEditableDocument &&
      saveCopyFormatMatches(format, target.suffix()) &&
      m_document->pClass->saveAs(
          m_document.get(), QUrl::fromLocalFile(path).toEncoded().constData(),
          qPrintable(format), nullptr);
  emit savedCopy(epoch, request, ok);
}
void LibreOfficeWorker::viewport(QRect area, QSize pixels, QSize twips,
                                 quint64 epoch, quint64 generation) {
  auto *document = m_document.get();
  const bool valid = document && epoch == m_epoch && generation &&
      area.width() > 0 && area.height() > 0 && pixels.width() > 0 &&
      pixels.height() > 0 &&
      twips.width() > 0 && twips.height() > 0;
  if (!valid) {
    emit visiblePageGeometry(
        epoch, generation, -1, 0, {}, {}, {},
        QStringLiteral("The visible-page request has stale or invalid context"));
    return;
  }
  document->pClass->setClientZoom(document, pixels.width(), pixels.height(),
                                  twips.width(), twips.height());
  document->pClass->setClientVisibleArea(
      document, area.x(), area.y(), area.width(), area.height());
  QString error;
  const auto snapshot = writerVisiblePageGeometry(document, area, &error);
  if (!snapshot) {
    emit visiblePageGeometry(epoch, generation, -1, 0, {}, {}, {}, error);
  } else {
    emit visiblePageGeometry(epoch, generation, snapshot->viewId,
                             snapshot->pageCount, snapshot->pageStatus,
                             snapshot->visible, snapshot->pagePayload(), {});
  }
  publishInitialRulerState();
}
} // namespace lm
