#include "CommentCatalogue.h"
#include "CommentActions.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
#include <QTextDocumentFragment>
#include <cmath>

namespace lm {
namespace {
QString boundedIdentity(const QJsonValue &value, bool allowRoot, bool *ok) {
  QString result;
  if (value.isString())
    result = value.toString();
  else if (value.isDouble() && std::isfinite(value.toDouble()) &&
           value.toDouble() >= 0 && value.toDouble() <= 9007199254740991.0 &&
           std::floor(value.toDouble()) == value.toDouble())
    result = QString::number(qulonglong(value.toDouble()));
  *ok = commentIdentityError(result, allowRoot).isEmpty();
  return *ok ? result : QString();
}

bool validDocumentGeometry(const QRectF &rectangle,
                           const QSize &documentSize) {
  return std::isfinite(rectangle.x()) && std::isfinite(rectangle.y()) &&
      std::isfinite(rectangle.width()) &&
      std::isfinite(rectangle.height()) && rectangle.x() >= 0 &&
      rectangle.y() >= 0 && rectangle.width() >= 0 &&
      rectangle.height() > 0 && rectangle.right() <= 1000000000.0 &&
      rectangle.bottom() <= 1000000000.0 &&
      (documentSize.isEmpty() ||
       (rectangle.right() <= documentSize.width() + 1.0 &&
        rectangle.bottom() <= documentSize.height() + 1.0));
}

QRectF boundedRectangle(const QString &value, const QSize &documentSize,
                        bool allowEmpty, bool allowCommentMargin, bool *ok) {
  if (value.isEmpty() && allowEmpty) {
    *ok = true;
    return {};
  }
  const auto fields = value.split(',');
  if (fields.size() != 4) {
    *ok = false;
    return {};
  }
  bool parsed[4]{};
  const double x = fields[0].trimmed().toDouble(&parsed[0]);
  const double y = fields[1].trimmed().toDouble(&parsed[1]);
  const double width = fields[2].trimmed().toDouble(&parsed[2]);
  const double height = fields[3].trimmed().toDouble(&parsed[3]);
  const QRectF rectangle(x, y, width, height);
  *ok = parsed[0] && parsed[1] && parsed[2] && parsed[3] &&
      (allowCommentMargin
           ? validCommentAnchorGeometry(rectangle, documentSize)
           : validDocumentGeometry(rectangle, documentSize));
  return *ok ? rectangle : QRectF();
}

QString plainCommentText(const QString &html, bool *ok) {
  if (html.toUtf8().size() > 256 * 1024) {
    *ok = false;
    return {};
  }
  // LibreOffice exposes HTML, not XML. Real comments may contain HTML-only
  // named entities and tolerated markup, so an XML parser rejects valid Writer
  // content. Convert the already byte-bounded fragment to inert plain text.
  const auto text = QTextDocumentFragment::fromHtml(html).toPlainText().trimmed();
  *ok = text.toUtf8().size() <= 64 * 1024;
  return *ok ? text : QString();
}

bool boundedText(const QString &value, qsizetype bytes) {
  if (value.toUtf8().size() > bytes) return false;
  for (qsizetype i = 0; i < value.size(); ++i) {
    const auto ch = value.at(i);
    if (ch.isHighSurrogate()) {
      if (i + 1 >= value.size() || !value.at(i + 1).isLowSurrogate())
        return false;
      ++i;
    } else if (ch.isLowSurrogate() ||
               (ch.category() == QChar::Other_Control && ch != '\n' &&
                ch != '\r' && ch != '\t')) {
      return false;
    }
  }
  return true;
}
} // namespace

CommentCatalogue parseCommentCatalogue(const QByteArray &json,
                                       const QSize &documentSize) {
  CommentCatalogue result;
  result.error = QStringLiteral("Native comment catalogue unavailable or malformed");
  const auto fail = [&](const QString &reason) {
    result.comments.clear();
    result.error = QStringLiteral("Native comment catalogue malformed: ") + reason;
    return result;
  };
  if (json.isEmpty())
    return fail(QStringLiteral("empty response"));
  if (json.size() > MaximumCommentCatalogueBytes)
    return fail(QStringLiteral("response exceeds byte limit"));
  QJsonParseError parseError;
  const auto root = QJsonDocument::fromJson(json, &parseError);
  if (parseError.error != QJsonParseError::NoError)
    return fail(QStringLiteral("invalid JSON"));
  if (!root.isObject() || !root.object().value("comments").isArray())
    return fail(QStringLiteral("missing comments array"));
  const auto values = root.object().value("comments").toArray();
  if (values.size() > MaximumComments)
    return fail(QStringLiteral("comment count exceeds limit"));
  QSet<QString> identities;
  QVariantList comments;
  for (const auto &value : values) {
    if (!value.isObject()) return fail(QStringLiteral("non-object entry"));
    const auto object = value.toObject();
    bool idOk = false, parentOk = false, anchorOk = false, textOk = false;
    const auto id = boundedIdentity(object.value("id"), false, &idOk);
    const auto parentId = boundedIdentity(object.value("parentId"), true, &parentOk);
    const auto author = object.value("author").toString();
    const auto html = object.value("html").toString();
    const auto dateTime = object.value("dateTime").toString();
    const auto anchor = boundedRectangle(object.value("anchorPos").toString(),
                                         documentSize, false, true, &anchorOk);
    QVariantList ranges;
    const auto rangeText = object.value("textRange").toString();
    if (!rangeText.isEmpty()) {
      const auto parts = rangeText.split(';');
      if (parts.size() > 128)
        return fail(QStringLiteral("text range count exceeds limit"));
      for (const auto &part : parts) {
        bool rangeOk = false;
        const auto range = boundedRectangle(part.trimmed(), documentSize,
                                            false, false, &rangeOk);
        if (!rangeOk) return fail(QStringLiteral("invalid text range"));
        ranges.append(range);
      }
    }
    const auto text = plainCommentText(html, &textOk);
    bool layoutOk = false;
    const int layoutStatus = object.value("layoutStatus").toVariant().toInt(&layoutOk);
    if (!idOk) return fail(QStringLiteral("invalid id"));
    if (!parentOk) return fail(QStringLiteral("invalid parent id"));
    if (!anchorOk) return fail(QStringLiteral("invalid anchor geometry"));
    if (!textOk || text.isEmpty())
      return fail(QStringLiteral("invalid comment HTML"));
    if (!layoutOk || layoutStatus < -32768 || layoutStatus > 32767)
      return fail(QStringLiteral("invalid layout status"));
    if (identities.contains(id))
      return fail(QStringLiteral("duplicate id"));
    if (!boundedText(author, 1024))
      return fail(QStringLiteral("invalid author"));
    if (!boundedText(dateTime, 256))
      return fail(QStringLiteral("invalid date"));
    if (!object.value("resolved").isString())
      return fail(QStringLiteral("invalid resolved state type"));
    const auto resolvedText = object.value("resolved").toString();
    if (resolvedText != "true" && resolvedText != "false")
      return fail(QStringLiteral("invalid resolved state"));
    identities.insert(id);
    comments.append(QVariantMap{{"id", id}, {"parentId", parentId},
        {"author", author}, {"text", text},
        {"resolved", resolvedText == "true"}, {"dateTime", dateTime},
        {"anchor", anchor}, {"ranges", ranges},
        {"layoutStatus", layoutStatus}});
  }
  result.comments = comments;
  result.error.clear();
  return result;
}

bool validCommentAnchorGeometry(const QRectF &anchor,
                                const QSize &documentSize) {
  if (!std::isfinite(anchor.x()) || !std::isfinite(anchor.y()) ||
      !std::isfinite(anchor.width()) || !std::isfinite(anchor.height()) ||
      anchor.x() < 0 || anchor.y() < 0 || anchor.width() < 0 ||
      anchor.height() <= 0 || anchor.right() > 1000000000.0 ||
      anchor.bottom() > 1000000000.0)
    return false;
  if (documentSize.isEmpty())
    return true;
  // getPostIts() reports annotation anchors in Writer view-layout
  // coordinates. Book view may place a valid comment in the right-hand page
  // or annotation margin beyond getDocumentSize(), while its vertical
  // coordinate remains in the document. Keep that native offset bounded to
  // one additional document width; text ranges retain strict document bounds.
  return anchor.right() <= documentSize.width() * 2.0 + 1.0 &&
      anchor.bottom() <= documentSize.height() + 1.0;
}

bool sameCommentCatalogueContent(const QVariantList &first,
                                 const QVariantList &second) {
  if (first.size() != second.size())
    return false;
  static const QStringList stableKeys{
      QStringLiteral("id"),       QStringLiteral("parentId"),
      QStringLiteral("author"),   QStringLiteral("text"),
      QStringLiteral("resolved"), QStringLiteral("dateTime")};
  for (qsizetype i = 0; i < first.size(); ++i) {
    const auto left = first.at(i).toMap();
    const auto right = second.at(i).toMap();
    for (const auto &key : stableKeys)
      if (left.value(key) != right.value(key))
        return false;
  }
  return true;
}

bool validateCommentCatalogue(const QVariantList &comments,
                              const QSize &documentSize, QString *error) {
  if (comments.size() > MaximumComments) {
    *error = QStringLiteral("Malformed comment catalogue");
    return false;
  }
  QSet<QString> identities;
  for (const auto &value : comments) {
    const auto comment = value.toMap();
    const auto id = comment.value("id").toString();
    const auto parentId = comment.value("parentId").toString();
    const auto author = comment.value("author").toString();
    const auto text = comment.value("text").toString();
    const auto dateTime = comment.value("dateTime").toString();
    const auto anchor = comment.value("anchor").toRectF();
    const auto ranges = comment.value("ranges").toList();
    bool layoutOk = false;
    const int layout = comment.value("layoutStatus").toInt(&layoutOk);
    if (comment.size() != 9 || !commentIdentityError(id).isEmpty() ||
        !commentIdentityError(parentId, true).isEmpty() || identities.contains(id) ||
        !boundedText(author, 1024) || !boundedText(text, 64 * 1024) ||
        text.isEmpty() || !boundedText(dateTime, 256) ||
        !validCommentAnchorGeometry(anchor, documentSize) ||
        ranges.size() > 128 || !layoutOk || layout < -32768 || layout > 32767 ||
        !comment.value("resolved").canConvert<bool>()) {
      *error = QStringLiteral("Malformed comment catalogue");
      return false;
    }
    for (const auto &range : ranges)
      if (!validDocumentGeometry(range.toRectF(), documentSize)) {
        *error = QStringLiteral("Malformed comment catalogue");
        return false;
      }
    identities.insert(id);
  }
  error->clear();
  return true;
}

QRectF commentNavigationTarget(const QVariantMap &comment) {
  const auto ranges = comment.value("ranges").toList();
  return ranges.isEmpty() ? comment.value("anchor").toRectF()
                          : ranges.first().toRectF();
}
} // namespace lm
