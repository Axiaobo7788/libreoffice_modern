#pragma once

#include <QStringView>

namespace lm {
inline bool saveCopyFormatMatches(QStringView format, QStringView suffix) {
  return (format == u"odt" || format == u"docx") &&
         suffix.compare(format, Qt::CaseInsensitive) == 0;
}
} // namespace lm
