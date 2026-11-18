#include "DocumentImportSafety.h"

#include <QXmlStreamReader>
#include <archive.h>
#include <archive_entry.h>
#include <array>
#include <memory>

namespace lm {
namespace {

OdtImportSafety inspectStyles(const QByteArray &xml) {
  QXmlStreamReader reader(xml);
  while (!reader.atEnd()) {
    const auto token = reader.readNext();
    if (token == QXmlStreamReader::DTD)
      return OdtImportSafety::Unverified;
    if (token != QXmlStreamReader::StartElement)
      continue;
    const auto space = reader.namespaceUri();
    if (space != u"urn:oasis:names:tc:opendocument:xmlns:style:1.0" &&
        space != u"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0" &&
        space != u"http://openoffice.org/2000/style")
      continue;
    const auto name = reader.name();
    if (name == u"header" || name == u"header-left" || name == u"header-first" ||
        name == u"footer" || name == u"footer-left" || name == u"footer-first")
      return OdtImportSafety::PageHeaderOrFooter;
  }
  return reader.hasError() ? OdtImportSafety::Unverified : OdtImportSafety::Safe;
}

} // namespace

OdtImportSafety inspectOdtForInsertion(const QByteArray &package) {
  std::unique_ptr<archive, decltype(&archive_read_free)> reader(
      archive_read_new(), &archive_read_free);
  if (!reader ||
      archive_read_support_format_zip_seekable(reader.get()) != ARCHIVE_OK ||
      archive_read_open_memory(reader.get(), package.constData(),
                               size_t(package.size())) != ARCHIVE_OK)
    return OdtImportSafety::Unverified;

  // Writer loads page definitions from both parts. A minimal ODT may omit
  // styles.xml, but its main content.xml must be present and readable.
  constexpr qsizetype maxXmlBytes = 32 * 1024 * 1024;
  std::array<bool, 2> seen{};
  archive_entry *entry = nullptr;
  int status;
  while ((status = archive_read_next_header(reader.get(), &entry)) == ARCHIVE_OK) {
    const QByteArray name = archive_entry_pathname(entry);
    if (name.isEmpty())
      return OdtImportSafety::Unverified;
    const int part = name == "content.xml" ? 0 : name == "styles.xml" ? 1 : -1;
    if (part < 0) {
      if (archive_read_data_skip(reader.get()) != ARCHIVE_OK)
        return OdtImportSafety::Unverified;
      continue;
    }
    const auto size = archive_entry_size(entry);
    if (seen[part] || archive_entry_filetype(entry) != AE_IFREG ||
        !archive_entry_size_is_set(entry) || size <= 0 || size > maxXmlBytes)
      return OdtImportSafety::Unverified;
    seen[part] = true;

    QByteArray xml;
    char buffer[16384];
    while (true) {
      const auto length = archive_read_data(reader.get(), buffer, sizeof(buffer));
      if (length < 0 || length > maxXmlBytes - xml.size())
        return OdtImportSafety::Unverified;
      if (length == 0)
        break;
      xml.append(buffer, length);
    }
    if (xml.size() != size)
      return OdtImportSafety::Unverified;
    const auto result = inspectStyles(xml);
    if (result != OdtImportSafety::Safe)
      return result;
  }
  return status == ARCHIVE_EOF && seen[0] ? OdtImportSafety::Safe
                                        : OdtImportSafety::Unverified;
}

} // namespace lm
