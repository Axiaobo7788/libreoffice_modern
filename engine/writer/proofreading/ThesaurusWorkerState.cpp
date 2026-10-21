#include "ThesaurusWorkerState.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QMetaType>
#include <QTimer>

namespace lm {
namespace {
QJsonObject findControl(const QJsonValue &value, const QString &id,
                        const QString &type) {
  if (value.isObject()) {
    const auto object = value.toObject();
    if (object.value("id") == id && object.value("type") == type)
      return object;
    for (auto it = object.begin(); it != object.end(); ++it) {
      const auto result = findControl(it.value(), id, type);
      if (!result.isEmpty())
        return result;
    }
  } else if (value.isArray()) {
    for (const auto &child : value.toArray()) {
      const auto result = findControl(child, id, type);
      if (!result.isEmpty())
        return result;
    }
  }
  return {};
}

QString label(const QJsonObject &control) {
  auto text = control.value("text").toString().trimmed();
  text.remove(QLatin1Char('~'));
  return text;
}

QByteArray identity(const QString &word, const QString &language,
                    const QVariantList &rawRows) {
  QByteArray input = word.toUtf8();
  input.append('\0');
  input.append(language.toUtf8());
  input.append('\0');
  for (const auto &row : rawRows) {
    input.append(row.toString().toUtf8());
    input.append('\0');
  }
  return QCryptographicHash::hash(input, QCryptographicHash::Sha256);
}
} // namespace

QVariantMap thesaurusDialogData(const QJsonObject &dialog, QString *error) {
  const auto fail = [&](const QString &reason) {
    if (error)
      *error = reason;
    return QVariantMap();
  };
  if (dialog.value("dialogid") != "ThesaurusDialog" ||
      dialog.value("jsontype") != "dialog" ||
      dialog.value("type") != "dialog" || !dialog.value("id").isDouble() ||
      !dialog.value("id").toVariant().toULongLong())
    return fail("LibreOffice returned an unsupported Thesaurus dialog identity");

  bool replaceResponse = false, cancelResponse = false;
  for (const auto &value : dialog.value("responses").toArray()) {
    const auto response = value.toObject();
    replaceResponse |= response.value("id") == "ok" &&
        response.value("response").toInt() == 1;
    cancelResponse |= response.value("id") == "cancel" &&
        response.value("response").toInt() == 0;
  }
  if (!replaceResponse || !cancelResponse)
    return fail("LibreOffice returned an unsupported Thesaurus response contract");

  const auto word = findControl(dialog, "wordcb", "combobox");
  const auto language = findControl(dialog, "langcb", "listbox");
  const auto alternatives = findControl(dialog, "alternatives", "treelistbox");
  const auto replace = findControl(dialog, "ok", "pushbutton");
  const auto cancel = findControl(dialog, "cancel", "pushbutton");
  const auto currentWord = word.value("text").toString().trimmed();
  const auto languages = language.value("entries").toArray();
  const auto currentLanguage =
      languages.isEmpty() ? QString() : languages.first().toString().trimmed();
  const auto replaceLabel = label(replace);
  const auto cancelLabel = label(cancel);
  if (!word.value("enabled").toBool() ||
      !language.value("enabled").toBool() ||
      !alternatives.value("enabled").toBool() ||
      !replace.value("enabled").toBool() || currentWord.isEmpty() ||
      currentWord.size() > 512 || currentLanguage.isEmpty() ||
      currentLanguage.size() > 256 || replaceLabel.isEmpty() ||
      cancelLabel.isEmpty())
    return fail("LibreOffice omitted required Thesaurus controls");

  QVariantList rawRows;
  QVariantList candidates;
  const auto entries = alternatives.value("entries").toArray();
  if (entries.isEmpty() || entries.size() > 512)
    return fail("LibreOffice returned no bounded Thesaurus alternatives");
  for (int position = 0; position < entries.size(); ++position) {
    const auto entry = entries.at(position).toObject();
    auto text = entry.value("text").toString();
    if (text.isEmpty()) {
      const auto columns = entry.value("columns").toArray();
      if (!columns.isEmpty())
        text = columns.first().toObject().value("text").toString();
    }
    const int row = entry.value("row").isDouble()
        ? entry.value("row").toInt() : position;
    if (text.isEmpty() || text.size() > 512 || row != position)
      return fail("LibreOffice returned invalid Thesaurus alternative rows");
    rawRows.append(text);
    // LibreOffice 25.8.3.2 marks selectable alternatives by indentation;
    // non-indented rows are semantic group headings, not replacement values.
    if (text.startsWith(QStringLiteral("   "))) {
      const auto trimmed = text.trimmed();
      if (!trimmed.isEmpty() && candidates.size() < 256)
        candidates.append(QVariantMap{{"nativeRow", row}, {"text", trimmed}});
    }
  }
  if (candidates.isEmpty())
    return fail("LibreOffice returned no selectable Thesaurus alternatives");

  QVariantMap data{{"title", dialog.value("title").toString().trimmed()},
                   {"currentWord", currentWord},
                   {"language", currentLanguage},
                   {"candidates", candidates},
                   {"identity", identity(currentWord, currentLanguage, rawRows)},
                   {"replaceLabel", replaceLabel},
                   {"cancelLabel", cancelLabel}};
  if (!thesaurusDialogDataValid(data))
    return fail("LibreOffice returned invalid bounded Thesaurus data");
  if (error)
    error->clear();
  return data;
}

bool thesaurusDialogDataValid(const QVariantMap &data) {
  if (data.size() != 7 ||
      data.value("title").metaType() != QMetaType::fromType<QString>() ||
      data.value("currentWord").metaType() != QMetaType::fromType<QString>() ||
      data.value("language").metaType() != QMetaType::fromType<QString>() ||
      data.value("candidates").metaType() != QMetaType::fromType<QVariantList>() ||
      data.value("identity").metaType() != QMetaType::fromType<QByteArray>() ||
      data.value("replaceLabel").metaType() != QMetaType::fromType<QString>() ||
      data.value("cancelLabel").metaType() != QMetaType::fromType<QString>())
    return false;
  for (const auto key : {"title", "currentWord", "language", "replaceLabel",
                         "cancelLabel"})
    if (data.value(key).toString().isEmpty() ||
        data.value(key).toString().size() > 512)
      return false;
  if (data.value("identity").toByteArray().size() !=
      QCryptographicHash::hashLength(QCryptographicHash::Sha256))
    return false;
  const auto candidates = data.value("candidates").toList();
  if (candidates.isEmpty() || candidates.size() > 256)
    return false;
  int previousRow = -1;
  for (const auto &candidateValue : candidates) {
    if (candidateValue.metaType() != QMetaType::fromType<QVariantMap>())
      return false;
    const auto candidate = candidateValue.toMap();
    if (candidate.size() != 2 ||
        candidate.value("nativeRow").metaType() != QMetaType::fromType<int>() ||
        candidate.value("text").metaType() != QMetaType::fromType<QString>())
      return false;
    const int row = candidate.value("nativeRow").toInt();
    const auto text = candidate.value("text").toString();
    if (row <= previousRow || row < 0 || row >= 512 || text.isEmpty() ||
        text.size() > 512)
      return false;
    previousRow = row;
  }
  return true;
}

ThesaurusWorkerState::ThesaurusWorkerState(QObject *parent) : QObject(parent) {
  deadline = new QTimer(this);
  deadline->setSingleShot(true);
}

void ThesaurusWorkerState::reset() {
  deadline->stop();
  ticket = intent = contextGeneration = windowId = 0;
  data.clear();
  expectedIdentity.clear();
  expectedAlternative.clear();
  expectedNativeRow = -1;
  undoBefore = redoBefore = -1;
  responseSent = dialogClosed = mutationStarted = finishQueued = false;
}

} // namespace lm
